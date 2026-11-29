# Nano I2C Self-Describing Sensor Node

Modular, non-blocking sensor node firmware for **Arduino Nano V3.0 (ATmega328P)** acting as an I2C slave (`0x20`) for an **ESP32-S3** robotics controller.

> **Why built from scratch without JSON or `pulseIn()`?**
> - **ATmega328P limits:** 2 KB SRAM, 32 KB Flash, and AVR `Wire.h`'s hard **32-byte I2C transfer buffer**.
> - **Real-time safety:** `Wire.onRequest()` runs in an interrupt (ISR), so measurements run asynchronously in `loop()` + `PCINT` and publish into an atomic snapshot table.

---

## Architecture Overview

```
  [ HC-SR04 / Future Sensors ]
               │  (10 µs TRIG + PCINT ECHO timestamps)
               ▼
  ┌──────────────────────────┐
  │   Sensor Driver Layer    │  UltrasonicSensor (future: ContactSensor, etc.)
  └────────────┬─────────────┘
               │  ISensor::tick()
               ▼
  ┌──────────────────────────┐
  │   SensorManager Registry │  Round-robin acoustic slot + CriticalSection snapshots
  └────────────┬─────────────┘
               │  Atomic getDescriptor() / getSnapshot()
               ▼
  ┌──────────────────────────┐
  │   I2cProtocol + I2cSlave │  <= 32-byte register frames + CRC-8/SMBUS
  └────────────┬─────────────┘
               │  I2C (A4 SDA, A5 SCL @ 0x20 via 5V<->3.3V Level Shifter)
               ▼
  [     ESP32-S3 Master      ]  Discovers capabilities & sensors at boot
```

### Key Files
- `include/node_config.h` — I2C address, pin mapping, timing & range constants.
- `include/protocol_defs.h` — Shared binary register IDs, enums, packed packet structs (`<= 32` bytes).
- `src/hal/critical_section.h` — RAII `SREG` interrupt guard to prevent multi-byte data tearing.
- `src/hal/pcint_echo.h/.cpp` — Pin Change Interrupt (`PCINT`) echo pulse capture across all Nano pins.
- `src/sensors/sensor_base.h` & `sensor_types.h` — `ISensor` abstraction, `PROGMEM` names, `SensorSnapshot`.
- `src/sensors/sensor_manager.h/.cpp` — Static sensor registry, crosstalk-safe acoustic slot scheduler, atomic snapshots.
- `src/sensors/ultrasonic_sensor.h/.cpp` — Non-blocking 4-pin HC-SR04 state machine.
- `src/protocol/crc8.h/.cpp` — Zero-RAM-table CRC-8/SMBUS (`0x07`) generator/verifier.
- `src/protocol/i2c_protocol.h/.cpp` — Hardware-independent protocol dispatcher (unit-testable).
- `src/protocol/i2c_slave.h/.cpp` — Thin Arduino `Wire` ISR bridge.
- `src/main.cpp` — Composition root, heartbeat LED (`D13`), optional Serial diagnostics (`115200`).

---

## Hardware Wiring (CRITICAL: 5V ↔ 3.3V Level Shifting)

The Arduino Nano V3.0 (ATmega328P) operates at **5V logic**, while the **ESP32-S3 operates at 3.3V logic and is NOT 5V-tolerant**.

**Never connect Nano `A4/A5` directly to ESP32-S3 GPIO pins.**

```
Arduino Nano (5V)              BSS138 Level Shifter            ESP32-S3 (3.3V)
-----------------              --------------------            ---------------
5V   ----------------------->  HV               LV  <--------- 3V3
GND  ----------------------->  GND              GND <--------- GND (Common Ground)
A4 (SDA) <------------------>  HV1             LV1  <--------> GPIO_SDA (e.g. GPIO 8)
A5 (SCL) <------------------>  HV2             LV2  <--------> GPIO_SCL (e.g. GPIO 9)

HC-SR04 (5V Ultrasonic)
-----------------------
VCC  <--- Nano 5V
GND  <--- Nano GND
TRIG <--- Nano D4 (node_cfg::kUsFrontTrigPin)
ECHO ---> Nano D2 (node_cfg::kUsFrontEchoPin)
```

* Pull-ups: Most BSS138 level-shifter breakouts include 10 kΩ pull-ups on both HV and LV sides. For longer robot wiring or 400 kHz Fast Mode later, add 4.7 kΩ pull-ups to 3.3V (LV side) and 5V (HV side).

---

## Build, Upload & Test (PlatformIO)

### Build Firmware
```bash
# Newer Nano R3 (Optiboot 115200 baud)
pio run -e nanoatmega328new

# Legacy bootloader Nano R3 clones (57600 baud)
pio run -e nanoatmega328
```

### Upload & Monitor Serial Diagnostics
```bash
pio run -e nanoatmega328new -t upload
pio device monitor -b 115200
```
Expected Serial output (even before connecting ESP32-S3):
```text
Nano Sensor Node booting (I2C=0x20)...
[us_front] status=OK val_mm=342 seq=12 proto_err=0
```

### Run Protocol Unit Tests (Host PC)
```bash
pio test -e native_test
```

---

## Extending with More Sensors

1. **Second Ultrasonic Sensor:** Instantiate another `sensors::UltrasonicSensor` in `src/main.cpp` with a unique ID (`1`), `PROGMEM` name (`"us_rear"`), and pins (any digital pins supported by `PCINT`), then call `g_sensor_manager.registerSensor(&g_us_rear)`. `SensorManager` automatically alternates ultrasonic triggers to avoid acoustic crosstalk.
2. **Contact / Bump Sensor:** Implement `sensors::ISensor` (with `usesExclusiveSlot() == false`, `SENSOR_TYPE_CONTACT`, `DATA_TYPE_BOOL`, `UNIT_BOOL`), debounce in `tick()`, and register it. The ESP32-S3 discovers it automatically via `REG_DEVICE_INFO` + `REG_SENSOR_DESC`.

See [docs/protocol.md](docs/protocol.md) for byte-level packet specifications, [docs/esp32s3_master_example.cpp](docs/esp32s3_master_example.cpp) for ESP32-S3 discovery/polling code, and [bot_integration/implementation_plan.md](bot_integration/implementation_plan.md) + [bot_integration/bot_deployment_steps.md](bot_integration/bot_deployment_steps.md) for step-by-step robot integration instructions.
