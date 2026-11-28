#pragma once

#include <stddef.h>
#include <stdint.h>

namespace proto {

/**
 * @brief Compute CRC-8/SMBUS (polynomial 0x07, init 0x00, no reflection/xorout).
 *
 * Bitwise implementation uses zero SRAM lookup tables, keeping RAM free on
 * ATmega328P while running in ~few microseconds for <= 32-byte I2C frames.
 */
uint8_t computeCrc8(const uint8_t* data, size_t len);

/**
 * @brief Verify a packet whose final byte is a CRC-8 over the preceding bytes.
 */
bool verifyPacketCrc8(const uint8_t* packet, size_t total_len);

}  // namespace proto
