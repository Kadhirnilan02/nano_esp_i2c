# Step-by-Step Guide: Installing & Testing on the Robot

Follow these steps **in order**. Do not skip the voltage check before connecting the ESP32-S3.

---

## Step 1 — Gather Hardware

* 1× Arduino Nano V3.0 (ATmega328P, 5V)
* 1× ESP32-S3 dev board (3.3V logic)
* 1× HC-SR04 4-pin ultrasonic sensor (5V)
* 1× 4-channel bidirectional I2C logic level shifter (BSS138, labeled `HV`/`LV`)
* Breadboard + jumper wires (keep `SDA`/`SCL` wires under 25 cm)
* Common `5V` power / USB power during bench test

---

## Step 2 — Flash & Verify the Arduino Nano Alone

1. Wire **only** the HC-SR04 to the Nano:
   | HC-SR04 Pin | Arduino Nano Pin |
   | :--- | :--- |
   | `VCC` | `5V` |
   | `GND` | `GND` |
   | `TRIG` | `D4` |
   | `ECHO` | `D2` |
2. Plug the Nano into your PC via USB and upload:
   ```powershell
   cd C:\Users\tkadh\Downloads\RIG\nano_i2c_sensor_node
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -e nanoatmega328new -t upload
   ```
   *(If you get `stk500_getsync()`, your Nano uses the old bootloader—run `-e nanoatmega328` instead.)*
3. Open the Serial Monitor (`115200` baud):
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" device monitor -b 115200
   ```
4. **Pass criteria:**
   * Nano `D13` LED blinks steadily (`0.5 s` on / `0.5 s` off).
   * Serial prints `[us_front] status=OK val_mm=... seq=... proto_err=0`.
   * `seq` keeps incrementing every cycle and `val_mm` tracks hand distance accurately (`20`–`4000` mm).

---

## Step 3 — Wire the Level Shifter & Power Rails (Safety Check)

1. Unplug USB from both boards before wiring.
2. Wire the **BSS138 Level Shifter**:
   | Nano (5V Side) | Level Shifter | ESP32-S3 (3.3V Side) |
   | :--- | :--- | :--- |
   | `5V` | `HV` / `LV` | `3V3` |
   | `GND` | `GND` ↔ `GND` | `GND` |
   | `A4 (SDA)` | `HV1` ↔ `LV1` | `GPIO 8` (or your chosen SDA pin) |
   | `A5 (SCL)` | `HV2` ↔ `LV2` | `GPIO 9` (or your chosen SCL pin) |
3. **Multimeter sanity check (recommended):** Power both boards, verify `HV`–`GND` ≈ `5.0V` and `LV`–`GND` ≈ `3.3V`, and verify neither `LV1` nor `LV2` exceeds `3.3V`.

---

## Step 4 — Verify I2C Address `0x20` from ESP32-S3

1. Upload a simple I2C scanner (or jump directly to Step 5) on the ESP32-S3 with `Wire.begin(8, 9, 100000);`.
2. **Pass criteria:** Scanner detects a device at **`0x20`**.
   * *If not detected:*
     * Swap/verify `SDA` (`A4`) vs `SCL` (`A5`) — they must not be crossed.
     * Confirm `GND` is shared across Nano, level shifter, and ESP32-S3.
     * Confirm `HV` has `5V` and `LV` has `3.3V` (BSS138 shifters will not pass signals if `LV` or `HV` is unpowered).

---

## Step 5 — Run Self-Discovery & Live Polling on ESP32-S3

1. Copy `include/protocol_defs.h` into your ESP32-S3 project's `include/` folder.
2. Use `docs/esp32s3_master_example.cpp` as your starting `main.cpp` on the ESP32-S3 (update `kEspSdaPin` and `kEspSclPin` if your robot uses different GPIOs).
3. Flash the ESP32-S3 and open its Serial Monitor (`115200`).
4. **Pass criteria:**
   * Boot output prints:
     ```text
     Discovered Nano node_id=1 proto=1.0 sensors=1
       [0] id=0 name=us_front type=1 unit=1 range=[20..4000]
     ```
   * Continuous loop prints:
     ```text
     [us_front] status=0 val=315 seq=42 age=18ms
     ```
   * Zero `I2C/CRC error` messages during normal operation.

---

## Step 6 — Mount on the Robot & Run Motor-Noise Stress Test

1. Mount the HC-SR04 firmly with vibration-damping standoffs (hot glue / silicone pads) facing forward, clear of wheel/chassis edges that cause false close echoes.
2. Secure all jumper wires (use Dupont lock headers, JST-XH, or soldered perfboard—loose breadboard wires vibrate loose on a moving robot!).
3. Power the robot motors at 25%, 50%, and 100% throttle while watching the ESP32-S3 log for 60 seconds:
   * **Pass criteria:** `< 1%` CRC retries, `age_ms` stays under `150 ms`, and no I2C bus lockups.
   * *If CRC errors spike when motors spin:* shorten `SDA/SCL`, route them away from motor power wires, add `4.7 kΩ` pull-ups on both `3.3V` and `5V` sides, and add `100 nF` decoupling capacitors near the HC-SR04 `VCC`/`GND`.

---

## Step 7 — Wiring Sensor Data Into Robot Motion Logic

The sensor node (and DriveLink) only report measurements and honest status codes — the robot's control software decides when to slow down or stop.

In your robot control loop, follow this rule strictly:
* **Only `status == 0` (`STATUS_OK`)** combined with a valid `CRC-8` and fresh `age_ms < 250` counts as a valid distance measurement:
  * `val_mm < 250` → stop forward motion / turn away.
* **Every other status (`STATUS_TIMEOUT`, `STATUS_NOT_READY`, `STATUS_OUT_OF_RANGE`, `STATUS_FAULT`, etc.) means "unknown"** — **never** treat `STATUS_TIMEOUT` as "path is clear", because a loose `ECHO` wire, unpowered sensor, or soft/angled obstacle also produces `STATUS_TIMEOUT`.
* When status is anything other than `STATUS_OK`, `age_ms >= 250`, or `3+` consecutive I2C/CRC errors occur → slow down or enter a safe stop and log a sensor-node fault.
