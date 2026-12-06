#pragma once

#include <stdint.h>

/**
 * @file node_config.h
 * @brief Compile-time configuration for the classic ESP32 sensor node.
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

// --- Pin Assignments (Classic ESP32 DevKit) ---------------------------------
// Avoid GPIO 6-11 (flash), 0/2/5/12/15 (strapping; GPIO 2 is onboard LED only),
// and 34-39 for outputs/pull-ups (34-39 are input-only with no internal pull-up).
constexpr uint8_t kI2cSdaPin         = 21;  // Hardware I2C slave SDA
constexpr uint8_t kI2cSclPin         = 22;  // Hardware I2C slave SCL
constexpr uint8_t kStatusLedPin      = 2;   // Onboard status LED

// Ultrasonic sensors (5V HC-SR04: TRIG direct 3.3V, ECHO via 1k/2k divider)
constexpr uint8_t kUsFrontTrigPin    = 25;
constexpr uint8_t kUsFrontEchoPin    = 34;
constexpr uint8_t kUsRearTrigPin     = 26;
constexpr uint8_t kUsRearEchoPin     = 35;

// Contact / bumper switches (wired to GND with internal INPUT_PULLUP)
constexpr uint8_t kBumperLeftPin     = 27;
constexpr uint8_t kBumperRightPin    = 32;
constexpr uint8_t kBumperSparePin    = 33;

// --- Ultrasonic Timing & Range Constants ------------------------------------
constexpr uint8_t  kUsTrigPulseUs    = 10;       // HC-SR04 trigger pulse width
constexpr uint32_t kUsEchoTimeoutUs  = 25000UL;  // ~4.3 m echo timeout
constexpr uint32_t kUsPingPeriodMs   = 60UL;     // >= 60 ms prevents echo crosstalk
constexpr int32_t  kUsMinRangeMm     = 20;       // HC-SR04 datasheet minimum (~2 cm)
constexpr int32_t  kUsMaxRangeMm     = 4000;     // HC-SR04 datasheet maximum (~4 m)

// --- Contact Sensor Constants -----------------------------------------------
constexpr uint32_t kContactDebounceMs = 20UL;

// --- Diagnostics ------------------------------------------------------------
constexpr uint32_t kHeartbeatHalfPeriodMs = 500UL;
constexpr uint32_t kSerialDiagPeriodMs    = 500UL;

}  // namespace node_cfg
