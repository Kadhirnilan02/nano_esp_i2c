#include "sensors/contact_sensor.h"

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace sensors {

ContactSensor::ContactSensor(uint8_t sensor_id,
                             const char* name,
                             uint8_t gpio_pin,
                             uint32_t debounce_ms,
                             uint16_t sample_period_ms)
    : gpio_pin_(gpio_pin),
      debouncer_(debounce_ms, false),
      desc_{
          sensor_id,
          proto::SENSOR_TYPE_CONTACT,
          proto::DATA_TYPE_BOOL,
          proto::UNIT_BOOL,
          0,
          static_cast<uint8_t>(proto::DESC_FLAG_ENABLED | proto::DESC_FLAG_ACTIVE),
          sample_period_ms,
          0,
          1,
          name,
      } {}

void ContactSensor::init() {
    bool initial_pressed = false;
#if defined(ARDUINO)
    pinMode(gpio_pin_, INPUT_PULLUP);
    initial_pressed = (digitalRead(gpio_pin_) == LOW);
#endif
    debouncer_.reset(initial_pressed, 0);
    latest_ = SensorSnapshot{};
    latest_.value = initial_pressed ? 1 : 0;
    latest_.status = proto::STATUS_OK;
    latest_.timestamp_ms = 0;
    latest_.seq = 1;
    has_published_ = false;
}

bool ContactSensor::tick(uint32_t now_ms, bool allow_trigger) {
    (void)allow_trigger;

    bool raw_pressed = false;
#if defined(ARDUINO)
    raw_pressed = (digitalRead(gpio_pin_) == LOW);
#else
    (void)gpio_pin_;
#endif

    const bool prev_stable = debouncer_.stableState();
    const bool stable = debouncer_.update(raw_pressed, now_ms);
    const bool state_changed = (stable != prev_stable);
    const bool refresh_due = !has_published_ ||
                             ((now_ms - latest_.timestamp_ms) >= desc_.sample_period_ms);

    if (!state_changed && !refresh_due) {
        return false;
    }

    latest_.value = stable ? 1 : 0;
    latest_.status = proto::STATUS_OK;
    latest_.timestamp_ms = now_ms;
    latest_.seq = static_cast<uint8_t>(latest_.seq + 1U);
    has_published_ = true;
    return true;
}

void ContactSensor::readLatest(SensorSnapshot& out) const {
    out = latest_;
}

}  // namespace sensors
