#pragma once

#include <stdint.h>
#include "protocol/i2c_protocol.h"

namespace proto {

/**
 * @brief Thin Arduino Wire I2C slave transport binding for I2cProtocol.
 *
 * Wire.onReceive and Wire.onRequest execute inside the TWI interrupt (ISR).
 * This class keeps ISR execution strictly bounded to reading command bytes
 * and writing the pre-built response buffer.
 */
class I2cSlave {
public:
    static void begin(uint8_t slave_address, I2cProtocol* protocol);

private:
    static void onReceiveIsr(int num_bytes);
    static void onRequestIsr();

    static I2cProtocol* instance_;
};

}  // namespace proto
