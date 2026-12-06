# I2C Binary Protocol v1.0 Proposal (Pending Review & Freeze)

> **Status:** Draft proposal for Task 13 (#14). Code structs in `include/protocol_defs.h` will be updated in Task 14 **after** Task 11 timing (`[TBD]`) is measured on the bench and v1 is reviewed and frozen. Once frozen, any wire-format change must increment `kProtoMajor`.

* **Slave Address:** `0x20` (7-bit)
* **Bus Speed:** `100 kHz` Standard Mode
* **Logic Level:** `3.3V` (classic ESP32 DevKit ↔ ESP32-S3, `4.7 kΩ` pull-ups to `3.3V`, common `GND`)
* **Endianness:** Little-endian for all multi-byte integers
* **Fixed Reply Length:** **32 bytes for every command** (matches the classic ESP32 hardware TX buffer so unread leftover bytes cannot accumulate)
* **Reply Header:** Bytes `0..1` of every reply echo `[echo_cmd, echo_arg]` (`echo_arg = 0x00` for 1-byte commands) so the master can verify the reply corresponds to the latest command
* **Unused Bytes:** Zero-padded (`0x00`) through byte `30`
* **Integrity Check:** Byte `31` of every reply is `CRC-8/SMBUS` (polynomial `0x07`, init `0x00`, no reflection, no final XOR) computed over bytes `0..30`

---

## Master Transaction Rule (Requirement R9)

The classic ESP32 I2C slave cannot clock-stretch on reads and preloads replies in `onReceive()` via `Wire.slaveWrite()`. Every read **must** follow this sequence (never a repeated `START`):

1. **Write command with STOP:** Master sends `[REG_CMD]` or `[REG_CMD, ARG0]` and terminates with `STOP` (`Wire.endTransmission(true)`).
2. **Wait:** Master waits at least `reply_ready_ms` (`[TBD — measure worst-case STOP-to-slaveWrite time in Task 11 + margin]`).
3. **Separate Read:** Master reads **32 bytes** (`Wire.requestFrom(0x20, 32)`).
4. **Verify:** Master checks `crc8` (byte `31` over bytes `0..30`) and verifies `reply[0] == REG_CMD` and `reply[1] == ARG0` (or `0x00` for 1-byte commands).

---

## Timing & Freshness

| Parameter | Value / Budget | Notes |
| :--- | :--- | :--- |
| I2C clock frequency | `100 kHz` | Dedicated I2C bus |
| Boot ready time | `~200 ms` | Time after power-on before polling |
| Reply-ready wait (`STOP` → `Read`) | `[TBD] ms` | To be filled from Task 11 bench measurement + margin |
| Ultrasonic update period | `<= ~120 ms` | `60 ms` single HC-SR04; round-robin (`30 ms` quiet gap) if 2 installed |
| Normal `age_ms` | `0..120 ms` | Recommended master staleness threshold: `< 250 ms` |

---

## Fixed v1 Sensor List (Requirement R5)

DriveLink verifies this fixed index order at startup via `REG_DEVICE_INFO` and `REG_SENSOR_DESC`:

| Index | `sensor_id` | `name` | `sensor_type` | `data_type` | `unit` | Valid Range | Notes |
| :---: | :---: | :--- | :--- | :--- | :--- | :--- | :--- |
| `0` | `0` | `"us_front"` | `1` (`ULTRASONIC`) | `1` (`INT32`) | `1` (`MM`) | `20..4000` | Front 5V HC-SR04 (`ECHO` via `1k/2k` divider) |
| `1` | `1` | `"bump_left"` | `2` (`CONTACT`) | `3` (`BOOL`) | `3` (`BOOL`) | `0..1` | Left bumper (`INPUT_PULLUP`: `1=pressed`, `0=released`) |
| `2` | `2` | `"bump_right"` | `2` (`CONTACT`) | `3` (`BOOL`) | `3` (`BOOL`) | `0..1` | Right bumper (`INPUT_PULLUP`: `1=pressed`, `0=released`) |

---

## Status Values & When Each Is Sent

Only `STATUS_OK` represents a valid measurement. Every other status means **unknown** to the robot controller.

| Code | Name | Meaning & Condition When Sent |
| :---: | :--- | :--- |
| `0x00` | `STATUS_OK` | Valid ultrasonic distance in `[20..4000]` mm, or valid debounced bumper state (`0`/`1`). |
| `0x01` | `STATUS_NOT_READY` | Sensor initialized, awaiting first completed reading (startup) or unused ultrasonic slot. |
| `0x02` | `STATUS_OUT_OF_RANGE` | Echo pulse measured, but computed distance `< 20 mm` or `> 4000 mm`. |
| `0x03` | `STATUS_TIMEOUT` | No echo falling edge within `25 ms` timeout (open space, soft/angled target, or unplugged `ECHO` pulled LOW by `2 kΩ` divider). |
| `0x04` | `STATUS_FAULT` | Hardware/wiring fault: `attachInterruptArg` failed at `init()`, or `ECHO` still `HIGH` when trigger starts (`[verify clone sensor behavior in Task 15]`). |
| `0xFE` | `STATUS_INVALID_INDEX` | Master requested a `sensor_index >= sensor_count` (or omitted index byte). |

*(Unused `STATUS_DISABLED`, unused `CAP_*` bits, and unused unit/data-type enums can be trimmed in v1.)*

---

## Protocol Error Codes (`REG_ERROR_STATUS`)

| Code | Name | Cause |
| :---: | :--- | :--- |
| `0x00` | `ERR_NONE` | No protocol error since boot or last `REG_ERROR_STATUS` read. |
| `0x01` | `ERR_UNKNOWN_CMD` | Unrecognized command byte received. |
| `0x02` | `ERR_BAD_ARG_LEN` | Required index argument byte missing (e.g. `REG_SENSOR_DESC` or `REG_SENSOR_READING` sent with 1 byte). |
| `0x03` | `ERR_BAD_SENSOR_IDX` | `sensor_index >= sensor_count`. |

**Read-clears rule:** Reading `REG_ERROR_STATUS` (`0x04`) returns `failed_cmd` and `error_code`, and resets both to `0` (`ERR_NONE`). Zero-length I2C probes/scans (`rx_len == 0`) do not set an error and leave the previous reply unchanged.

---

## Register Map (All Replies = 32 Bytes)

### `0x00` — `REG_DEVICE_INFO` (Write `[0x00]`, Read **32 bytes**)

| Offset | Size | Type | Field | Description |
| :---: | :---: | :--- | :--- | :--- |
| `0` | `1` | `uint8_t` | `echo_cmd` | `0x00` |
| `1` | `1` | `uint8_t` | `echo_arg` | `0x00` |
| `2` | `2` | `uint16_t` | `magic` | `0x534E` (`'N','S'` in little-endian) |
| `4` | `1` | `uint8_t` | `proto_major` | `1` |
| `5` | `1` | `uint8_t` | `proto_minor` | `0` |
| `6` | `1` | `uint8_t` | `node_id` | `0x01` |
| `7` | `1` | `uint8_t` | `fw_major` | Firmware major version |
| `8` | `1` | `uint8_t` | `fw_minor` | Firmware minor version |
| `9` | `1` | `uint8_t` | `sensor_count` | Number of fixed sensors (`3`) |
| `10` | `4` | `uint32_t` | `uptime_ms` | Sensor node monotonic `millis()` |
| `14` | `1` | `uint8_t` | `last_proto_err` | Current `ProtoErrorCode` |
| `15` | `16` | `uint8_t[16]` | `reserved` | Zero-padded (`0x00`) |
| `31` | `1` | `uint8_t` | `crc8` | CRC-8/SMBUS over bytes `0..30` |

### `0x01` — `REG_SENSOR_DESC` (Write `[0x01, sensor_index]`, Read **32 bytes**)

| Offset | Size | Type | Field | Description |
| :---: | :---: | :--- | :--- | :--- |
| `0` | `1` | `uint8_t` | `echo_cmd` | `0x01` |
| `1` | `1` | `uint8_t` | `echo_arg` | Requested `sensor_index` (or `0x00` if omitted) |
| `2` | `1` | `uint8_t` | `sensor_index` | `0..N-1`, or `0xFF` if invalid |
| `3` | `1` | `uint8_t` | `sensor_id` | Stable logical ID |
| `4` | `1` | `uint8_t` | `sensor_type` | `1=ULTRASONIC`, `2=CONTACT` |
| `5` | `1` | `uint8_t` | `data_type` | `1=INT32`, `3=BOOL` |
| `6` | `1` | `uint8_t` | `unit` | `1=MM`, `3=BOOL` |
| `7` | `1` | `int8_t` | `scale_exp` | `0` |
| `8` | `1` | `uint8_t` | `flags` | `bit0 = ENABLED` |
| `9` | `2` | `uint16_t` | `sample_period_ms` | Nominal sample interval |
| `11` | `4` | `int32_t` | `min_value` | Valid lower bound |
| `15` | `4` | `int32_t` | `max_value` | Valid upper bound |
| `19` | `12` | `char[12]` | `name` | Null-padded ASCII name |
| `31` | `1` | `uint8_t` | `crc8` | CRC-8/SMBUS over bytes `0..30` |

### `0x02` — `REG_SENSOR_READING` (Write `[0x02, sensor_index]`, Read **32 bytes**)

| Offset | Size | Type | Field | Description |
| :---: | :---: | :--- | :--- | :--- |
| `0` | `1` | `uint8_t` | `echo_cmd` | `0x02` |
| `1` | `1` | `uint8_t` | `echo_arg` | Requested `sensor_index` (or `0x00` if omitted) |
| `2` | `1` | `uint8_t` | `sensor_index` | `0..N-1`, or `0xFF` if invalid |
| `3` | `1` | `uint8_t` | `sensor_id` | Stable logical ID |
| `4` | `1` | `uint8_t` | `status` | `SensorStatus` |
| `5` | `1` | `uint8_t` | `seq` | Wrapping update counter (`0..255`) |
| `6` | `2` | `uint16_t` | `age_ms` | Sample age in ms (`0xFFFF` saturated / not ready) |
| `8` | `4` | `int32_t` | `value` | Latest reading (`mm` or `0`/`1`) |
| `12` | `19` | `uint8_t[19]` | `reserved` | Zero-padded (`0x00`) |
| `31` | `1` | `uint8_t` | `crc8` | CRC-8/SMBUS over bytes `0..30` |

### `0x03` — `REG_ALL_READINGS` (Write `[0x03]` or `[0x03, 0x00]`, Read **32 bytes**)

Replaces `REG_BULK_READINGS` so DriveLink fetches all ultrasonic values, bumper states, statuses, and ages in a single R9 exchange.

| Offset | Size | Type | Field | Description |
| :---: | :---: | :--- | :--- | :--- |
| `0` | `1` | `uint8_t` | `echo_cmd` | `0x03` |
| `1` | `1` | `uint8_t` | `echo_arg` | `0x00` (or echoed arg byte) |
| `2` | `1` | `uint8_t` | `sensor_count` | Number of active sensors (`3`) |
| `3` | `1` | `uint8_t` | `seq` | Node reading cycle counter (`0..255`) |
| `4` | `2` | `uint16_t` | `us0_age_ms` | `us_front` age in ms (`0xFFFF` if not ready) |
| `6` | `2` | `uint16_t` | `us0_mm` | `us_front` distance in mm |
| `8` | `1` | `uint8_t` | `us0_status` | `SensorStatus` for `us_front` |
| `9` | `2` | `uint16_t` | `us1_age_ms` | Reserved for 2nd ultrasonic (`0xFFFF` when unused) |
| `11` | `2` | `uint16_t` | `us1_mm` | Reserved for 2nd ultrasonic (`0`) |
| `13` | `1` | `uint8_t` | `us1_status` | `STATUS_NOT_READY` (`0x01`) when unused |
| `14` | `1` | `uint8_t` | `bumper_mask` | Bit `0` = `bump_left`, bit `1` = `bump_right` (`1=pressed`, `0=released`) |
| `15` | `1` | `uint8_t` | `bumper_valid_mask` | Bit `0`/`1` = `1` when corresponding bumper has `STATUS_OK` |
| `16` | `2` | `uint16_t` | `bumper_age_ms` | Max age in ms across active bumpers |
| `18` | `13` | `uint8_t[13]` | `reserved` | Zero-padded (`0x00`) |
| `31` | `1` | `uint8_t` | `crc8` | CRC-8/SMBUS over bytes `0..30` |

### `0x04` — `REG_ERROR_STATUS` (Write `[0x04]`, Read **32 bytes**)

| Offset | Size | Type | Field | Description |
| :---: | :---: | :--- | :--- | :--- |
| `0` | `1` | `uint8_t` | `echo_cmd` | `0x04` |
| `1` | `1` | `uint8_t` | `echo_arg` | `0x00` |
| `2` | `1` | `uint8_t` | `marker` | `0xEE` |
| `3` | `1` | `uint8_t` | `failed_cmd` | Command byte that caused `error_code` (`0x00` if none) |
| `4` | `1` | `uint8_t` | `error_code` | `ProtoErrorCode` |
| `5` | `26` | `uint8_t[26]` | `reserved` | Zero-padded (`0x00`) |
| `31` | `1` | `uint8_t` | `crc8` | CRC-8/SMBUS over bytes `0..30` |
