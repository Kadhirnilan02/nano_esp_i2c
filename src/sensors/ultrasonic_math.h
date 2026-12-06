#pragma once

#include <stdint.h>

namespace sensors {

/**
 * @brief Convert an HC-SR04 echo pulse width (microseconds) to millimetres.
 *
 * Uses speed of sound at ~20 C (343 m/s -> round-trip 0.1715 mm/us).
 * For pulse_us <= 25000 us, (pulse_us * 1715UL) <= 42,875,000, fitting well
 * within uint32_t without overflow.
 */
inline int32_t pulseUsToMillimeters(uint32_t pulse_us) {
    return static_cast<int32_t>((pulse_us * 1715UL) / 10000UL);
}

}  // namespace sensors
