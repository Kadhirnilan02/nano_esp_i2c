#include "protocol/i2c_slave.h"
#include "protocol_defs.h"

#if defined(ARDUINO)
#include <Arduino.h>
#include <Wire.h>
#endif

namespace proto {

I2cProtocol* I2cSlave::instance_ = nullptr;

void I2cSlave::begin(uint8_t slave_address,
                     int sda_pin,
                     int scl_pin,
                     I2cProtocol* protocol) {
    instance_ = protocol;
#if defined(ARDUINO)
    if (instance_ != nullptr) {
        instance_->reset(millis());
    }
    Wire.onReceive(I2cSlave::onReceive);
    Wire.onRequest(I2cSlave::onRequest);
    Wire.begin(slave_address, sda_pin, scl_pin, 100000);
    if (instance_ != nullptr && instance_->responseLength() > 0) {
        // Preload DEVICE_INFO so a first read works immediately.
        Wire.slaveWrite(instance_->responseData(), instance_->responseLength());
    }
#else
    (void)slave_address;
    (void)sda_pin;
    (void)scl_pin;
#endif
}

void I2cSlave::onReceive(int num_bytes) {
#if defined(ARDUINO)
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

    if (count == 0 || instance_ == nullptr) {
        return;  // Empty probe: keep current preloaded reply.
    }

    instance_->handleCommand(rx_buf, count, millis());
    if (instance_->responseLength() > 0) {
        Wire.slaveWrite(instance_->responseData(), instance_->responseLength());
    }
#else
    (void)num_bytes;
#endif
}

void I2cSlave::onRequest() {
    // Classic ESP32: reply was already preloaded in onReceive via slaveWrite().
    // Do not call slaveWrite() here, or a duplicate copy is queued behind it.
}

}  // namespace proto
