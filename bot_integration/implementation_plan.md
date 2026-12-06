# Bot Integration Implementation Plan — Classic ESP32 + ESP32-S3 Sensor Subsystem

This plan takes the sensor node subsystem (`esp32dev` I2C slave) from a compiled codebase to a verified, noise-hardened module running on your physical robot.

---

## Overview of Phases

| Phase | Goal | Verification Gate |
| :--- | :--- | :--- |
| **Phase 1: ESP32 Node Bench Bring-Up** | Verify classic ESP32 + HC-SR04 + bumpers standalone | Serial Monitor prints changing `val_mm` (`20..4000`) & `status=OK` without hanging |
| **Phase 2: 3.3V I2C Bus & ECHO Divider Safety** | Verify `ECHO` voltage divider (`<= 3.3V`) & bus scan | Multimeter confirms `<= 3.3V` on `ECHO` GPIO; ESP32-S3 I2C scanner finds `0x20` cleanly |
| **Phase 3: ESP32-S3 Self-Discovery (R9)** | Verify separate write+STOP / wait / read polling & CRC-8 | ESP32-S3 prints sensor metadata and live readings with `0` CRC errors |
| **Phase 4: Mechanical & Electrical Hardening on Bot** | Mount sensors & route wires away from motor noise | Readings stay clean (`CRC` error rate < 1%) while motors spin at 25/50/100% |
| **Phase 5: Multi-Sensor Verification** | Verify ultrasonic turn-taking + debounced bumpers | ESP32-S3 sees all fixed-index sensors cleanly with no bumper flicker |
| **Phase 6: Robot Control Integration & Failsafes** | Feed sensor status + distance into motion logic | Robot treats every non-`STATUS_OK` status (including `TIMEOUT`) as unknown and slows/stops safely |

---

## Phase Details

### Phase 1: ESP32 Node Bench Bring-Up
1. Flash `src/main.cpp` onto the classic ESP32 DevKit (`esp32dev`) using PlatformIO (`pio run -e esp32dev -t upload`).
2. Wire the 5V HC-SR04 with a **`1 kΩ / 2 kΩ` voltage divider on `ECHO`** (`TRIG -> GPIO 25`, `ECHO -> divider -> GPIO 34`, `VCC -> 5V`, `GND -> GND`).
3. Confirm heartbeat LED (`GPIO 2`) blinks every `500 ms` and Serial (`115200`) reports `OK`, `OUT_OF_RANGE`, and `TIMEOUT` cleanly as you move targets and point into open air.

### Phase 2: 3.3V I2C Bus & ECHO Divider Safety
1. Connect the classic ESP32 (`GPIO 21 SDA`, `GPIO 22 SCL`) directly to the ESP32-S3 (`SDA`, `SCL`), with **`4.7 kΩ` pull-ups to `3.3V`** on both lines and a shared **`GND`**. Do not join `3V3` power rails across boards.
2. **Pre-power check:** Measure `ECHO` at `GPIO 34` with a multimeter to verify it never exceeds `3.3V`.
3. Run a basic I2C scanner on the ESP32-S3 at `100 kHz` and confirm `0x20` responds reliably with `proto_err = 0`.

### Phase 3: ESP32-S3 Self-Discovery & Polling (R9)
1. Copy `include/protocol_defs.h` into your ESP32-S3 firmware project's `include/` directory so both MCUs share the exact same packed structs.
2. Use the R9-compliant transaction pattern from `docs/esp32s3_master_example.cpp`:
   * Write `[cmd, arg]` with `Wire.endTransmission(true)` (`STOP`), wait `>= reply_ready_ms`, then call `Wire.requestFrom(...)` in a separate transaction.
   * At boot: read `REG_DEVICE_INFO (0x00)` → check `magic == 0x534E` & `proto_major` → verify `REG_SENSOR_DESC (0x01, i)` for `0 .. sensor_count - 1`.
3. Unplug/replug the HC-SR04 `ECHO` jumper during testing (both motors off and motors running) to verify the ESP32-S3 receives `STATUS_TIMEOUT`, never `STATUS_OK`.

### Phase 4: Mounting & Electrical Hardening on the Robot
1. **Keep I2C wires short (< 25–30 cm)** and routed away from DC motor wires, motor drivers, and ESCs.
2. Twist `SDA` with `GND` and `SCL` with `GND` (or use shielded cable) if motor noise causes CRC errors.
3. Once `ENABLE_SERIAL_DIAG` is no longer needed on the robot, you can set `-DENABLE_SERIAL_DIAG=0` in `platformio.ini`.

### Phase 5: Multi-Sensor Expansion (Ultrasonics + Bumpers)
1. **Adding a second HC-SR04:** `node_config.h` reserves `GPIO 26` (`TRIG`) and `GPIO 35` (`ECHO`, through its own `1 kΩ / 2 kΩ` divider). Instantiate a second `sensors::UltrasonicSensor` in `src/main.cpp` and register it with `g_sensor_manager`; `SensorManager` alternates ultrasonic triggers to prevent acoustic crosstalk while keeping each sensor's refresh under `~120 ms`.
2. **Bumpers (`ContactSensor`):** Wired between `GPIO 27` / `GPIO 32` / `GPIO 33` and `GND` using `INPUT_PULLUP` (`LOW = 1 pressed`, `HIGH / open = 0 released`) with `20 ms` non-blocking debounce.

### Phase 6: Robot Failsafe Integration
Treat sensor data as **untrusted unless all 4 checks pass** on the master:
1. I2C transfer succeeded (`Wire.requestFrom` returned expected byte count).
2. `CRC-8` verified (and echoed command/arg match once frozen v1 is active).
3. `reading.status == proto::STATUS_OK` (every other status, including `STATUS_TIMEOUT`, means **unknown**).
4. `reading.age_ms < 250` (not stale from a hung/reset node).

If any check fails, slow down or stop the drive base safely rather than driving blind.
