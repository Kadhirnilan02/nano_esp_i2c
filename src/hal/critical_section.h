#pragma once

#include <stdint.h>

#if defined(__AVR__)
#include <avr/interrupt.h>
#endif

namespace hal {

/**
 * @brief RAII critical-section guard that prevents ISR preemption during
 *        short multi-byte shared-memory copies (e.g., 10-byte SensorSnapshot).
 *
 * Uses SREG save/restore on AVR so it is safe to nest or call from an ISR
 * where interrupts are already disabled.
 */
class CriticalSection {
public:
    CriticalSection() {
#if defined(__AVR__)
        sreg_ = SREG;
        cli();
#endif
    }

    ~CriticalSection() {
#if defined(__AVR__)
        SREG = sreg_;
#endif
    }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
#if defined(__AVR__)
    uint8_t sreg_ = 0;
#endif
};

}  // namespace hal
