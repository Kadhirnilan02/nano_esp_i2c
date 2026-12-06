# Runtime Parameters Reference

This note explains the key runtime fields shown in the Serial diagnostic log and the binary I2C protocol (`include/protocol_defs.h`, `docs/protocol.md`).

## 1. `status` (`SensorReadingPacket::status`, `uint8_t`)

| Value | Symbolic Name | Meaning |
| :--- | :--- | :--- |
| `0x00` | `STATUS_OK` | Fresh, valid reading. |
| `0x01` | `STATUS_NOT_READY` | Initialized, awaiting first reading. |
| `0x02` | `STATUS_OUT_OF_RANGE` | Measurement outside `[min_value, max_value]` (e.g. `< 20 mm` or `> 4000 mm`). |
| `0x03` | `STATUS_TIMEOUT` | No echo within timeout (`25 ms`) or disconnected `ECHO` pulled LOW by the `2 kΩ` divider resistor. |
| `0x04` | `STATUS_FAULT` | Hardware or wiring fault (e.g. `ECHO` stuck `HIGH`). |
| `0x05` | `STATUS_DISABLED` | Sensor disabled. |
| `0xFE` | `STATUS_INVALID_INDEX` | Requested sensor index does not exist. |

Only `STATUS_OK` represents a trusted obstacle distance; every other status means **unknown**.

## 2. `value` (`int32_t`, printed as `val_mm` in Serial diagnostics)

Signed 32-bit measurement value in the sensor's declared units (`UNIT_MM` for ultrasonics, `UNIT_BOOL` `0/1` for bumpers).

## 3. `seq` (`SensorReadingPacket::seq`, `uint8_t`)

Monotonically wrapping counter (`0..255`) incremented each time a sensor publishes a new reading snapshot.

## 4. `last_proto_err` (`DeviceInfoPacket::last_proto_err`, printed as `proto_err` in Serial diagnostics)

Most recent protocol-level error code (`0=ERR_NONE`, `1=ERR_UNKNOWN_CMD`, `2=ERR_BAD_ARG_LEN`, `3=ERR_BAD_SENSOR_IDX`), cleared when `REG_ERROR_STATUS` (`0x04`) is read.
