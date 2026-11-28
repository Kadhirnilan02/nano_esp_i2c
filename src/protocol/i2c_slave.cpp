#include "protocol/i2c_slave.h"
#include "protocol_defs.h"

#if defined(__AVR__)
#include <Arduino.h>
#include <Wire.h>
#endif

namespace proto {

I2cProtocol* I2cSlave::instance_ = nullptr;

void I2cSlave::begin(uint8_t slave_address, I2cProtocol* protocol) {
    instance_ = protocol;
#if defined(__AVR__)
    if (instance_ != nullptr) {
        instance_->reset(millis());
    }
    Wire.begin(slave_address);
    Wire.onReceive(I2cSlave::onReceiveIsr);
    Wire.onRequest(I2cSlave::onRequestIsr);
#else
    (void)slave_address;
#endif
}

void I2cSlave::onReceiveIsr(int num_bytes) {
#if defined(__AVR__)
    uint8_t rx_buf[kMaxWirePacket]{};
    uint8_t count = 0;

    while (Wire.available() > 0) {
        const int b = Wire.read();
        if (b < 0) {
            break;
        }
        if (count < kMaxWirePacket) {
            rx_buf[count++] = static_cast<uint8_t>(b);
        }
    }
    (void)num_bytes;

    if (instance_ != nullptr) {
        instance_->handleCommand(rx_buf, count, millis());
    }
#else
    (void)num_bytes;
#endif
}

void I2cSlave::onRequestIsr() {
#if defined(__AVR__)
    if (instance_ == nullptr) {
        return;
    }
    const uint8_t len = instance_->responseLength();
    if (len > 0) {
        Wire.write(instance_->responseData(), len);
    }
#endif
}

}  // namespace proto
