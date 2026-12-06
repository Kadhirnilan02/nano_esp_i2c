# Step-by-Step Guide: Installing & Testing on the Robot

Follow these steps **in order**. Do not skip the `ECHO` voltage-divider check before powering the ESP32 sensor node.

---

## Step 1 — Gather Hardware

* 1× Classic ESP32 DevKit (`esp32dev`, 3.3V logic) — sensor node
* 1× ESP32-S3 board (3.3V logic) — master / DriveLink controller
* 1–2× HC-SR04 4-pin ultrasonic sensors (5V)
* Bumper / limit switches (normally open, wired to `GND`)
* Resistors per HC-SR04 `ECHO` line: `1 kΩ` + `2 kΩ` (for the `5V → 3.3V` voltage divider)
* I2C bus pull-ups: 2× `4.7 kΩ` resistors (`SDA` to `3.3V`, `SCL` to `3.3V`)
* Breadboard + jumper wires (keep `SDA`/`SCL` wires under 25 cm)

---

## Step 2 — Flash & Verify the ESP32 Sensor Node Alone

1. Wire **only** the HC-SR04 to the classic ESP32 DevKit using the `1 kΩ / 2 kΩ` voltage divider on `ECHO`:
   | HC-SR04 Pin | Connection to ESP32 DevKit (`esp32dev`) |
   | :--- | :--- |
   | `VCC` | `5V` / `VIN` pin |
   | `GND` | `GND` |
   | `TRIG` | `GPIO 25` |
   | `ECHO` | `1 kΩ` series → `GPIO 34` with `2 kΩ` from `GPIO 34` to `GND` (`5V × 2k / (1k + 2k) ≈ 3.3V`) |

   **Multimeter safety check:** Before connecting `GPIO 34` (or right at power-on), verify `ECHO` never exceeds `3.3V` at the ESP32 pin.
2. Go to the project root folder, plug the ESP32 DevKit into your PC via USB, and upload:
   ```powershell
   pio run -e esp32dev -t upload
   ```
3. Open the Serial Monitor (`115200` baud):
   ```powershell
   pio device monitor -b 115200
   ```
4. **Pass criteria:**
   * ESP32 onboard LED (`GPIO 2`) blinks steadily (`0.5 s` on / `0.5 s` off).
   * Serial prints `[us_front] status=OK val_mm=... seq=... proto_err=0`.
   * `seq` keeps incrementing every cycle and `val_mm` tracks hand distance accurately (`20`–`4000` mm).

---

## Step 3 — Wire 3.3V I2C Between ESP32 Node and ESP32-S3 Master

1. Unplug USB from both boards before wiring.
2. Connect the two 3.3V boards directly (no level shifter needed):
   | ESP32-S3 Master (3.3V) | Classic ESP32 Sensor Node (3.3V) | Notes |
   | :--- | :--- | :--- |
   | `GPIO_SDA` (e.g. `GPIO 8`) | `GPIO 21` (`SDA`) | `4.7 kΩ` pull-up to `3.3V` |
   | `GPIO_SCL` (e.g. `GPIO 9`) | `GPIO 22` (`SCL`) | `4.7 kΩ` pull-up to `3.3V` |
   | `GND` | `GND` | Common ground required |
3. **Do not connect `3V3` of one board to `3V3` of the other.** Each board powers itself; only `GND` is shared.

---

## Step 4 — Verify I2C Address `0x20` from ESP32-S3

1. Upload a simple I2C scanner on the ESP32-S3 with `Wire.begin(8, 9, 100000);`.
2. **Pass criteria:** Scanner detects a device at **`0x20`**, and the sensor node's `proto_err` remains `0`.
   * *If not detected:*
     * Verify `SDA` (`GPIO 21`) and `SCL` (`GPIO 22`) are not swapped.
     * Confirm `GND` is shared between both ESP32 boards.
     * Confirm both `SDA` and `SCL` have `4.7 kΩ` pull-ups to `3.3V`.

---

## Step 5 — Run Self-Discovery & Live Polling on ESP32-S3 (R9)

1. Copy `include/protocol_defs.h` into your ESP32-S3 project's `include/` folder.
2. Use `docs/esp32s3_master_example.cpp` (which uses separate `endTransmission(true)` → `delay(kReplyWaitMs)` → `requestFrom` transactions per R9) as your test sketch on the ESP32-S3.
3. Flash the ESP32-S3 and open its Serial Monitor (`115200`).
4. **Pass criteria:**
   * Boot output prints:
     ```text
     Discovered ESP32 node_id=1 proto=1.0 sensors=3
       [0] id=0 name=us_front type=1 unit=1 range=[20..4000]
       [1] id=1 name=bump_left type=2 unit=3 range=[0..1]
       [2] id=2 name=bump_right type=2 unit=3 range=[0..1]
     ```
   * Continuous loop prints changing `us_front` distances and `0/1` bumper states with zero `I2C/CRC error` messages.

---

## Step 6 — Mount on the Robot & Run Motor-Noise Stress Test

1. Mount the HC-SR04 and bumper switches firmly, keeping `SDA`/`SCL` short (`< 25 cm`) and routed away from DC motor wires and motor drivers.
2. Secure all connectors (JST / Dupont locks / soldered perfboard).
3. Power the robot motors at 25%, 50%, and 100% throttle while logging ESP32-S3 polling:
   * **Pass criteria:** `< 1%` CRC retries, `age_ms` stays low, unplugging `ECHO` gives `STATUS_TIMEOUT` (never `STATUS_OK`), and there are no I2C bus lockups.
   * Record measured numbers in `docs/bench-results.md`.

---

## Step 7 — Wiring Sensor Data Into Robot Motion Logic

The sensor node (and DriveLink) only report measurements and honest status codes — the robot's control software decides when to slow down or stop.

In your robot control loop, follow this rule strictly:
* **Only `status == 0` (`STATUS_OK`)** combined with a valid `CRC-8` and fresh `age_ms < 250` counts as a valid distance measurement:
  * `val_mm < 250` → stop forward motion / turn away.
* **Every other status (`STATUS_TIMEOUT`, `STATUS_NOT_READY`, `STATUS_OUT_OF_RANGE`, `STATUS_FAULT`, etc.) means "unknown"** — **never** treat `STATUS_TIMEOUT` as "path is clear", because a loose `ECHO` wire, unpowered sensor, or soft/angled obstacle also produces `STATUS_TIMEOUT`.
* When status is anything other than `STATUS_OK`, `age_ms >= 250`, or `3+` consecutive I2C/CRC errors occur → slow down or enter a safe stop and log a sensor-node fault.
