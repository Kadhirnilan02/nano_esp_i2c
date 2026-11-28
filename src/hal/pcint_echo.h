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
    volatile uint32_t rise_us = 0;
    volatile uint32_t fall_us = 0;
    volatile uint8_t  state   = ECHO_IDLE;
};

/**
 * @brief Non-blocking Pin Change Interrupt (PCINT) echo pulse timer for ATmega328P.
 *
 * Unlike attachInterrupt() (limited to D2/D3 on Nano), PCINT supports any
 * digital pin (D0-D13, A0-A3), allowing multiple ultrasonic sensors to be
 * added without running out of hardware external-interrupt pins.
 */
class PcintEcho {
public:
    /** Attach an echo pin to a caller-owned EchoCaptureSlot. */
    static bool attachPin(uint8_t arduino_pin, EchoCaptureSlot* slot);

    /** Arm the slot to capture the next rising -> falling echo pulse. */
    static void arm(EchoCaptureSlot* slot);

    /** Reset the slot back to idle (e.g. on timeout). */
    static void disarm(EchoCaptureSlot* slot);

    /** Read slot state and pulse width safely from main loop. */
    static EchoCaptureState readResult(const EchoCaptureSlot* slot, uint32_t& out_pulse_us);
};

}  // namespace hal
