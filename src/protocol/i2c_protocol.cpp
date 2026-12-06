#include "protocol/i2c_protocol.h"
#include <string.h>
#include "hal/critical_section.h"
#include "node_config.h"
#include "protocol/crc8.h"

namespace proto {

I2cProtocol::I2cProtocol(const sensors::SensorManager& manager)
    : manager_(manager) {
    reset(0);
}

void I2cProtocol::reset(uint32_t now_ms) {
    {
        hal::CriticalSection lock;
        last_cmd_ = REG_DEVICE_INFO;
        last_error_ = ERR_NONE;
        error_cmd_ = 0;
    }
    buildDeviceInfo(now_ms);
}

uint8_t I2cProtocol::lastError() const {
    hal::CriticalSection lock;
    return last_error_;
}

void I2cProtocol::setError(uint8_t cmd, ProtoErrorCode err) {
    hal::CriticalSection lock;
    last_error_ = err;
    error_cmd_ = cmd;
}

void I2cProtocol::handleCommand(const uint8_t* rx_buf, uint8_t rx_len, uint32_t now_ms) {
    if (rx_buf == nullptr || rx_len == 0) {
        return;  // I2C probe or scan: not an error, keep previous reply unchanged.
    }

    const uint8_t cmd = rx_buf[0];
    last_cmd_ = cmd;

    switch (cmd) {
        case REG_DEVICE_INFO:
            buildDeviceInfo(now_ms);
            break;

        case REG_SENSOR_DESC:
            if (rx_len < 2) {
                setError(cmd, ERR_BAD_ARG_LEN);
                SensorDescPacket pkt{};
                pkt.sensor_index = kInvalidIndex;
                pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);
                memcpy(tx_buf_, &pkt, sizeof(pkt));
                tx_len_ = sizeof(pkt);
                return;
            }
            buildSensorDesc(rx_buf[1]);
            break;

        case REG_SENSOR_READING:
            if (rx_len < 2) {
                setError(cmd, ERR_BAD_ARG_LEN);
                SensorReadingPacket pkt{};
                pkt.sensor_index = kInvalidIndex;
                pkt.status = STATUS_INVALID_INDEX;
                pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);
                memcpy(tx_buf_, &pkt, sizeof(pkt));
                tx_len_ = sizeof(pkt);
                return;
            }
            buildSensorReading(rx_buf[1], now_ms);
            break;

        case REG_BULK_READINGS: {
            const uint8_t start_idx = (rx_len >= 2) ? rx_buf[1] : 0;
            buildBulkReadings(start_idx);
            break;
        }

        case REG_ERROR_STATUS: {
            uint8_t err_cmd = 0;
            uint8_t err_code = ERR_NONE;
            {
                hal::CriticalSection lock;
                err_cmd = error_cmd_;
                err_code = last_error_;
                last_error_ = ERR_NONE;
                error_cmd_ = 0;
            }
            buildErrorPacket(err_cmd, static_cast<ProtoErrorCode>(err_code));
            break;
        }

        default:
            setError(cmd, ERR_UNKNOWN_CMD);
            buildErrorPacket(cmd, ERR_UNKNOWN_CMD);
            break;
    }
}

void I2cProtocol::buildDeviceInfo(uint32_t now_ms) {
    DeviceInfoPacket pkt{};
    pkt.magic = kMagicWord;
    pkt.proto_major = kProtoMajor;
    pkt.proto_minor = kProtoMinor;
    pkt.node_id = node_cfg::kNodeId;
    pkt.fw_major = node_cfg::kFwMajor;
    pkt.fw_minor = node_cfg::kFwMinor;
    pkt.sensor_count = manager_.count();
    pkt.capabilities = static_cast<uint16_t>(
        CAP_SELF_DESCRIBING | CAP_CRC8_INTEGRITY | CAP_BULK_READINGS | CAP_SAMPLE_AGE);
    pkt.uptime_ms = now_ms;
    pkt.last_proto_err = last_error_;
    pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);

    memcpy(tx_buf_, &pkt, sizeof(pkt));
    tx_len_ = sizeof(pkt);
}

void I2cProtocol::buildSensorDesc(uint8_t sensor_index) {
    SensorDescPacket pkt{};
    sensors::SensorDescriptor desc{};

    if (!manager_.getDescriptor(sensor_index, desc)) {
        setError(REG_SENSOR_DESC, ERR_BAD_SENSOR_IDX);
        pkt.sensor_index = kInvalidIndex;
    } else {
        pkt.sensor_index = sensor_index;
        pkt.sensor_id = desc.sensor_id;
        pkt.sensor_type = static_cast<uint8_t>(desc.sensor_type);
        pkt.data_type = static_cast<uint8_t>(desc.data_type);
        pkt.unit = static_cast<uint8_t>(desc.unit);
        pkt.scale_exp = desc.scale_exp;
        pkt.flags = desc.flags;
        pkt.sample_period_ms = desc.sample_period_ms;
        pkt.min_value = desc.min_value;
        pkt.max_value = desc.max_value;
        sensors::copySensorName(desc.name, pkt.name, sizeof(pkt.name));
    }

    pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);
    memcpy(tx_buf_, &pkt, sizeof(pkt));
    tx_len_ = sizeof(pkt);
}

void I2cProtocol::buildSensorReading(uint8_t sensor_index, uint32_t now_ms) {
    SensorReadingPacket pkt{};
    sensors::SensorDescriptor desc{};
    sensors::SensorSnapshot snap{};

    if (!manager_.getDescriptor(sensor_index, desc) ||
        !manager_.getSnapshot(sensor_index, snap)) {
        setError(REG_SENSOR_READING, ERR_BAD_SENSOR_IDX);
        pkt.sensor_index = kInvalidIndex;
        pkt.status = STATUS_INVALID_INDEX;
    } else {
        uint16_t age16 = 0xFFFFU;
        if (snap.status != STATUS_NOT_READY) {
            const uint32_t age32 = now_ms - snap.timestamp_ms;
            age16 = (age32 > 0xFFFFUL) ? 0xFFFFU : static_cast<uint16_t>(age32);
        }
        pkt.sensor_index = sensor_index;
        pkt.sensor_id = desc.sensor_id;
        pkt.status = snap.status;
        pkt.seq = snap.seq;
        pkt.age_ms = age16;
        pkt.value = snap.value;
    }

    pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);
    memcpy(tx_buf_, &pkt, sizeof(pkt));
    tx_len_ = sizeof(pkt);
}

void I2cProtocol::buildBulkReadings(uint8_t start_index) {
    BulkReadingsPacket pkt{};
    pkt.start_index = start_index;
    pkt.total_sensors = manager_.count();

    if (start_index >= manager_.count()) {
        setError(REG_BULK_READINGS, ERR_BAD_SENSOR_IDX);
        pkt.entry_count = 0;
    } else {
        uint8_t ids[kBulkMaxEntries]{};
        sensors::SensorSnapshot snaps[kBulkMaxEntries]{};
        const uint8_t n = manager_.getBulkSnapshots(start_index, kBulkMaxEntries, ids, snaps);
        pkt.entry_count = n;
        for (uint8_t i = 0; i < n; ++i) {
            pkt.entries[i].sensor_id = ids[i];
            pkt.entries[i].status = snaps[i].status;
            pkt.entries[i].value = snaps[i].value;
        }
    }

    pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);
    memcpy(tx_buf_, &pkt, sizeof(pkt));
    tx_len_ = sizeof(pkt);
}

void I2cProtocol::buildErrorPacket(uint8_t cmd, ProtoErrorCode err) {
    ErrorPacket pkt{};
    pkt.marker = 0xEE;
    pkt.last_cmd = cmd;
    pkt.error_code = static_cast<uint8_t>(err);
    pkt.crc8 = computeCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1U);

    memcpy(tx_buf_, &pkt, sizeof(pkt));
    tx_len_ = sizeof(pkt);
}

}  // namespace proto
