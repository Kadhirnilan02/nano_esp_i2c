# Bench Test Results

Record **real hardware measurements** below during bench testing (Tasks 11, 15, and 16). Leave fields marked `[TBD]` until measured on physical hardware.

- **Date:** `[TBD]`
- **Hardware Setup:** Classic ESP32 DevKit (`esp32dev`) ↔ Master ESP32/ESP32-S3 (`100 kHz`, `4.7 kΩ` pull-ups to `3.3V`), HC-SR04 (`1 kΩ / 2 kΩ` `ECHO` divider)

---

## Task 11 — ESP32 I2C Slave Bench Checks (Part 2)

1. **Reply-ready time (STOP → `slaveWrite()` complete, worst-case with ultrasonics + Serial):**
   - Measured worst-case time: `[TBD] ms`
   - Safety margin chosen for v1 `docs/protocol.md`: `[TBD] ms`
2. **Does `Wire.slaveWrite()` replace or append?**
   - Test (write command A, skip read, write command B, read): `[TBD — replaces / appends]`
3. **Too-early read (0 ms delay after STOP):**
   - Observed behavior: `[TBD]`
4. **Leftover bytes (short read e.g. 4 of 16 bytes, followed by next command):**
   - Observed behavior: `[TBD]`

---

## Task 15 — Ultrasonic Bench Checks (`ECHO` Disconnect & Open Space)

- [ ] **Check 1 (loose `ECHO` wire):** Unplugged `ECHO` with motors OFF → observed `status`: `[TBD]` (must be `TIMEOUT`, never `OK`)
- [ ] **Check 1 (loose `ECHO` wire, motors running):** Observed `status`: `[TBD]` (must be `TIMEOUT`, never `OK`)
- [ ] **Check 2 (open space / ceiling):** Observed `status`: `[TBD]` (`TIMEOUT` vs `FAULT`; note any sensor clone hold-high timing)

---

## Task 16 — Final Bench Verification (Definition of Done)

- [ ] Master discovers node and every v1 sensor appears in fixed order
- [ ] Ultrasonic tracks hand (`20–4000 mm`) and updates within `<= 120 ms`
- [ ] Bumpers report pressed (`1`) / released (`0`) with zero flicker
- [ ] Unplugging `ECHO` gives `TIMEOUT` (never `OK`), even with motors running
- [ ] 10-minute continuous polling: 100% command echo & CRC valid, no mixed-up values
- [ ] Motors at 25%, 50%, 100%: `< 1%` CRC error rate (`[TBD]%`), `age_ms` max `[TBD] ms`
- [ ] Master I2C scan leaves `proto_err == 0`
- [ ] `pio test -e native_test` passes and `pio run -e esp32dev` builds with zero warnings
