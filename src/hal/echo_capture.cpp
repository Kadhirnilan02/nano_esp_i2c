#include "hal/echo_capture.h"
#include "hal/critical_section.h"

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace hal {

#if defined(ARDUINO)
namespace {

void IRAM_ATTR onEchoEdge(void* arg) {
    auto* slot = static_cast<EchoCaptureSlot*>(arg);
    if (slot == nullptr) {
        return;
    }
    const uint32_t now_us = micros();
    const bool high = (digitalRead(slot->pin) == HIGH);

    portENTER_CRITICAL_ISR(&hal::g_mux);
    if (slot->state == ECHO_WAIT_RISE && high) {
        slot->rise_us = now_us;
        slot->state = ECHO_WAIT_FALL;
    } else if (slot->state == ECHO_WAIT_FALL && !high) {
        slot->fall_us = now_us;
        slot->state = ECHO_DONE;
    }
    portEXIT_CRITICAL_ISR(&hal::g_mux);
}

}  // namespace
#endif

bool EchoCapture::attachPin(uint8_t gpio_pin, EchoCaptureSlot* slot) {
    if (slot == nullptr) {
        return false;
    }

#if defined(ARDUINO)
    const int int_num = digitalPinToInterrupt(gpio_pin);
    if (int_num < 0) {
        return false;
    }
    // External 1k/2k voltage divider provides the pull-down to GND.
    pinMode(gpio_pin, INPUT);
    slot->pin = gpio_pin;
    attachInterruptArg(int_num, onEchoEdge, slot, CHANGE);
    return true;
#else
    (void)gpio_pin;
    return false;
#endif
}

void EchoCapture::arm(EchoCaptureSlot* slot) {
    if (slot == nullptr) {
        return;
    }
    CriticalSection lock;
    slot->rise_us = 0;
    slot->fall_us = 0;
    slot->state = ECHO_WAIT_RISE;
}

void EchoCapture::disarm(EchoCaptureSlot* slot) {
    if (slot == nullptr) {
        return;
    }
    CriticalSection lock;
    slot->state = ECHO_IDLE;
}

EchoCaptureState EchoCapture::readResult(const EchoCaptureSlot* slot, uint32_t& out_pulse_us) {
    if (slot == nullptr) {
        out_pulse_us = 0;
        return ECHO_IDLE;
    }
    CriticalSection lock;
    const EchoCaptureState st = static_cast<EchoCaptureState>(slot->state);
    if (st == ECHO_DONE) {
        out_pulse_us = slot->fall_us - slot->rise_us;
    } else {
        out_pulse_us = 0;
    }
    return st;
}

}  // namespace hal
