/**
 * @file esp32s3_master_example.cpp
 * @brief Reference ESP32-S3 (Arduino framework) I2C master sketch demonstrating
 *        automatic discovery and CRC-verified polling of the Nano sensor node.
 *
 * NOTE: Reference example for eventual ESP32-S3 integration; not compiled as
 * part of the Nano PlatformIO build. Shares include/protocol_defs.h directly.
 */

#include <Arduino.h>
#include <Wire.h>
#include "protocol_defs.h"

constexpr uint8_t kNanoAddr   = 0x20;
constexpr int     kEspSdaPin  = 8;
constexpr int     kEspSclPin  = 9;
constexpr uint8_t kMaxCached  = 8;

static proto::SensorDescPacket g_descs[kMaxCached]{};
static uint8_t                 g_sensor_count = 0;

static uint8_t crc8Smbus(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; ++b) {
            crc = (crc & 0x80U) ? static_cast<uint8_t>((crc << 1U) ^ 0x07U)
                                : static_cast<uint8_t>(crc << 1U);
        }
    }
    return crc;
}

template <typename PacketT>
bool i2cQuery(const uint8_t* cmd, size_t cmd_len, PacketT& out_pkt) {
    Wire.beginTransmission(kNanoAddr);
    Wire.write(cmd, cmd_len);
    if (Wire.endTransmission(true) != 0) {
        return false;
    }

    const size_t rx_expected = sizeof(PacketT);
    const size_t rx_got = Wire.requestFrom(kNanoAddr, rx_expected);
    if (rx_got != rx_expected) {
        while (Wire.available()) {
            Wire.read();
        }
        return false;
    }

    uint8_t* raw = reinterpret_cast<uint8_t*>(&out_pkt);
    for (size_t i = 0; i < rx_expected; ++i) {
        raw[i] = static_cast<uint8_t>(Wire.read());
    }

    return crc8Smbus(raw, rx_expected - 1) == raw[rx_expected - 1];
}

bool discoverNode() {
    proto::DeviceInfoPacket info{};
    const uint8_t cmd_info[1] = {proto::REG_DEVICE_INFO};
    if (!i2cQuery(cmd_info, sizeof(cmd_info), info)) {
        return false;
    }
    if (info.magic != proto::kMagicWord || info.proto_major != proto::kProtoMajor) {
        return false;
    }

    g_sensor_count = (info.sensor_count <= kMaxCached) ? info.sensor_count : kMaxCached;
    Serial.printf("Discovered Nano node_id=%u proto=%u.%u sensors=%u\n",
                  info.node_id, info.proto_major, info.proto_minor, g_sensor_count);

    for (uint8_t i = 0; i < g_sensor_count; ++i) {
        const uint8_t cmd_desc[2] = {proto::REG_SENSOR_DESC, i};
        if (i2cQuery(cmd_desc, sizeof(cmd_desc), g_descs[i])) {
            Serial.printf("  [%u] id=%u name=%s type=%u unit=%u range=[%ld..%ld]\n",
                          i,
                          g_descs[i].sensor_id,
                          g_descs[i].name,
                          g_descs[i].sensor_type,
                          g_descs[i].unit,
                          static_cast<long>(g_descs[i].min_value),
                          static_cast<long>(g_descs[i].max_value));
        }
    }
    return true;
}

void setup() {
    Serial.begin(115200);
    Wire.begin(kEspSdaPin, kEspSclPin, 100000);
    delay(200);  // Wait for Nano boot

    while (!discoverNode()) {
        Serial.println("Waiting for Nano sensor node...");
        delay(500);
    }
}

void loop() {
    for (uint8_t i = 0; i < g_sensor_count; ++i) {
        proto::SensorReadingPacket reading{};
        const uint8_t cmd[2] = {proto::REG_SENSOR_READING, i};
        if (i2cQuery(cmd, sizeof(cmd), reading)) {
            Serial.printf("[%s] status=%u val=%ld seq=%u age=%ums\n",
                          g_descs[i].name,
                          reading.status,
                          static_cast<long>(reading.value),
                          reading.seq,
                          reading.age_ms);
        } else {
            Serial.printf("[%u] I2C/CRC error\n", i);
        }
    }
    delay(100);
}
