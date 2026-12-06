#pragma once

#include <stdint.h>
#include "protocol_defs.h"
#include "sensors/sensor_manager.h"

namespace proto {

/**
 * @brief Hardware-independent protocol encoder/dispatcher.
 *
 * Translates incoming I2C command bytes into fixed-size, CRC-8-protected
 * binary response frames stored in an internal 32-byte staging buffer.
 * Decoupling this logic from Wire.h keeps it testable on a host PC.
 */
class I2cProtocol {
public:
    explicit I2cProtocol(const sensors::SensorManager& manager);

    /** Prepare default response buffer (DeviceInfoPacket at uptime 0). */
    void reset(uint32_t now_ms = 0);

    /**
     * @brief Process a command frame received from the I2C master.
     * @param rx_buf Pointer to received command bytes.
     * @param rx_len Number of bytes received.
     * @param now_ms Current monotonic time in milliseconds.
     */
    void handleCommand(const uint8_t* rx_buf, uint8_t rx_len, uint32_t now_ms);

    const uint8_t* responseData() const { return tx_buf_; }
    uint8_t        responseLength() const { return tx_len_; }
    uint8_t        lastError() const { return last_error_; }

private:
    void buildDeviceInfo(uint32_t now_ms);
    void buildSensorDesc(uint8_t sensor_index);
    void buildSensorReading(uint8_t sensor_index, uint32_t now_ms);
    void buildBulkReadings(uint8_t start_index);
    void buildErrorPacket(uint8_t cmd, ProtoErrorCode err);
    void setError(uint8_t cmd, ProtoErrorCode err);

    const sensors::SensorManager& manager_;
    uint8_t tx_buf_[kMaxWirePacket]{};
    uint8_t tx_len_     = 0;
    uint8_t last_cmd_   = REG_DEVICE_INFO;
    uint8_t last_error_ = ERR_NONE;
    uint8_t error_cmd_  = 0;
};

}  // namespace proto
