#include "protocol/crc8.h"

namespace proto {

uint8_t computeCrc8(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0) {
        return 0;
    }

    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            if (crc & 0x80U) {
                crc = static_cast<uint8_t>((crc << 1U) ^ 0x07U);
            } else {
                crc = static_cast<uint8_t>(crc << 1U);
            }
        }
    }
    return crc;
}

bool verifyPacketCrc8(const uint8_t* packet, size_t total_len) {
    if (packet == nullptr || total_len < 2) {
        return false;
    }
    const uint8_t expected = computeCrc8(packet, total_len - 1);
    return packet[total_len - 1] == expected;
}

}  // namespace proto
