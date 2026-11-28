#pragma once

#include <stdint.h>
#include "hal/pcint_echo.h"
#include "sensors/sensor_base.h"

namespace sensors {

/**
 * @brief Non-blocking 4-pin HC-SR04 ultrasonic distance driver.
 *
 * Uses a 10 us trigger pulse in loop() and Pin Change Interrupt (PCINT)
 * timestamps to measure the echo pulse without blocking the CPU.
 * Distance is reported in integer millimeters (UNIT_MM, scale_exp = 0).
 */
class UltrasonicSensor : public ISensor {
public:
    UltrasonicSensor(uint8_t sensor_id,
                     const char* progmem_name,
                     uint8_t trig_pin,
                     uint8_t echo_pin,
                     uint16_t sample_period_ms = static_cast<uint16_t>(node_cfg::kUsPingPeriodMs),
                     int32_t min_mm = node_cfg::kUsMinRangeMm,
                     int32_t max_mm = node_cfg::kUsMaxRangeMm);

    void init() override;
    bool tick(uint32_t now_ms, bool allow_trigger) override;
    const SensorDescriptor& descriptor() const override { return desc_; }
    void readLatest(SensorSnapshot& out) const override;
    bool usesExclusiveSlot() const override { return true; }
    bool isBusy() const override { return state_ == STATE_WAITING_ECHO; }

private:
    enum MeasureState : uint8_t {
        STATE_IDLE = 0,
        STATE_WAITING_ECHO = 1,
    };

    bool startTrigger(uint32_t now_ms);
    void publishResult(int32_t value_mm, uint8_t status, uint32_t now_ms);

    uint8_t              trig_pin_;
    uint8_t              echo_pin_;
    SensorDescriptor     desc_;
    SensorSnapshot       latest_{};
    hal::EchoCaptureSlot echo_slot_{};
    MeasureState         state_           = STATE_IDLE;
    uint32_t             last_trigger_ms_ = 0;
    uint32_t             trigger_us_      = 0;
    bool                 has_triggered_   = false;
    bool                 echo_attached_   = false;
};

}  // namespace sensors
