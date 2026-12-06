# ESP32 I2C Self-Describing Sensor Node

Modular, non-blocking sensor node firmware for a **classic ESP32 DevKit (`esp32dev`, 3.3V)** acting as an I2C slave (`0x20`) for an **ESP32-S3** DriveLink controller.

> **Why built from scratch without JSON or `pulseIn()`?**
> - **Deterministic binary protocol:** Fixed-size packed structs (`<= 32` bytes) protected by `CRC-8/SMBUS`, shared cleanly via `include/protocol_defs.h` with zero heap allocation.
> - **Non-blocking & dual-core safe:** Ultrasonic echo pulses are timestamped with `attachInterruptArg` (`IRAM_ATTR`), contact switches use non-blocking `millis()` debounce, and shared state is protected across cores via FreeRTOS spinlocks (`hal::CriticalSection`).

---

## Architecture Overview

```text
  [ HC-SR04 (5V) + Bumper Switches ]
               │  (10 µs TRIG + 1k/2k ECHO divider + INPUT_PULLUP switches)
               ▼
  ┌──────────────────────────┐
  │   Sensor Driver Layer    │  UltrasonicSensor, ContactSensor (ISensor)
  └────────────┬─────────────┘
               │  ISensor::tick()
               ▼
  ┌──────────────────────────┐
  │   SensorManager Registry │  Round-robin acoustic slot + CriticalSection snapshots
  └────────────┬─────────────┘
               │  Atomic getDescriptor() / getSnapshot()
               ▼
  ┌──────────────────────────┐
  │   I2cProtocol + I2cSlave │  <= 32-byte register frames + CRC-8/SMBUS (slaveWrite)
  └────────────┬─────────────┘
               │  I2C (GPIO 21 SDA, GPIO 22 SCL @ 0x20, 100 kHz, 3.3V + 4.7k pull-ups)
               ▼
  [     ESP32-S3 Master      ]  R9 write+STOP -> wait -> read; verifies DEVICE_INFO/DESC
```

### Key Files
- `include/node_config.h` — I2C address, ESP32 GPIO pin table, timing & range constants.
- `include/protocol_defs.h` — Shared binary register IDs, enums, packed packet structs (`<= 32` bytes).
- `src/hal/critical_section.h/.cpp` — RAII FreeRTOS `portMUX_TYPE` spinlock guard across dual cores and ISRs.
- `src/hal/echo_capture.h/.cpp` — GPIO `attachInterruptArg` (`IRAM_ATTR`) echo pulse capture.
- `src/sensors/sensor_base.h` & `sensor_types.h` — `ISensor` abstraction, metadata descriptors, `SensorSnapshot`.
- `src/sensors/sensor_manager.h/.cpp` — Static sensor registry, crosstalk-safe acoustic slot scheduler, atomic snapshots.
- `src/sensors/ultrasonic_sensor.h/.cpp` & `ultrasonic_math.h` — Non-blocking 4-pin HC-SR04 state machine and pure echo-to-mm conversion.
- `src/sensors/debouncer.h` & `contact_sensor.h/.cpp` — Pure testable `20 ms` debouncer and active-LOW bumper driver.
- `src/protocol/crc8.h/.cpp` — Zero-RAM-table CRC-8/SMBUS (`0x07`) generator/verifier.
- `src/protocol/i2c_protocol.h/.cpp` — Hardware-independent protocol dispatcher (unit-testable on host PC).
- `src/protocol/i2c_slave.h/.cpp` — Arduino-ESP32 `Wire` I2C slave wrapper preloading replies with `Wire.slaveWrite()`.
- `src/main.cpp` — Composition root, heartbeat LED (`GPIO 2`), optional Serial diagnostics (`115200`).

---

## Hardware Wiring (3.3V I2C + 5V HC-SR04 Voltage Divider)

Both the **classic ESP32 DevKit** sensor node and the **ESP32-S3 DriveLink** board operate at **3.3V logic**, so **no level shifter is needed on I2C**.

- **Do not tie the two boards' `3V3` rails together** — each board powers itself; share **`GND` only**.
- **I2C pull-ups:** Add one `4.7 kΩ` pull-up from `SDA` to `3.3V` and one `4.7 kΩ` pull-up from `SCL` to `3.3V` (internal ESP32 pull-ups are too weak).
- **Never connect HC-SR04 `ECHO` directly to an ESP32 GPIO** — `ECHO` is a `5V` signal and ESP32 GPIOs are **not 5V-tolerant**. Use a `1 kΩ / 2 kΩ` voltage divider (`5V × 2k / (1k + 2k) ≈ 3.3V`) on every `ECHO` line. The `2 kΩ` resistor to `GND` also ensures a disconnected `ECHO` wire is pulled LOW cleanly (`STATUS_TIMEOUT` instead of floating noise).

```text
DriveLink ESP32-S3 (3.3V)          Sensor node: classic ESP32 DevKit (3.3V)
--------------------------          ------------------------------------------
GPIO_SDA  <-------------------->    GPIO 21 (SDA)      4.7 kΩ pull-up to 3.3V on SDA
GPIO_SCL  <-------------------->    GPIO 22 (SCL)      4.7 kΩ pull-up to 3.3V on SCL
GND       <-------------------->    GND                (common ground is required)

HC-SR04 (5V)
-------------
VCC   <--- DevKit 5V / VIN pin (powered from USB / 5V supply)
GND   <--- GND
TRIG  <--- ESP32 GPIO (3.3V triggers HC-SR04)
ECHO  ---> 1 kΩ ---+---> ESP32 GPIO        5V × 2k / (1k + 2k) ≈ 3.3V
                   |
                  2 kΩ
                   |
                  GND
```

### ESP32 GPIO Pin Table (`include/node_config.h`)

| Function | GPIO | Notes |
| :--- | :--- | :--- |
| I2C Slave `SDA` / `SCL` | `21` / `22` | `4.7 kΩ` pull-ups to `3.3V` |
| Ultrasonic 1 (`us_front`) `TRIG` / `ECHO` | `25` / `34` | `ECHO` via `1 kΩ / 2 kΩ` divider (`34` is input-only, valid for `ECHO`) |
| Ultrasonic 2 (`us_rear`, optional) `TRIG` / `ECHO` | `26` / `35` | `ECHO` via `1 kΩ / 2 kΩ` divider |
| Bumpers (`INPUT_PULLUP`) | `27`, `32`, `33` | Do **not** use `34–39` (they lack internal pull-ups) |
| Status LED | `2` | Onboard LED on most classic ESP32 DevKits |

> **Bumper / Contact Switch Wiring (`INPUT_PULLUP`):**
> Wire each switch between its GPIO (`27`, `32`, `33`) and `GND`.
> - **Pressed (switch closed to `GND`):** pin reads `LOW` → reported value **`1`** (`pressed`).
> - **Released or broken wire (internal pull-up holds pin `HIGH`):** pin reads `HIGH` → reported value **`0`** (`released`).

---

## Build, Upload & Test (PlatformIO)

Tested with PlatformIO `espressif32 @ 9.0.0` (Arduino-ESP32 core `4.0.0` / `framework-arduinoespressif32 @ 4.40000.0`).

### Build & Flash ESP32 Firmware
```bash
pio run -e esp32dev
pio run -e esp32dev -t upload
pio device monitor -b 115200
```

Expected Serial output (even before connecting the ESP32-S3 master):
```text
ESP32 Sensor Node booting (I2C=0x20)...
[us_front] status=OK val_mm=342 seq=12 proto_err=0
```

### Run Protocol & Driver Unit Tests (Host PC)
```bash
pio test -e native_test
```

---

## Master Transaction Rule (Requirement R9)

The classic ESP32 hardware I2C slave cannot clock-stretch on reads, and replies are preloaded in `onReceive()` via `Wire.slaveWrite()`. Therefore the master must **always** write the command with an explicit `STOP`, wait for the slave to preload the reply, and read in a separate transaction (never use a repeated `START`).

See [docs/protocol.md](docs/protocol.md) for byte-level register specifications, [docs/esp32s3_master_example.cpp](docs/esp32s3_master_example.cpp) for an R9-compliant master sketch, and [bot_integration/implementation_plan.md](bot_integration/implementation_plan.md) + [bot_integration/bot_deployment_steps.md](bot_integration/bot_deployment_steps.md) for step-by-step robot integration instructions.
