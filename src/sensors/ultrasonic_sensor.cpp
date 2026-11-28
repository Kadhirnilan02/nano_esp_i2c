#include "sensors/ultrasonic_sensor.h"
#include "node_config.h"

#if defined(__AVR__)
#include <Arduino.h>
#endif

namespace sensors {

namespace {

int32_t pulseUsToMillimeters(uint32_t pulse_us) {
    // Speed of sound at ~20 C: 343 m/s -> round-trip 0.1715 mm/us.
    // Max expected pulse_us <= 25000, so (pulse_us * 1715UL) <= 42,875,000 (no uint32 overflow).
    return static_cast<int32_t>((pulse_us * 1715UL) / 10000UL);
}

}  // namespace

UltrasonicSensor::UltrasonicSensor(uint8_t sensor_id,
                                   const char* progmem_name,
                                   uint8_t trig_pin,
                                   uint8_t echo_pin,
                                   uint16_t sample_period_ms,
                                   int32_t min_mm,
                                   int32_t max_mm)
    : trig_pin_(trig_pin),
      echo_pin_(echo_pin),
      desc_{
          sensor_id,
          proto::SENSOR_TYPE_ULTRASONIC,
          proto::DATA_TYPE_INT32,
          proto::UNIT_MM,
          0,  // scale_exp = 0 -> raw value is directly in mm
          static_cast<uint8_t>(proto::DESC_FLAG_ENABLED | proto::DESC_FLAG_ACTIVE),
          sample_period_ms,
          min_mm,
          max_mm,
          progmem_name,
      } {}

void UltrasonicSensor::init() {
#if defined(__AVR__)
    pinMode(trig_pin_, OUTPUT);
    digitalWrite(trig_pin_, LOW);
    echo_attached_ = hal::PcintEcho::attachPin(echo_pin_, &echo_slot_);
#else
    echo_attached_ = false;
#endif
    state_ = STATE_IDLE;
    has_triggered_ = false;
    latest_ = SensorSnapshot{};
    latest_.status = echo_attached_ ? proto::STATUS_NOT_READY : proto::STATUS_FAULT;
}

bool UltrasonicSensor::tick(uint32_t now_ms, bool allow_trigger) {
    if (!echo_attached_) {
        return false;
    }

    if (state_ == STATE_WAITING_ECHO) {
        uint32_t pulse_us = 0;
        const hal::EchoCaptureState echo_st = hal::PcintEcho::readResult(&echo_slot_, pulse_us);

        if (echo_st == hal::ECHO_DONE) {
            hal::PcintEcho::disarm(&echo_slot_);
            state_ = STATE_IDLE;

            const int32_t mm = pulseUsToMillimeters(pulse_us);
            const bool in_range = (mm >= desc_.min_value) && (mm <= desc_.max_value);
            publishResult(mm,
                          in_range ? proto::STATUS_OK : proto::STATUS_OUT_OF_RANGE,
                          now_ms);
            return true;
        }

#if defined(__AVR__)
        if ((micros() - trigger_us_) >= node_cfg::kUsEchoTimeoutUs) {
            hal::PcintEcho::disarm(&echo_slot_);
            state_ = STATE_IDLE;
            publishResult(0, proto::STATUS_TIMEOUT, now_ms);
            return true;
        }
#endif
        return false;
    }

    // STATE_IDLE: start next measurement if allowed and sample period elapsed.
    if (!allow_trigger) {
        return false;
    }
    const bool period_elapsed = !has_triggered_ ||
                                ((now_ms - last_trigger_ms_) >= desc_.sample_period_ms);
    if (!period_elapsed) {
        return false;
    }

    return startTrigger(now_ms);
}

void UltrasonicSensor::readLatest(SensorSnapshot& out) const {
    out = latest_;
}

bool UltrasonicSensor::startTrigger(uint32_t now_ms) {
#if defined(__AVR__)
    // Guard against a disconnected or still-ringing ECHO line held HIGH.
    if (digitalRead(echo_pin_) == HIGH) {
        last_trigger_ms_ = now_ms;
        has_triggered_ = true;
        publishResult(0, proto::STATUS_FAULT, now_ms);
        return true;
    }

    hal::PcintEcho::arm(&echo_slot_);

    digitalWrite(trig_pin_, LOW);
    delayMicroseconds(2);
    digitalWrite(trig_pin_, HIGH);
    delayMicroseconds(node_cfg::kUsTrigPulseUs);
    digitalWrite(trig_pin_, LOW);

    trigger_us_ = micros();
    last_trigger_ms_ = now_ms;
    has_triggered_ = true;
    state_ = STATE_WAITING_ECHO;
    return false;
#else
    (void)now_ms;
    return false;
#endif
}

void UltrasonicSensor::publishResult(int32_t value_mm, uint8_t status, uint32_t now_ms) {
    latest_.value = value_mm;
    latest_.timestamp_ms = now_ms;
    latest_.status = status;
    latest_.seq = static_cast<uint8_t>(latest_.seq + 1U);
}

}  // namespace sensors
