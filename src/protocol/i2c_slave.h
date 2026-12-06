#pragma once

#include <stdint.h>
#include "protocol/i2c_protocol.h"

namespace proto {

/**
 * @brief Thin Arduino Wire I2C slave transport binding for I2cProtocol.
 *
 * On the classic ESP32, Wire.onReceive and Wire.onRequest execute in a
 * FreeRTOS task and the hardware slave cannot clock-stretch on reads, so every
 * reply is preloaded into the TX buffer via Wire.slaveWrite() inside
 * onReceive() (and at startup in begin()).
 */
class I2cSlave {
public:
    static void begin(uint8_t slave_address,
                      int sda_pin,
                      int scl_pin,
                      I2cProtocol* protocol);

private:
    static void onReceive(int num_bytes);
    static void onRequest();

    static I2cProtocol* instance_;
};

}  // namespace proto
