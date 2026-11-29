# Bot Integration Implementation Plan — Nano + ESP32-S3 Sensor Subsystem

This plan takes the `nano_i2c_sensor_node` subsystem from a compiled codebase to a verified, noise-hardened module running on your physical robot.

---

## Overview of Phases

| Phase | Goal | Verification Gate |
| :--- | :--- | :--- |
| **Phase 1: Nano Bench Bring-Up** | Verify Nano + HC-SR04 standalone | Serial Monitor prints changing `val_mm` (`20..4000`) & `status=OK` without hanging |
| **Phase 2: I2C Bus & Voltage Safety** | Verify 5V↔3.3V level shifting & bus detection | Multimeter confirms `3.3V` max on ESP side; ESP32-S3 I2C scanner finds `0x20` |
| **Phase 3: ESP32-S3 Self-Discovery** | Integrate master discovery & CRC-8 polling | ESP32-S3 prints `"us_front"` metadata and live readings with `0` CRC errors |
| **Phase 4: Mechanical & Electrical Hardening on Bot** | Mount sensors & route wires away from motor noise | Readings stay clean (`CRC` error rate < 1%) while motors spin |
| **Phase 5: Multi-Sensor Expansion** | Add extra ultrasonics + contact/bump sensors | ESP32-S3 auto-discovers new sensors via `REG_SENSOR_DESC` with zero protocol changes |
| **Phase 6: Robot Control Integration & Failsafes** | Feed sensor status + distance into motion logic | Robot stops/slows safely on `STATUS_TIMEOUT`, `STATUS_FAULT`, or stale `age_ms` |

---

## Phase Details

### Phase 1: Nano Bench Bring-Up
1. Flash `src/main.cpp` onto the Arduino Nano V3.0 using PlatformIO (`nanoatmega328new`, or `nanoatmega328` for legacy 57600-baud clone bootloaders).
2. Wire only the Nano and HC-SR04 (`TRIG -> D4`, `ECHO -> D2`, `VCC -> 5V`, `GND -> GND`).
3. Confirm heartbeat LED (`D13`) blinks every `500 ms` and Serial (`115200`) reports `OK`, `OUT_OF_RANGE`, and `TIMEOUT` cleanly as you move targets and point into open air.

### Phase 2: I2C Bus & Voltage Safety
1. Wire a **BSS138 bidirectional I2C level shifter** between the Nano (`A4/A5`, 5V `HV` side) and ESP32-S3 (`SDA/SCL`, 3.3V `LV` side), sharing a common `GND`.
2. **Pre-power check:** Before connecting the ESP32-S3 data pins, verify continuity and ensure `LV` is `3.3V` and `HV` is `5.0V` (never connect Nano `A4/A5` directly to ESP32-S3!).
3. Run a basic I2C scanner on the ESP32-S3 at `100 kHz` and confirm address `0x20` responds reliably.

### Phase 3: ESP32-S3 Self-Discovery & Polling
1. Copy `include/protocol_defs.h` into your ESP32-S3 firmware project's `include/` directory so both MCUs share the exact same packed structs.
2. Port the discovery & polling helper from `docs/esp32s3_master_example.cpp` into your ESP32-S3 codebase:
   * At boot: read `REG_DEVICE_INFO (0x00)` → check `magic == 0x534E` & `proto_major == 1` → loop `REG_SENSOR_DESC (0x01, i)` for `0 .. sensor_count - 1`.
   * In your robot loop (every `50–100 ms`): read `REG_SENSOR_READING (0x02, i)` or `REG_BULK_READINGS (0x03, 0)` and **always check CRC-8 + `status` + `age_ms`**.
3. Unplug/replug the HC-SR04 `ECHO` jumper during testing to verify the ESP32-S3 sees `STATUS_TIMEOUT` / `STATUS_FAULT` instead of frozen old distances.

### Phase 4: Mounting & Electrical Hardening on the Robot
1. **Keep I2C wires short (< 25–30 cm)** and routed away from DC motor wires, motor drivers (L298N/TB6612/BTS7960), and ESCs.
2. Twist `SDA` with `GND` and `SCL` with `GND` (or use shielded cable) if motor noise causes CRC errors.
3. Add **4.7 kΩ external pull-ups** (to `3.3V` on the ESP32-S3 side and `5V` on the Nano side) if bus waveforms look sluggish on longer wires.
4. Once `ENABLE_SERIAL_DIAG` is no longer needed on the robot, you can set `-DENABLE_SERIAL_DIAG=0` in `platformio.ini` to save Flash/RAM and CPU time.

### Phase 5: Multi-Sensor Expansion (Ultrasonics + Contact Sensors)
1. **Adding more HC-SR04 sensors:**
   * Choose any free Nano digital pins (e.g. `D5`/`D6`, `D7`/`D8`, `D9`/`D10`) — `PcintEcho` works on all `D0..D13` and `A0..A3`.
   * Add pin constants in `include/node_config.h`, instantiate a new `sensors::UltrasonicSensor` in `src/main.cpp` with unique `sensor_id` (`1`, `2`, ...) and `PROGMEM` name, and call `g_sensor_manager.registerSensor(...)`.
   * `SensorManager` automatically alternates ultrasonic triggers (`exclusive_quiet_ms = 30 ms`) to prevent acoustic crosstalk.
2. **Adding Contact / Bump / Limit Switches:**
   * Create `src/sensors/contact_sensor.h/.cpp` implementing `sensors::ISensor` with `usesExclusiveSlot() == false`, `SENSOR_TYPE_CONTACT`, `DATA_TYPE_BOOL`, `UNIT_BOOL`, and software debounce (e.g. `20 ms`).
   * Register it in `g_sensor_manager`; the ESP32-S3 discovers it automatically on next boot.

### Phase 6: Robot Failsafe Integration
Treat sensor data as **untrusted unless all 4 checks pass** on the ESP32-S3:
1. I2C transfer succeeded (`Wire.requestFrom` returned expected byte count).
2. `CRC-8` verified.
3. `reading.status == proto::STATUS_OK`.
4. `reading.age_ms < 250` (not stale from a hung/reset Nano).

If consecutive I2C/CRC failures exceed a threshold (e.g., 3 failures or >300 ms without a valid frame), command the robot's drive base to **slow down or stop** rather than driving blind.
