# I2C Binary Protocol Specification (v1.0)

* **Slave Address:** `0x20` (7-bit, configurable via `-DI2C_NODE_ADDR=...`)
* **Bus Speed:** 100 kHz Standard Mode (recommended initial bring-up)
* **Endianness:** Little-endian for all multi-byte integers
* **Maximum Frame Size:** 32 bytes (fits inside hardware I2C TX/RX FIFO / Wire buffer)
* **Integrity Check:** Final byte of every response packet is `CRC-8/SMBUS` (polynomial `0x07`, init `0x00`, no reflection, no final XOR) computed over all preceding bytes in that packet.

---

## Transaction Pattern

Every read follows a two-step I2C register transaction:
1. **Master Write:** `[REG_CMD]` or `[REG_CMD, ARG0]`
2. **Master Read:** Request the fixed response length for `REG_CMD` and verify the trailing `crc8` byte.

---

## Register Map

### `0x00` — `REG_DEVICE_INFO` (Write `[0x00]`, Read **16 bytes**)

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | `uint16_t` | `magic` | `0x534E` (`'N','S'` in little-endian) |
| `2` | `uint8_t` | `proto_major` | Protocol major version (`1`) |
| `3` | `uint8_t` | `proto_minor` | Protocol minor version (`0`) |
| `4` | `uint8_t` | `node_id` | Logical node identifier (`0x01`) |
| `5` | `uint8_t` | `fw_major` | Firmware major version |
| `6` | `uint8_t` | `fw_minor` | Firmware minor version |
| `7` | `uint8_t` | `sensor_count` | Number of registered sensors (`0..8`) |
| `8` | `uint16_t` | `capabilities` | Bitmask: bit0 SelfDesc, bit1 CRC8, bit2 Bulk, bit3 Age |
| `10` | `uint32_t` | `uptime_ms` | Sensor node monotonic `millis()` |
| `14` | `uint8_t` | `last_proto_err` | Last protocol error (`0=ERR_NONE`) |
| `15` | `uint8_t` | `crc8` | CRC-8 over bytes `0..14` |

### `0x01` — `REG_SENSOR_DESC` (Write `[0x01, sensor_index]`, Read **30 bytes**)

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | `uint8_t` | `sensor_index` | Echoed `0..N-1`, or `0xFF` if invalid index |
| `1` | `uint8_t` | `sensor_id` | Stable logical ID assigned to this sensor |
| `2` | `uint8_t` | `sensor_type` | `1=ULTRASONIC`, `2=CONTACT`, `3=DIGITAL_IN`, `4=ANALOG_RAW` |
| `3` | `uint8_t` | `data_type` | `1=INT32`, `2=UINT32`, `3=BOOL` |
| `4` | `uint8_t` | `unit` | `0=NONE`, `1=MM`, `2=CM`, `3=BOOL`, `4=MV`, `5=PERCENT`, `6=RAW` |
| `5` | `int8_t` | `scale_exp` | Physical value = `value * 10^scale_exp` |
| `6` | `uint8_t` | `flags` | bit0 `ENABLED`, bit1 `ACTIVE` |
| `7` | `uint16_t` | `sample_period_ms` | Nominal refresh interval |
| `9` | `int32_t` | `min_value` | Valid lower bound (in sensor units) |
| `13` | `int32_t` | `max_value` | Valid upper bound (in sensor units) |
| `17` | `char[12]` | `name` | Null-padded ASCII identifier (e.g. `"us_front"`) |
| `29` | `uint8_t` | `crc8` | CRC-8 over bytes `0..28` |

### `0x02` — `REG_SENSOR_READING` (Write `[0x02, sensor_index]`, Read **11 bytes**)

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | `uint8_t` | `sensor_index` | Echoed `0..N-1`, or `0xFF` if invalid |
| `1` | `uint8_t` | `sensor_id` | Sensor logical ID |
| `2` | `uint8_t` | `status` | `0=OK`, `1=NOT_READY`, `2=OUT_OF_RANGE`, `3=TIMEOUT`, `4=FAULT`, `5=DISABLED`, `0xFE=INVALID_INDEX` |
| `3` | `uint8_t` | `seq` | Wrapping update counter (`0..255`) |
| `4` | `uint16_t` | `age_ms` | Milliseconds since sample was captured (`0xFFFF` saturated / not ready) |
| `6` | `int32_t` | `value` | Latest reading (only trust when `status == 0` or inspect `OUT_OF_RANGE`) |
| `10` | `uint8_t` | `crc8` | CRC-8 over bytes `0..9` |

### `0x03` — `REG_BULK_READINGS` (Write `[0x03, start_index]`, Read **28 bytes**)

Reads up to `4` sensors starting at `start_index` in one transaction:

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | `uint8_t` | `start_index` | Requested starting index |
| `1` | `uint8_t` | `total_sensors` | Total sensors registered on Nano |
| `2` | `uint8_t` | `entry_count` | Valid entries populated (`0..4`) |
| `3` | `24B` | `entries[4]` | 4 × `{uint8_t sensor_id, uint8_t status, int32_t value}` |
| `27` | `uint8_t` | `crc8` | CRC-8 over bytes `0..26` |

### `0x04` — `REG_ERROR_STATUS` (Write `[0x04]`, Read **4 bytes**)

Reading `REG_ERROR_STATUS` returns the most recent protocol error and clears the stored error state (`last_proto_err` / `error_cmd` reset to `ERR_NONE` / `0`). Zero-length I2C probes/scans do not trigger an error and leave the previous reply unchanged.

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0` | `uint8_t` | `marker` | `0xEE` |
| `1` | `uint8_t` | `last_cmd` | Last command byte received |
| `2` | `uint8_t` | `error_code` | `0=NONE`, `1=UNKNOWN_CMD`, `2=BAD_ARG_LEN`, `3=BAD_SENSOR_IDX` |
| `3` | `uint8_t` | `crc8` | CRC-8 over bytes `0..2` |
