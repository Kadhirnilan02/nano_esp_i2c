#include "hal/pcint_echo.h"
#include "hal/critical_section.h"
#include "node_config.h"

#if defined(__AVR__)
#include <Arduino.h>
#include <avr/interrupt.h>
#endif

namespace hal {

namespace {

constexpr uint8_t kMaxEchoSlots = node_cfg::kMaxSensors;

struct RegisteredPin {
    uint8_t          port_group = 0;  // 0=PortB, 1=PortC, 2=PortD
    uint8_t          bit_mask   = 0;
    EchoCaptureSlot* slot       = nullptr;
    bool             active     = false;
};

RegisteredPin g_pins[kMaxEchoSlots]{};
uint8_t       g_pin_count = 0;
volatile uint8_t g_last_port_state[3] = {0, 0, 0};

#if defined(__AVR__)
void handlePortChange(uint8_t port_group, uint8_t current_state) {
    const uint8_t changed = static_cast<uint8_t>(current_state ^ g_last_port_state[port_group]);
    g_last_port_state[port_group] = current_state;
    if (changed == 0) {
        return;
    }

    const uint32_t now_us = micros();
    for (uint8_t i = 0; i < g_pin_count; ++i) {
        const RegisteredPin& rp = g_pins[i];
        if (!rp.active || rp.port_group != port_group || (changed & rp.bit_mask) == 0) {
            continue;
        }
        EchoCaptureSlot* s = rp.slot;
        if (s == nullptr) {
            continue;
        }
        const bool is_high = (current_state & rp.bit_mask) != 0;
        if (s->state == ECHO_WAIT_RISE && is_high) {
            s->rise_us = now_us;
            s->state = ECHO_WAIT_FALL;
        } else if (s->state == ECHO_WAIT_FALL && !is_high) {
            s->fall_us = now_us;
            s->state = ECHO_DONE;
        }
    }
}
#endif

}  // namespace

bool PcintEcho::attachPin(uint8_t arduino_pin, EchoCaptureSlot* slot) {
    if (slot == nullptr || g_pin_count >= kMaxEchoSlots) {
        return false;
    }

#if defined(__AVR__)
    if (arduino_pin > 21) {
        return false;
    }
    const int pin_idx = static_cast<int>(arduino_pin);
    volatile uint8_t* pcicr_reg = digitalPinToPCICR(pin_idx);
    volatile uint8_t* pcmsk_reg = digitalPinToPCMSK(pin_idx);
    if (pcicr_reg == nullptr || pcmsk_reg == nullptr) {
        return false;
    }

    const uint8_t pcicr_bit = digitalPinToPCICRbit(pin_idx);  // 0=B, 1=C, 2=D
    const uint8_t pcmsk_bit = digitalPinToPCMSKbit(pin_idx);
    const uint8_t port = digitalPinToPort(pin_idx);
    volatile uint8_t* pin_reg = portInputRegister(port);
    if (pcicr_bit >= 3 || pin_reg == nullptr) {
        return false;
    }

    pinMode(arduino_pin, INPUT);

    CriticalSection lock;
    RegisteredPin& entry = g_pins[g_pin_count++];
    entry.port_group = pcicr_bit;
    entry.bit_mask = static_cast<uint8_t>(1U << pcmsk_bit);
    entry.slot = slot;
    entry.active = true;

    g_last_port_state[pcicr_bit] = *pin_reg;
    *pcmsk_reg |= entry.bit_mask;
    *pcicr_reg |= static_cast<uint8_t>(1U << pcicr_bit);
    return true;
#else
    (void)arduino_pin;
    return false;
#endif
}

void PcintEcho::arm(EchoCaptureSlot* slot) {
    if (slot == nullptr) {
        return;
    }
    CriticalSection lock;
    slot->rise_us = 0;
    slot->fall_us = 0;
    slot->state = ECHO_WAIT_RISE;
}

void PcintEcho::disarm(EchoCaptureSlot* slot) {
    if (slot == nullptr) {
        return;
    }
    CriticalSection lock;
    slot->state = ECHO_IDLE;
}

EchoCaptureState PcintEcho::readResult(const EchoCaptureSlot* slot, uint32_t& out_pulse_us) {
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

#if defined(__AVR__)
ISR(PCINT0_vect) {
    hal::handlePortChange(0, PINB);
}

ISR(PCINT1_vect) {
    hal::handlePortChange(1, PINC);
}

ISR(PCINT2_vect) {
    hal::handlePortChange(2, PIND);
}
#endif
