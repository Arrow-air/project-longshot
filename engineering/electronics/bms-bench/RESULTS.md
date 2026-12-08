# Bench results

## Run 1 — 2026-12-03

**Setup:** ESP32-S3-DevKitC-1 N16R8 → DC2792B → DC2350B (unmodified), wired as in [README.md](README.md). Firmware: VESC Express `c085911` + `longshot-bms.patch`, flashed with the esptool-js browser flasher. Lisp script `longshot_bms.lisp`, uploaded from VESC Tool over native USB. Cells: the real 14S BAK 65E pack. CAN was not connected.

| Check | Result | Status |
|---|---|---|
| Flash (browser flasher, all four images) | Written, hashes verified | Pass |
| VESC Tool over native USB | Connects, script uploads and runs at boot | Pass |
| Bluetooth (VESC Tool mobile app) | Connects | Pass |
| isoSPI link, `(bms-ltc-stats)` | `(11042 0 0)`: 11042 measurement cycles, 0 PEC errors, 0 error streak | Pass |
| Cell voltages, `(bms-get-vcells)` | 3.9905–4.0182 V, spread 28 mV | Pass; per-channel meter comparison not recorded yet |
| Sum of cells, `(bms-get-vsum)` | 56.133 V, consistent with the 14 cell readings | Pass |
| Self test, `(bms-self-test)` | `t` | Pass |
| Die temperature, `(bms-get-temp-ic)` | 24.39 °C | Pass |
| NTC fault, NTCs not fitted | Fault raised, forced balancing blocked, balance LEDs stay dark | Pass (behaves as designed) |
| Forced balancing with all four NTCs fitted | Channels switch, green balance LEDs light on the pack | Pass |
| Restart after unplugging and replugging USB, NTCs fitted | `LTC6813 not responding, retrying` | Fail → firmware fixed the same day, see below |

**Not run or not recorded yet** (procedures in README steps 5–7):

- Per-channel cell voltage error against a meter
- NTC readings against a reference thermometer
- Balancing watchdog (check 9), open sense wire (check 10), lost link (check 11)
- CAN to a VESC motor controller (step 6)
- Harness drop per cell, and temperatures with five channels on for 30 minutes
- Confirmation of the start-up fix on the bench: power-cycle with the NTCs fitted

## Firmware fix: LTC6813 start-up with NTCs fitted

**Symptom.** With NTCs on GPIO1/GPIO2, the BMS reported `LTC6813 not responding, retrying` after a power cycle and never recovered. Without NTCs it started normally. On the first start the NTCs were not fitted yet, so the problem only showed up later.

**Cause.** At start-up the driver writes configuration register group A and reads it back to check the chip is there. In CFGA byte 0, bits 7..3 do not read back the written GPIO pull-down setting. They read the logic level on the GPIO1..5 pins. An NTC to ground pulls GPIO1/2 low, the readback no longer matched what was written, and the driver treated the chip as absent.

**Fix** (in `firmware/source/ltc6813.c`, part of `longshot-bms.patch` and both prebuilt images since 2026-12-03). The readback check only compares register-backed bits: REFON as written and the under/overvoltage thresholds (bytes 1..3) as zero. Together with the PEC this still proves the write reached the chip.

```c
if (ok && ((buf[0] & LTC_REFON) == 0 || buf[1] != 0 || buf[2] != 0 || buf[3] != 0)) {
    ok = false;
}
```

The LTC6813 emulator in `firmware/source/test/test_ltc.c` now returns GPIO pin levels in CFGA/CFGB like the real chip. New regression tests start the chip with the GPIOs high, low (NTCs fitted) and mixed; all tests pass.

**Workaround on an older image:** remove the GPIO1/2 NTCs while the board starts, then refit them. Better: update by writing only `vesc_express.bin` at 0x20000 (see [`firmware/prebuilt/FLASH.txt`](firmware/prebuilt/FLASH.txt)). This keeps the Lisp script and settings.

## Template for the next run

| Check | Result | Status |
|---|---|---|
| Date, setup (ladder or pack), firmware image | | |
| `(bms-ltc-stats)` before / after 10 min | | |
| Cell error vs meter, worst channel | | |
| NTCs vs reference, worst sensor | | |
| Watchdog / open wire / lost link | | |
| CAN to VESC (baud, IDs, BMS visible) | | |
| Harness drop per cell at ~127 mA | | |
| Temperature, five channels on, 30 min | | |
