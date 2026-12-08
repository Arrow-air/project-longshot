# Longshot BMS — VESC Express target (ESP32-S3 + LTC6813)

A VESC-compatible BMS for Project Longshot: an ESP32-S3-WROOM-1-N16R8 running
VESC Express, reading an LTC6813-1. It appears in VESC Tool as a normal VESC BMS
(cell voltages, balancing, temperatures, SoC, counters, BMS settings page), sends
the standard `CAN_PACKET_BMS_*` frames to the motor controllers, and can be
reached over USB, Bluetooth or WiFi.

It follows the pattern Benjamin Vedder uses for the ESP32 BMS targets in VESC
Express (VBMS32, BMS RB):

- **C (this folder)**: LTC6813 driver and low-level LispBM extensions (`bms-*`).
- **LispBM (`longshot_bms.lisp`)**: all BMS logic. It is uploaded from VESC Tool and
  can be changed without reflashing, which is also where drone-specific logic goes.

It measures the cells, balances them, switches the charge path when a charge
switch is fitted, and talks to the other devices over CAN.

## Files

| File | Purpose |
|---|---|
| `hw_longshot_bms.h` | Pins and board options. Defaults are the DC2350B bench setup. |
| `hw_longshot_bms.c` | LispBM extensions, NTC conversion, current and charge-port measurement |
| `ltc6813.c/.h` | LTC6813 driver (ESP-IDF, hardware SPI), ported from `vesc_bms_fw` |
| `longshot_bms.lisp` | BMS logic script (upload from VESC Tool) |
| `ls_settings.xml`, `ls_conf*.{c,h}` | BMS settings page; a copy of the BMS RB schema |
| `tools/gen_confxml.py` | Regenerates `ls_confxml.c/.h` from `ls_settings.xml` |
| `test/` | Host tests for the driver and the Lisp script |

## Build and flash

Tested against VESC Express `c085911` (17 Sep 2026) with ESP-IDF v5.5.4.

```bash
git apply longshot-bms.patch        # from the VESC Express repo root
idf.py -B build_ls -DSDKCONFIG=build_ls/sdkconfig -DHW_NAME="Longshot BMS" build
idf.py -B build_ls -DSDKCONFIG=build_ls/sdkconfig -p /dev/ttyACM0 flash
```

Two targets exist:

| HW_NAME | Module | Flash |
|---|---|---|
| `Longshot BMS` | ESP32-S3-WROOM-1-N16R8 | 16 MB |
| `Longshot BMS N8R8` | ESP32-S3-WROOM-1-N8R8, e.g. the ESP32-S3-DevKitC-1-N8R8 DigiKey stocks | 8 MB |

Always pass `-DSDKCONFIG=<build dir>/sdkconfig`. Without it ESP-IDF reuses the
`sdkconfig` in the repo root from the previous build, and the flash size of the
last target silently carries over. An image built for 16 MB does not boot on an
8 MB board.

After the first flash, update by writing only `vesc_express.bin` at 0x20000
without erasing, or through the custom-file upload on VESC Tool's firmware page.
Both keep the Lisp script and the settings. VESC Tool's own firmware list has no
Longshot target. To install the BMS logic, open VESC Tool → VESC Dev Tools → Lisp,
load `longshot_bms.lisp` and press Upload.

The patch only adds this folder and one include path in `main/CMakeLists.txt`.

## Bench setup: DC2350B via DC2792B

```
ESP32-S3 dev board ── SPI ── DC2792B (LTC6820) ══ isoSPI ══ DC2350B (LTC6813) ── SL_PCB balance connector
      │
      └── CAN transceiver (GPIO16 TX, GPIO17 RX) ── VESC motor controller
```

| Signal | ESP32-S3 GPIO |
|---|---|
| LTC CS | 10 |
| LTC MOSI (SDI) | 11 |
| LTC SCK | 12 |
| LTC MISO (SDO) | 13 (the DC2792B has a 2 k pull-up, R3) |
| CAN TX / RX | 16 / 17 |
| USB (VESC Tool) | 19 / 20 (native USB) |

- DC2350B J1: cells on C0..C14 (pin 1 = C0, pin 15 = C14). For 14S, bridge pins
  16–19 (C15..C18) to pin 15. The LTC6813 is supplied from pin 19, so without the
  bridge it stays off.
- First power-up with a 14 × 100 Ω resistor ladder from a current-limited supply,
  not the pack.
- Thermistors: DC2350B J3 pins 20, 19, 15, 14 = LTC GPIO1, 2, 6, 7 (49.9 k pull-ups
  to VREF2), each NTC from the pin to GND (J3 pins 1–10). The header defaults match the
  bench NTC Vishay NTCLE100E3103JB0 (10 k, B 3977). **Change `HW_NTC_R25` and
  `HW_NTC_BETA` for the NTCs on the VS_PCBs.** Leaving the inputs open reads −50 °C,
  which the script treats as a sensor fault and blocks charging and balancing.
- DC2792B: its LTC6820s run from 2.7 to 5.5 V and their I/O supply follows. Feeding
  the board's 5V pin (J6 pin 5) from the ESP32's **3.3 V** keeps all SPI signals at
  3.3 V, so no level shifter is needed. Use the MAIN chip select (J4 pin 3, D10) and
  tie the AUX chip select (J4 pin 2, D9) to 3.3 V. isoSPI goes from J2 (MAIN) to the
  DC2350B's J4.
- No current sensor, charge-port sense or charge switch on the bench by default.
  Balance modes 1 and 2 need one of the first two to detect charging, so use mode 3
  ("always") or "force balance" in VESC Tool on the bench.

## Settings

- **VESC Tool BMS page**: balance mode, max channels, start/end thresholds, charge
  start/end/min voltages, temperature limits, current measurement (BMS or VESC),
  sleep timeout, SoC filter. `dist_bal`, `max_charge_current` and `v_charge_detect`
  exist in the schema but are not used.
- **Top of `longshot_bms.lisp`**: cell count, capacity (Ah), motor controller CAN IDs
  (`vesc-ids`), charger-detect voltage, SoC voltage range, sleep interval, CAN wake
  pin, open-wire check interval.
- **`hw_longshot_bms.h`**: pins, NTC parameters, current amplifier (LTC GPIO, zero
  voltage, V/A), charge-port divider, charge switch and LED pins.

For current from the motor controllers (`i_measure_mode` = VESC), enable CAN
status message 4 on the VESCs and list their IDs in `vesc-ids`.

## Safety layers

1. **Lisp script.** Any fault blocks charging and balancing, including forced-on
   overrides. Faults: lost LTC communication (~2 s), open sense wire (two
   consecutive detections), failed self test, NTC out of range (open reads −50 °C,
   short reads 150 °C).
2. **C driver.**
   - Balancing is released if the script stops calling `bms-get-vcells` for 3 s.
   - A cell below 3.0 V is never discharged.
   - Measurements are taken with balancing muted.
3. **LTC6813.** DCTO stays 0, so the chip's watchdog clears all discharge bits about
   2 s after the ESP32 stops talking to it (crash, reset or sleep).

The balance channel limit falls linearly from `max_bal_ch` at `t_bal_lim_start` to
zero at `t_bal_lim_end`. It uses the hotter of the cell NTCs and the LTC6813 die,
so a hot balancing board throttles itself.

## Sleep

When nothing is happening, the BMS saves its counters, releases everything and
deep-sleeps. "Nothing" means no current, no charger, not balancing, no USB, BLE or
WiFi connection, and no status frames from `vesc-ids`.

- It wakes every `sleep-interval` (60 s) to check, and immediately on any CAN
  traffic (ext0 wake on the CAN RX pin). The CAN transceiver must therefore stay
  powered in sleep.
- After a wake-up with no activity it sleeps again after 3 s. Once there has been
  activity, it waits `sleep_timeout_reset_ms` (240 s default).
- Set `sleep-enabled` to false in the script to disable sleep.

## LispBM extensions

| Function | Returns |
|---|---|
| `(bms-init)` / `(bms-sleep)` | t if the LTC6813 answered / release everything before sleep |
| `(bms-set-cells n)` / `(bms-get-cells)` | cell count, 2–18 |
| `(bms-get-vcells)` | cell voltages (balancing muted); nil if no fresh data. Feeds the balancing watchdog |
| `(bms-get-vcells-bal)` | cell voltages measured while balancing (sense-wire drop diagnostic) |
| `(bms-get-temps)` / `(bms-get-temp-ic)` | NTC temperatures / LTC6813 die temperature |
| `(bms-get-vgpio)` / `(bms-get-vsum)` | raw GPIO1–9 + REF2 / LTC6813 sum-of-cells |
| `(bms-get-current)` / `(bms-get-current-raw)` | pack current (positive = discharge) / amplifier voltage for zeroing |
| `(bms-set-current-offset v)` / `(bms-get-current-offset)` | current zero offset [V] |
| `(bms-has-current-sensor)` / `(bms-has-vchg)` | board capability flags |
| `(bms-get-vchg)` | charge-port voltage (0 if not fitted) |
| `(bms-set-chg 0/1)` / `(bms-set-led 0/1)` | charge switch / status LED |
| `(bms-set-bal cell 0/1)` / `(bms-get-bal cell)` | request balancing / state actually applied |
| `(bms-self-test)` | LTC6813 cell-ADC self test |
| `(bms-open-wire)` | list of open sense wires as C-numbers, -1 on comm error |
| `(bms-ltc-stats)` | (cycles pec-errors error-streak) |
| `(bms-get-param 'name)` / `(bms-set-param 'name v)` / `(bms-store-cfg)` | BMS settings |

## Tests

```bash
cd main/lispBM/repl && make FEATURES=64     # once; needs libreadline-dev, libpng-dev
sh main/hwconf/longshot/test/run_tests.sh
```

- **`test_ltc.c`** runs the driver against a register-level LTC6813 emulator that
  checks every frame's PEC. It covers:
  - PEC against the datasheet vectors, config bit packing (including DCC17/18);
  - GPIO pull-downs, the mute sequence, the minimum-voltage lock-out and the watchdog;
  - self test, open wire on C0/C1/C5/C13/C14, PEC-error rejection and a disconnected chip;
  - start-up with GPIO1–9 high, low (NTCs fitted) and mixed. The emulator returns the
    GPIO pin levels in CFGA/CFGB as the real chip does.
- **`sim_tests.lisp`** runs the unmodified script logic against a simulated pack (91
  checks). It covers:
  - convergence, the channel limit (highest cells first), temperature throttling and current hysteresis;
  - charge hysteresis and temperature limits, all balance modes including the post-charge window;
  - overrides, the fault paths, coulomb counting, VESC current and the sleep rules.

## Hardware status

Run on the DC2350B bench (ESP32-S3-DevKitC-1 N16R8, DC2792B, real 14S pack) on
2026-12-03:

- isoSPI through the LTC6820, wake-up and PLADC polling: 11042 cycles, 0 PEC errors.
- Cell voltages, sum of cells, self test, die temperature, NTC readings and the NTC
  fault, forced balancing on the pack. USB and Bluetooth connection to VESC Tool.
- Start-up failed after a power cycle once NTCs were fitted on GPIO1/2. Cause: CFGA
  byte 0 bits 7..3 read back the GPIO pin levels, not the written pull-down bits, and
  the init check compared them. Fixed in `ltc6813.c` the same day; confirm on the bench.

Not verified yet:

- CAN to a VESC motor controller, deep-sleep current and wake-on-CAN with the real
  transceiver.
- Balancing temperatures on the final board, current amplifier scaling, charge switch.
- Direct SPI to the LTC6813 without isoSPI (the SL_PCB layout).
- SoC is simple: linear in the lowest cell voltage at rest, coulomb counting under
  load. A proper OCV table for the cells would improve it.

## Changing the settings page

`ls_settings.xml` has the same schema as `rb_settings.xml`. Changing defaults or
descriptions only needs `tools/gen_confxml.py ls_settings.xml ls_confxml.c ls_confxml.h ls`.
Adding or removing parameters also needs `ls_confparser.c/.h` regenerated (VESC
Tool's config code generator) and `main_config_t` in `hw_longshot_bms.h` updated.
