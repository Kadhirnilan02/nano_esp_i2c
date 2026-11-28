#pragma once

#include <stdint.h>

/**
 * @file node_config.h
 * @brief Compile-time configuration for the Arduino Nano sensor node.
 *
 * Centralizing pins, I2C identity, and timing budgets here keeps hardware
 * wiring decoupled from sensor drivers and protocol code.
 */

namespace node_cfg {

// --- I2C & Node Identity ----------------------------------------------------
#ifndef I2C_NODE_ADDR
#define I2C_NODE_ADDR 0x20
#endif

constexpr uint8_t kI2cAddress     = static_cast<uint8_t>(I2C_NODE_ADDR);
constexpr uint8_t kNodeId         = 0x01;
constexpr uint8_t kFwMajor        = 1;
constexpr uint8_t kFwMinor        = 0;

// --- Capacity Limits (No Dynamic Allocation) --------------------------------
constexpr uint8_t kMaxSensors     = 8;     // Static registry capacity
constexpr uint8_t kSensorNameLen  = 12;    // Fixed ASCII name bytes per sensor

// --- Pin Assignments (Arduino Nano V3.0 / ATmega328P) -----------------------
// Reserved pins:
//   D0/D1 : Hardware UART (Serial debug / USB)
//   A4/A5 : Hardware I2C (SDA / SCL)
//   D13   : Onboard status LED
constexpr uint8_t kStatusLedPin      = 13;
constexpr uint8_t kUsFrontTrigPin    = 4;  // D4 -> HC-SR04 TRIG
constexpr uint8_t kUsFrontEchoPin    = 2;  // D2 -> HC-SR04 ECHO (INT0 / PCINT18)

// --- Ultrasonic Timing & Range Constants ------------------------------------
constexpr uint8_t  kUsTrigPulseUs    = 10;       // HC-SR04 trigger pulse width
constexpr uint32_t kUsEchoTimeoutUs  = 25000UL;  // ~4.3 m echo timeout
constexpr uint32_t kUsPingPeriodMs   = 60UL;     // >= 60 ms prevents echo crosstalk
constexpr int32_t  kUsMinRangeMm     = 20;       // HC-SR04 datasheet minimum (~2 cm)
constexpr int32_t  kUsMaxRangeMm     = 4000;     // HC-SR04 datasheet maximum (~4 m)

// --- Diagnostics ------------------------------------------------------------
constexpr uint32_t kHeartbeatHalfPeriodMs = 500UL;
constexpr uint32_t kSerialDiagPeriodMs    = 500UL;

}  // namespace node_cfg
