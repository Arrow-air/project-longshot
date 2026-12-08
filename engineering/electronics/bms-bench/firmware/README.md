# Longshot BMS firmware (VESC Express target)

The Longshot BMS runs [VESC Express](https://github.com/vedderb/vesc_express) on an ESP32-S3 with our own hardware target, `Longshot BMS`. VESC Tool sees it as a normal VESC BMS. The C part is the LTC6813 driver and `bms-*` LispBM extensions; the BMS logic itself is a LispBM script uploaded from VESC Tool. The design follows Benjamin Vedder's ESP32 BMS targets (VBMS32, BMS RB).

| Path | Contents |
|---|---|
| `longshot-bms.patch` | The target as one patch against VESC Express `c085911`. This is the canonical form |
| `source/` | The same files unpacked for reading: `main/hwconf/longshot/` plus `sdkconfig.defaults.esp32s3_n8r8` (repo root in VESC Express) |
| `source/README.md` | Full firmware documentation: files, LispBM extensions, safety layers, sleep, tests, hardware status |
| `source/longshot_bms.lisp` | BMS logic script, uploaded from VESC Tool |
| `prebuilt/n16r8/` | Image for ESP32-S3-WROOM-1-N16R8 (16 MB flash), `HW_NAME "Longshot BMS"` |
| `prebuilt/n8r8/` | Image for ESP32-S3-WROOM-1-N8R8 (8 MB flash), `HW_NAME "Longshot BMS N8R8"` |
| `prebuilt/FLASH.txt` | Addresses for first flash and update |

The prebuilt images contain the 2026-12-03 start-up fix (see [../RESULTS.md](../RESULTS.md)).

## Build from source

VESC Express `c085911` (17 Sep 2026) with ESP-IDF v5.5.4:

```bash
git clone https://github.com/vedderb/vesc_express.git
cd vesc_express
git checkout c085911
git apply /path/to/longshot-bms.patch

# 16 MB module (N16R8)
idf.py -B build_ls -DSDKCONFIG=build_ls/sdkconfig -DHW_NAME="Longshot BMS" build
# 8 MB module (N8R8)
idf.py -B build_n8 -DSDKCONFIG=build_n8/sdkconfig -DHW_NAME="Longshot BMS N8R8" build
```

Always pass `-DSDKCONFIG=<build dir>/sdkconfig`. Without it ESP-IDF reuses the `sdkconfig` in the repo root, and the flash size of the previous target carries over silently. A 16 MB image does not boot on an 8 MB board.

The patch adds `main/hwconf/longshot/`, one include path in `main/CMakeLists.txt` and `sdkconfig.defaults.esp32s3_n8r8`. Upstream VESC Express has moved to ESP-IDF 6.1.1 since `c085911`, and the patch conflicts with its current `main/CMakeLists.txt`. Porting to the current upstream is still open.

Host tests for the driver (LTC6813 emulator) and the Lisp script (simulated pack):

```bash
cd main/lispBM/repl && make FEATURES=64     # once; needs libreadline-dev, libpng-dev
sh main/hwconf/longshot/test/run_tests.sh
```

## Defaults and the SL_PCB target

The defaults match the DC2350B bench. Still open for the SL_PCB target:

- CAN at 1 Mbit/s by default (ships at 500 kbit/s; changeable in VESC Tool either way)
- `batt-ah` 58.5 and `v-empty` 2.8 in the script (BAK 65E, 14S9P)
- Charge switch pin, charge-port divider and current amplifier in `hw_longshot_bms.h`
- `HW_NTC_R25` / `HW_NTC_BETA` for the NTCs on the VS_PCBs
- Direct SPI to the LTC6813 instead of isoSPI through an LTC6820

## License

VESC Express is GPL-3.0 and this target builds on it, so the patch and the prebuilt images are distributed under GPL-3.0. The driver and hardware files (`ltc6813.*`, `hw_longshot_bms.*`) carry GPL headers; the other files don't have headers yet.
