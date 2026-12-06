#pragma once

#if defined(ARDUINO)
#include <Arduino.h>

namespace hal {

extern portMUX_TYPE g_mux;  // Defined in hal/critical_section.cpp

/**
 * @brief RAII critical-section guard (FreeRTOS spinlock on dual-core ESP32).
 *
 * Keeps loop(), interrupts, and the I2C slave task mutually exclusive during
 * short multi-byte shared-memory copies.
 */
class CriticalSection {
public:
    CriticalSection() { portENTER_CRITICAL(&g_mux); }
    ~CriticalSection() { portEXIT_CRITICAL(&g_mux); }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;
};

}  // namespace hal

#else

namespace hal {

struct CriticalSection {
    CriticalSection() = default;
    ~CriticalSection() {}  // Non-trivial dtor avoids -Wunused-variable in host tests.
};

}  // namespace hal

#endif
