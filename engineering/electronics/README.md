# Electronics

Longshot electronics design files live here.

## PCB projects

Each PCB should have its own self-contained folder under `pcbs/`. KiCad projects should keep project files under `kicad/` and local libraries under `kicad/libs/` so a contributor can clone/download the PCB folder and open it without missing project-specific components.

Current PCB folders:

- `pcbs/LBMS_PCB/` — Longshot 14S9P BMS main board and FP154-D4 front panel (Rev36). It replaces SL_PCB in the battery prototype. **Not tested on hardware yet.** See [the LBMS README](pcbs/LBMS_PCB/README.md).
- `pcbs/SL_PCB/` — simple-layout battery connector PCB used on PT1. It has no BMS functions. Kept in the repo for reference.

## Bench setups

- `bms-bench/` — Longshot BMS bench: VESC Express firmware on an ESP32-S3 driving an LTC6813 (DC2350B) over isoSPI (DC2792B), before SL_PCB has its own BMS circuit. Wiring, BOM, firmware patch + prebuilt images, and [bench results](bms-bench/RESULTS.md).
