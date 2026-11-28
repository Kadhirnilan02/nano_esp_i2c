#pragma once

#include <stddef.h>
#include <stdint.h>
#include "node_config.h"
#include "protocol_defs.h"

#if defined(__AVR__)
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#endif

namespace sensors {

/**
 * @brief Static metadata describing a sensor's identity and measurement format.
 *
 * On AVR, `progmem_name` points to a string stored in Flash (PROGMEM) so
 * human-readable sensor names do not consume scarce 2 KB SRAM.
 */
struct SensorDescriptor {
    uint8_t           sensor_id;
    proto::SensorType sensor_type;
    proto::DataType   data_type;
    proto::SensorUnit unit;
    int8_t            scale_exp;
    uint8_t           flags;
    uint16_t          sample_period_ms;
    int32_t           min_value;
    int32_t           max_value;
    const char*       progmem_name;
};

/**
 * @brief Latest reading snapshot published by a sensor for ISR-safe I2C reads.
 */
struct SensorSnapshot {
    int32_t  value        = 0;
    uint32_t timestamp_ms = 0;
    uint8_t  status       = proto::STATUS_NOT_READY;
    uint8_t  seq          = 0;
};

/**
 * @brief Copy a PROGMEM (on AVR) or regular ASCII sensor name into a fixed
 *        zero-padded destination buffer.
 */
inline void copySensorName(const char* progmem_name, char* dst, size_t dst_len) {
    if (dst == nullptr || dst_len == 0) {
        return;
    }
    for (size_t i = 0; i < dst_len; ++i) {
        dst[i] = '\0';
    }
    if (progmem_name == nullptr) {
        return;
    }
    for (size_t i = 0; i < dst_len - 1; ++i) {
#if defined(__AVR__)
        const char ch = static_cast<char>(pgm_read_byte(progmem_name + i));
#else
        const char ch = progmem_name[i];
#endif
        if (ch == '\0') {
            break;
        }
        dst[i] = ch;
    }
}

}  // namespace sensors
