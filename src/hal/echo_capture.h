#pragma once

#include <stdint.h>

namespace hal {

enum EchoCaptureState : uint8_t {
    ECHO_IDLE      = 0,
    ECHO_WAIT_RISE = 1,
    ECHO_WAIT_FALL = 2,
    ECHO_DONE      = 3,
};

struct EchoCaptureSlot {
    uint8_t           pin     = 0;
    volatile uint32_t rise_us = 0;
    volatile uint32_t fall_us = 0;
    volatile uint8_t  state   = ECHO_IDLE;
};

/**
 * @brief Non-blocking GPIO interrupt echo pulse timer for ESP32.
 *
 * Each ultrasonic sensor owns an EchoCaptureSlot passed directly to its
 * pin's attachInterruptArg ISR callback.
 */
class EchoCapture {
public:
    /** Attach an echo pin to a caller-owned EchoCaptureSlot. */
    static bool attachPin(uint8_t gpio_pin, EchoCaptureSlot* slot);

    /** Arm the slot to capture the next rising -> falling echo pulse. */
    static void arm(EchoCaptureSlot* slot);

    /** Reset the slot back to idle (e.g. on timeout). */
    static void disarm(EchoCaptureSlot* slot);

    /** Read slot state and pulse width safely from main loop. */
    static EchoCaptureState readResult(const EchoCaptureSlot* slot, uint32_t& out_pulse_us);
};

}  // namespace hal
