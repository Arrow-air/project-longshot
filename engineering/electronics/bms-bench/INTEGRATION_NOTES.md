# Notes for adding this to project-longshot

This file is for whoever moves the package into [Arrow-air/project-longshot](https://github.com/Arrow-air/project-longshot). It doesn't need to go into the repo itself.

## What this package is

The documentation and files for the BMS bench test: the Longshot BMS firmware (VESC Express on an ESP32-S3) driving an LTC6813 on ADI demo boards, before the BMS is integrated into SL_PCB. The next step is SL_PCB with the BMS on board, so this belongs under SL_PCB.

## Suggested placement

Checked against the repo layout at commit `94cdc53` (2 Dec 2026). `engineering/electronics/pcbs/README.md` defines the per-board folders `docs/`, `firmware/`, `images/`, `kicad/`, `manufacturing/`.

| From this package | To | Notes |
|---|---|---|
| `README.md` | `engineering/electronics/pcbs/SL_PCB/docs/bms-bench-test/README.md` | The bench guide |
| `RESULTS.md` | `engineering/electronics/pcbs/SL_PCB/docs/bms-bench-test/RESULTS.md` | Bench log, gets extended on each run |
| `bom/bench-bom.csv` | `engineering/electronics/pcbs/SL_PCB/docs/bms-bench-test/bench-bom.csv` | Bench parts only, not the SL_PCB BOM |
| `wiring/*.png` | `engineering/electronics/pcbs/SL_PCB/images/bms-bench/` | Three drawings |
| `firmware/` | `engineering/electronics/pcbs/SL_PCB/firmware/vesc_express/` | Patch, source, prebuilt images, firmware README |

Moving things changes the relative links. In `README.md` and `RESULTS.md` these need updating:

- `wiring/…png` → `../../images/bms-bench/…png`
- `bom/bench-bom.csv` → `bench-bom.csv`
- `firmware/…` → `../../firmware/vesc_express/…` (text paths like `firmware/prebuilt/n16r8/` in the steps too)
- `firmware/README.md` links back to `../RESULTS.md` → `../../docs/bms-bench-test/RESULTS.md`

Keeping the package as one folder under `SL_PCB/docs/bms-bench-test/` also works and needs no link changes; it only puts firmware binaries under `docs/`.

## Things to know

- `SL_PCB/firmware/vesc_bms_hw/hw_sl_pcb.*` already exists. It came with the Vector-BMS import (STM32 VESC BMS firmware, 2 × LTC6811, INA226) and is not used by this setup. Keep the two separate; whether to remove the old one is a separate decision.
- `SL_PCB/README.md` still describes SL_PCB as a board without BMS functionality. That changes with the BMS integration, which is the next piece of work. For now a short "BMS bench test" section linking to `docs/bms-bench-test/` is enough.
- `firmware/longshot-bms.patch` is the canonical firmware; `firmware/source/` is the same content unpacked so it can be read on GitHub. If one changes, regenerate the other.
- The prebuilt images are about 1.4 MB each (`vesc_express.bin`), plus small bootloader and partition files. Committing them is fine, or attach them to a GitHub release and link it. Mark `*.bin` as binary in `.gitattributes` if the repo doesn't already.
- Don't commit ADI PDFs; the README links the ADI pages and the DC2792B schematic.
- The drawings are PNG exports. They show connector names and pin numbers exactly as the guide uses them; if a pin changes, the drawing has to change too.
- Firmware license: GPL-3.0 (VESC Express derivative), see `firmware/README.md`. The repo's own license is still TBD.
- The fix described in `RESULTS.md` (LTC6813 start-up with NTCs fitted) has passed the host tests but has not been confirmed on the bench yet. Leave that as open until it is.
