#pragma once

#include <stdint.h>
#include "sensors/sensor_types.h"

namespace sensors {

/**
 * @brief Hardware-agnostic sensor interface.
 *
 * New sensor types (ultrasonic, contact/bump switch, etc.) implement this
 * interface and register with SensorManager without modifying I2C protocol code.
 */
class ISensor {
public:
    virtual ~ISensor() = default;

    /** Initialize hardware pins/interrupts for this sensor. */
    virtual void init() = 0;

    /**
     * @brief Advance the sensor's non-blocking state machine.
     * @param now_ms Current monotonic millisecond timestamp.
     * @param allow_trigger For medium-sharing sensors (e.g. ultrasonic), true if
     *        this sensor is permitted to start a new active measurement now.
     * @return true if a fresh snapshot is available to publish.
     */
    virtual bool tick(uint32_t now_ms, bool allow_trigger) = 0;

    /** Return immutable metadata describing this sensor. */
    virtual const SensorDescriptor& descriptor() const = 0;

    /** Fill `out` with the sensor's latest measurement state. */
    virtual void readLatest(SensorSnapshot& out) const = 0;

    /**
     * @brief True if this sensor shares a physical medium (e.g., air acoustics)
     *        and should be time-multiplexed against other sensors of that class.
     */
    virtual bool usesExclusiveSlot() const { return false; }

    /**
     * @brief True while an active exclusive measurement is currently in flight.
     */
    virtual bool isBusy() const { return false; }
};

}  // namespace sensors
