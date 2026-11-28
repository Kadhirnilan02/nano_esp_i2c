#pragma once

#include <stdint.h>
#include "node_config.h"

/**
 * @file protocol_defs.h
 * @brief Shared binary I2C protocol definitions (Nano slave <-> ESP32-S3 master).
 *
 * Design notes:
 *  - AVR Wire library has a hard 32-byte per-transaction buffer (BUFFER_LENGTH).
 *    Every packet defined here is strictly <= 32 bytes.
 *  - All multi-byte fields are little-endian (native to ATmega328P & ESP32-S3).
 *  - Every response packet ends with a CRC-8/SMBUS (poly 0x07, init 0x00) byte
 *    computed over all preceding bytes in that packet.
 *  - This header has zero Arduino/AVR dependencies so it can be shared directly
 *    with the ESP32-S3 master firmware and native unit tests.
 */

namespace proto {

constexpr uint16_t kMagicWord      = 0x534E;  // 'N','S' in little-endian
constexpr uint8_t  kProtoMajor     = 1;
constexpr uint8_t  kProtoMinor     = 0;
constexpr uint8_t  kMaxWirePacket  = 32;      // AVR TWI/Wire BUFFER_LENGTH
constexpr uint8_t  kInvalidIndex   = 0xFF;
constexpr uint8_t  kBulkMaxEntries = 4;

// --- I2C Register / Command Codes -------------------------------------------
enum RegCmd : uint8_t {
    REG_DEVICE_INFO    = 0x00,  // Args: none        -> DeviceInfoPacket (16B)
    REG_SENSOR_DESC    = 0x01,  // Args: [index]     -> SensorDescPacket (30B)
    REG_SENSOR_READING = 0x02,  // Args: [index]     -> SensorReadingPacket (11B)
    REG_BULK_READINGS  = 0x03,  // Args: [start_idx] -> BulkReadingsPacket (28B)
    REG_ERROR_STATUS   = 0x04,  // Args: none        -> ErrorPacket (4B)
};

// --- Node Capability Bitmask ------------------------------------------------
enum NodeCap : uint16_t {
    CAP_SELF_DESCRIBING = (1U << 0),
    CAP_CRC8_INTEGRITY  = (1U << 1),
    CAP_BULK_READINGS   = (1U << 2),
    CAP_SAMPLE_AGE      = (1U << 3),
};

// --- Node Protocol Error Flags ----------------------------------------------
enum ProtoErrorCode : uint8_t {
    ERR_NONE            = 0x00,
    ERR_UNKNOWN_CMD     = 0x01,
    ERR_BAD_ARG_LEN     = 0x02,
    ERR_BAD_SENSOR_IDX  = 0x03,
};

// --- Self-Describing Sensor Metadata Enums ----------------------------------
enum SensorType : uint8_t {
    SENSOR_TYPE_UNKNOWN      = 0x00,
    SENSOR_TYPE_ULTRASONIC   = 0x01,
    SENSOR_TYPE_CONTACT      = 0x02,
    SENSOR_TYPE_DIGITAL_IN   = 0x03,
    SENSOR_TYPE_ANALOG_RAW   = 0x04,
};

enum DataType : uint8_t {
    DATA_TYPE_UNKNOWN = 0x00,
    DATA_TYPE_INT32   = 0x01,  // Signed 32-bit integer in value field
    DATA_TYPE_UINT32  = 0x02,  // Unsigned 32-bit integer in value field
    DATA_TYPE_BOOL    = 0x03,  // 0 = false/open, 1 = true/triggered
};

enum SensorUnit : uint8_t {
    UNIT_NONE    = 0x00,
    UNIT_MM      = 0x01,
    UNIT_CM      = 0x02,
    UNIT_BOOL    = 0x03,
    UNIT_MV      = 0x04,
    UNIT_PERCENT = 0x05,
    UNIT_RAW     = 0x06,
};

enum SensorStatus : uint8_t {
    STATUS_OK            = 0x00,  // Fresh, valid reading
    STATUS_NOT_READY     = 0x01,  // Initialized, awaiting first reading
    STATUS_OUT_OF_RANGE  = 0x02,  // Measurement outside sensor valid min/max
    STATUS_TIMEOUT       = 0x03,  // No response / echo timeout
    STATUS_FAULT         = 0x04,  // Hardware or wiring fault
    STATUS_DISABLED      = 0x05,  // Sensor intentionally disabled
    STATUS_INVALID_INDEX = 0xFE,  // Requested sensor index does not exist
};

enum DescFlags : uint8_t {
    DESC_FLAG_ENABLED = (1U << 0),
    DESC_FLAG_ACTIVE  = (1U << 1),
};

// --- Packed Binary Wire Packets ---------------------------------------------
#pragma pack(push, 1)

struct DeviceInfoPacket {
    uint16_t magic;
    uint8_t  proto_major;
    uint8_t  proto_minor;
    uint8_t  node_id;
    uint8_t  fw_major;
    uint8_t  fw_minor;
    uint8_t  sensor_count;
    uint16_t capabilities;
    uint32_t uptime_ms;
    uint8_t  last_proto_err;
    uint8_t  crc8;
};

struct SensorDescPacket {
    uint8_t  sensor_index;
    uint8_t  sensor_id;
    uint8_t  sensor_type;
    uint8_t  data_type;
    uint8_t  unit;
    int8_t   scale_exp;
    uint8_t  flags;
    uint16_t sample_period_ms;
    int32_t  min_value;
    int32_t  max_value;
    char     name[node_cfg::kSensorNameLen];
    uint8_t  crc8;
};

struct SensorReadingPacket {
    uint8_t  sensor_index;
    uint8_t  sensor_id;
    uint8_t  status;
    uint8_t  seq;
    uint16_t age_ms;
    int32_t  value;
    uint8_t  crc8;
};

struct BulkEntry {
    uint8_t sensor_id;
    uint8_t status;
    int32_t value;
};

struct BulkReadingsPacket {
    uint8_t   start_index;
    uint8_t   total_sensors;
    uint8_t   entry_count;
    BulkEntry entries[kBulkMaxEntries];
    uint8_t   crc8;
};

struct ErrorPacket {
    uint8_t marker;       // Always 0xEE
    uint8_t last_cmd;
    uint8_t error_code;
    uint8_t crc8;
};

#pragma pack(pop)

static_assert(sizeof(DeviceInfoPacket)    == 16, "DeviceInfoPacket size mismatch");
static_assert(sizeof(SensorDescPacket)    == 30, "SensorDescPacket size mismatch");
static_assert(sizeof(SensorReadingPacket) == 11, "SensorReadingPacket size mismatch");
static_assert(sizeof(BulkReadingsPacket)  == 28, "BulkReadingsPacket size mismatch");
static_assert(sizeof(ErrorPacket)         == 4,  "ErrorPacket size mismatch");

static_assert(sizeof(DeviceInfoPacket)    <= kMaxWirePacket, "Exceeds AVR Wire buffer");
static_assert(sizeof(SensorDescPacket)    <= kMaxWirePacket, "Exceeds AVR Wire buffer");
static_assert(sizeof(SensorReadingPacket) <= kMaxWirePacket, "Exceeds AVR Wire buffer");
static_assert(sizeof(BulkReadingsPacket)  <= kMaxWirePacket, "Exceeds AVR Wire buffer");
static_assert(sizeof(ErrorPacket)         <= kMaxWirePacket, "Exceeds AVR Wire buffer");

}  // namespace proto
