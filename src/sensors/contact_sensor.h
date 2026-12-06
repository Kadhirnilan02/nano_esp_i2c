#pragma once

#include <stdint.h>
#include "node_config.h"
#include "sensors/debouncer.h"
#include "sensors/sensor_base.h"

namespace sensors {

/**
 * @brief Non-blocking active-LOW bumper / contact switch driver.
 *
 * Wired between the GPIO pin and GND with internal INPUT_PULLUP:
 *  - Pressed (LOW)  -> value = 1
 *  - Released / open wire (HIGH) -> value = 0
 */
class ContactSensor : public ISensor {
public:
    ContactSensor(uint8_t sensor_id,
                  const char* name,
                  uint8_t gpio_pin,
                  uint32_t debounce_ms = node_cfg::kContactDebounceMs,
                  uint16_t sample_period_ms = 50);

    void init() override;
    bool tick(uint32_t now_ms, bool allow_trigger) override;
    const SensorDescriptor& descriptor() const override { return desc_; }
    void readLatest(SensorSnapshot& out) const override;
    bool usesExclusiveSlot() const override { return false; }
    bool isBusy() const override { return false; }

private:
    uint8_t          gpio_pin_;
    Debouncer        debouncer_;
    SensorDescriptor desc_;
    SensorSnapshot   latest_{};
    bool             has_published_ = false;
};

}  // namespace sensors
