# Longshot 14S9P BMS · Rev49

> **Status:** not tested on hardware yet. In the battery prototype this board replaces [SL_PCB](../SL_PCB/README.md), which stays in the repo.


**Bench prototype · 29 December 2026 · board Rev49, firmware Rev46**  
Rev49, Rev48 and Rev47 clean up the copper of the board, the circuit and the parts stay the same. Rev46 changed firmware and notes only: P08 connects only while the main switch really conducts, and key OFF always blocks the automatic start until the charger was unplugged. Rev45 brought a warning for a main switch that does not conduct, and a generator keeps the avionics supplied after an overcurrent trip in flight. Rev44 keeps an aircraft on the dock off after a controller restart and switches off a pack forgotten on the ground. Rev43 changed the order at P08: on a dock the aircraft switches on first and P08 closes after it, because P08 must not close onto an empty output. Rev42 replaces the divider resistor R208 at P08 by a 200 V type, keeps sources below the pack voltage off that port and corrects the temperature estimate for it. The copper of the board did not change. Rev41 gives the charge switch on P08 135 V MOSFETs, ends precharge into a shorted output after 20 ms and corrects errors in the notes and checks. Rev40 refuses key OFF under load, keeps a generator on the auxiliary port connected in flight, restarts itself after a stalled task and measures the current against its own reference. On the board, the two solder bridges at the ends of the cell stack became fused resistors. Rev39 cleared the copper in front of the main MOSFETs on both sides and gave the precharge path one track width. Rev38 replaced the two large precharge resistors by small SMD parts, moved to parts that JLCPCB has in stock and lets the firmware switch the main MOSFETs on while the auxiliary input charges. Rev37 brought the start with running avionics (15 W), surge protection at the charge input and the first firmware for the whole board. The front panel FP154-D4 is unchanged.

**[What changed in Rev49, the current board](docs/LBMS_Rev49_Changes.md)** · [Changes in Rev48](docs/LBMS_Rev48_Changes.md) · [Changes in Rev47](docs/LBMS_Rev47_Changes.md) · **[Changes in Rev46, checks for the first board](docs/LBMS_Rev46_Changes.md)** · [Design decisions](docs/Design_Decisions.md) · [Changes in Rev45](docs/LBMS_Rev45_Changes.md) · [Changes in Rev44](docs/LBMS_Rev44_Changes.md) · [Changes in Rev43](docs/LBMS_Rev43_Changes.md) · [Changes in Rev42](docs/LBMS_Rev42_Changes.md) · [Changes in Rev41](docs/LBMS_Rev41_Changes.md) · [Changes in Rev40](docs/LBMS_Rev40_Changes.md) · [Changes in Rev39](docs/LBMS_Rev39_Changes.md) · [Changes in Rev38](docs/LBMS_Rev38_Changes.md) · [Changes in Rev37](docs/LBMS_Rev37_Changes.md) · [Firmware and flash image](firmware/README.md) · [Parts stock and cost](manufacturing/Parts_availability_2026-12-22.csv)

The documents in docs now describe the Rev49 board and the Rev46 firmware. The change notes keep the history of each step.

FP154-D4 integrates the bare 1.54-inch V2 panel, SW701 and four yellow-green LEDs. D4 replaces the flex socket with a Hirose FH12A-24S-0.5SH(55) and adds an ESP-IDF component for the peripheral power sequence. The cover uses the four display mounts. The archive includes the KiCad projects, CAD, wiring, manufacturing files and host tests.

![LBMS_PCB Rev49, whole main board, component side](docs/figures/LBMS_PCB_Rev49_bottom.png)

![LBMS_PCB Rev49, whole main board, pack side with J35 and the busbar pads](docs/figures/LBMS_PCB_Rev49_top.png)

Whole-board renders of the Rev49 main PCB from KiCad 10 (`kicad-cli pcb render`).

## Prototype files

| Task | Main PCB | Integrated front panel |
| --- | --- | --- |
| Edit in KiCad 10 | [LBMS_PCB](kicad/LBMS_PCB.kicad_pro) | [LBMS_FP](kicad_front_panel/LBMS_FP.kicad_pro) |
| Fabricate separately | [Rev 49 Gerbers](manufacturing/LBMS_Rev49_Gerber.zip) | [FP154-D4 Gerbers](front_panel/Manufacturing/FP154_D4_Gerbers.zip) |
| Assemble | [Main board notes](manufacturing/README_assembly.md) | [Panel ordering and J703](front_panel/Manufacturing/README.md) |
| Review | [Rev 36 analysis, still valid](analysis/README.md) | [Annotated routing review](front_panel/Documentation/FP154_D4_Routing_Review.pdf) |

[Complete battery STEP](front_panel/CAD/FP154_D4_Pack.step.gz) · [Cover and control assembly](front_panel/CAD/FP154_D4_Front.step.gz) · [Fit guide](front_panel/Documentation/Longshot_FP154_D4_Fit.pdf) · [Panel index](front_panel/README.md)

![Front panel and main board](front_panel/Views/wired.png)

**Front panel order** · Both BOM/CPL pairs include all 31 placements. J703 is C506794. D705–D708 are C2986030. Confirm the rear connector orientation in the assembler preview. Measure the flex before bonding. The [fit guide](front_panel/Documentation/Longshot_FP154_D4_Fit.pdf) compares the panel and connector tolerances on page 4.

**First power-up** · Flash the monitor image first, it keeps every power output low and shows MONITOR BUILD on the display ([firmware](firmware/README.md#flash)). Use the [D4 bench checklist](front_panel/Checks/First_article.csv) and [panel power API](firmware/Panel_power.md). The application is host-tested, linked for the target and run in an emulator. Hardware tests, display waveform measurements and first-article fit remain bench tasks.

The complete battery STEP is approximately 175 MB, over GitHub's 100 MB file limit. In this repo the three largest STEPs (Pack, Front and Display_Board) are stored gzipped as `.step.gz`. Run `gunzip -k front_panel/CAD/*.step.gz` before opening them. SHA256SUMS lists the files as they are stored. After unpacking, check the three STEPs with `cd front_panel/CAD && sha256sum -c STEP_unpacked.sha256`.

![RT101 and RT102 on the top copper](docs/figures/Sensor_locations.png)

## Tap and hold for ON or OFF

Tap for **50–500 ms**, release, then begin a **2 s hold within 2 s**. A single tap posts a software status event. In deep sleep the first press only wakes the board, release the key and then start the gesture. ON runs the precharge sequencer. OFF resets the main latch locally, even without CAN or an aircraft-state indication. From 5 A pack current on OFF is refused. Below that it still cuts the output, so an aircraft that glides with stopped motors is not protected. It does not isolate the positive terminal or turn off the separate charge driver.

## Charging interfaces

The **Tattu charger** uses the main J35 terminals, P09–P12 (BATT+_S) and P01–P05 (BATT−). The 60–80 A target requires fully enhanced main MOSFETs and charger-side termination. The existing shunts and U201 cover the range. TP201 reads 1.500 V at −60 A and 1.450 V at −80 A nominally. Verify the cell profile, contact temperatures and fault response on the assembled pack. The P08 switch and F201 sit outside this path.

The **auxiliary input** uses P08 (CHG_IN) and P05 (common BATT−). GPIO46 controls Q201/Q202 through U202, allowing independent cutoff while the main output stays enabled. The 30 A target and 40 A fuse F201 apply to this branch. The source must limit its own current and should block reverse current. Run it at 20 A until Q201, Q202 and F201 were measured, see [Rev 42](docs/LBMS_Rev42_Changes.md#p08-current-and-heat). A source more than 3 V below the pack voltage stays off. Candidate applications include the Project Quiver dock and a regulated generator supply for Project Spearhead.

CHG_DET_ESP senses P08 only. The shunts measure net pack current on both paths. The firmware controls the P08 switch: it finds the charger and stops on cell voltage, temperature or missing data. The charge current returns through the main MOSFETs, so the firmware switches the main switch on for the charger, and it stays on after unplugging. That always happens before P08 closes, see [Rev 46](docs/LBMS_Rev46_Changes.md#one-rule-for-p08). The propulsion is live on the dock from the moment the charger is plugged in, keep the motors disarmed there. Key OFF also stops auxiliary charging until the charger was unplugged for 0.3 s, also across a [restart of the controller](docs/LBMS_Rev44_Changes.md#restart-of-the-controller). A generator on P08 stays connected in flight while the pack delivers current, see [Rev 40](docs/LBMS_Rev40_Changes.md#generator-on-p08). See [auxiliary charging](docs/LBMS_Rev38_Changes.md#auxiliary-charging). See [Operating behavior, page 10](docs/LBMS_Rev49_Operating_Behavior.pdf#page=10).

## Battery drain

[Open the offline drain calculator](docs/LBMS_Rev49_Drain_Calculator.html) in a browser to compare states, change capacity or enter bench readings. See [Operating behavior, page 13](docs/LBMS_Rev49_Operating_Behavior.pdf#page=13) and the [engineering basis, pages 17–18](docs/LBMS_Rev49_Control_Reference.pdf#page=17).

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.523 mA | 12.6 mAh | 377 mAh | 0.64% |
| Light sleep | 0.552 mA | 13.3 mAh | 398 mAh | 0.68% |
| IDLE · MCU awake | 3.87 mA | 92.9 mAh | 2.79 Ah | 4.76% |
| Monitoring + CAN | 8.00 mA | 192 mAh | 5.76 Ah | 9.85% |
| RUN · no external load | 20.6 mA | 494 mAh | 14.82 Ah | 25.33% |

The table models the electronics at 50.4 V. It excludes cell self-discharge and balancing. STORAGE depends on unmeasured leakage. The extra 50 µA is an example. The firmware enters deep sleep with the main switch off and wakes on the key, a charger and every 60 s to listen on CAN. That adds an estimated 0.4 mA to the deep sleep value.

An aircraft left switched on is switched off 30 minutes after its lowest cell went below 3.10 V, if the pack carries less than 2 A ([forgotten pack](docs/LBMS_Rev44_Changes.md#forgotten-pack)). Avionics with 0.3 A empty a full pack in about eight days.

## Start here

| Document | Git view | PDF |
|---|---|---|
| Operating behavior · power states, precharge, latch and diagnostics | [Read](docs/LBMS_Rev49_Operating_Behavior.md) | [14 pages](docs/LBMS_Rev49_Operating_Behavior.pdf) |
| Control and circuit reference · timing, signals and measurement points | [Read](docs/LBMS_Rev49_Control_Reference.md) | [19 pages](docs/LBMS_Rev49_Control_Reference.pdf) |
| Specification · targets, timing and connector tables | [Read](docs/LBMS_Rev49_Spec_Sheet.md) | [4 pages](docs/LBMS_Rev49_Spec_Sheet.pdf) |
| Final engineering report · project goals, design evolution, studies and prototype validation | [Read](docs/LBMS_Rev49_Final_Report.md) | [19 pages](docs/LBMS_Rev49_Final_Report.pdf) |
| Temperature channel checks | [C implementation](firmware/mosfet_ntc.h) | [Local board rise](analysis/rev36/RT101_site.csv) |
| Front panel · PCB views, harness, display and pin assignments | [Read](docs/LBMS_Rev49_Front_Panel.md) | [3 pages](docs/LBMS_Rev49_Front_Panel.pdf) |
| Schematic exports | [Pin map](docs/pin_map.csv) and [test points](docs/Test_points.csv) | [Main board](docs/LBMS_PCB_Rev49.pdf) and [front panel](docs/LBMS_FP_Schematic.pdf) |

## Front-panel interface

![Main board to lid and display connections](docs/figures/Panel_link.png)

J704 on the main board connects one-to-one to J801 on the lid through a 10-position JST GH harness. J703 accepts the 24-contact display flex. FP154-D4 accepts the bare monochrome V2 panel directly. Harness A is the only board-to-board cable. See the [front-panel guide](docs/LBMS_Rev49_Front_Panel.pdf) for KiCad views and pin assignments.

## Added in Rev36

- RT101 monitors the main bank on U101 GPIO4, pin 42. RT102 monitors the auxiliary charge pair on GPIO5, pin 43. GPIO9 measures the zero point of the current amplifier since Rev 40. Each input has a 33 kΩ pull-up to VREF2 and a 100 nF filter. No temperature limit commands OFF.
- The [button service](firmware/longshot_button) owns GPIO5 on the ESP32 and calls the precharge core. Its status and temperature events are available to the target application. See [integration notes](firmware/README.md).
- All six added parts are on the top side. U101 and other existing placements are preserved. [Rev. 34 documentation](docs/history/Rev34) is historical.
- See the [assembly notes](manufacturing/README_assembly.md) before sourcing. The full ZIP is for the project archive. Only [the Gerber archive](manufacturing/LBMS_Rev49_Gerber.zip) goes to the main PCB fabrication uploader. The BOM and CPL in that folder apply to the main board. Use front_panel/Manufacturing for FP154-D4.

## Repository map

- [Main project](kicad/LBMS_PCB.kicad_pro) and [panel project](kicad_front_panel/LBMS_FP.kicad_pro) use KiCad 10. Keep each project's local libraries and tables with it. Local KiCad session preferences are omitted.
- [Firmware](firmware/README.md) contains the application, host tests, the complete patch for vedderb/vesc_express c085911, the BMS script and a flash image.
- [Mechanical files](mechanical/README.md) point to the revised cover, complete battery, harness, fit gauges and original plunger.
- [DC and thermal analysis](analysis/README.md) describes the Rev. 36 matrices, results and local P08 charge study. [Reset and gate data](analysis/reset_gate) includes the static truth table, pin coordinates, divider estimates and [blank measurement form](analysis/reset_gate/Bench_log.csv). Linear estimates omit clipping, ADC errors, ground shift and transients.
- [Supply and precharge replay](simulation/supply/README.md) uses the unchanged converter study with the packaged control core. The original layout review describes what was run when Rev. 36 was created. The English release adds a separate model replay and a reproducible [start trace](simulation/supply/example.csv).
- [History](docs/history) retains English versions of earlier reports and comparison tables. [Historical switching study](simulation/switching/README.md) uses older matrices and excludes the feedback branch. [Rev. 23 estimates](simulation/reference23/README.md) are withdrawn.

## Operating limits

SW701 is a logic input. The ESP32 service recognizes the gesture on the active-low input. The core blocks a new SET at 380 ms and ends precharge commands at the first tick at or beyond 420 ms from RAMP entry. The firmware switches the 12 V driver rail on 160 ms before the resistors. Verify startup, charge interruption, switching transients, contact heating and restart behavior on instrumented prototypes.

The latch is intended to hold across an MCU reset when its supplies stay valid. GPIO45, the comparator or a low 3V3_SAFE can reset it. Restoration of gate power with Q high may reconnect a load without precharge. Monitoring G501 alone cannot establish continuity. There is no independent main fuse or timed 150 A limit. A2, A6, J35 and the gate resistors retain the earlier design decisions. Confirm clearance at R555/R556.

## Reproduce the checks

Use a fresh extraction. The manifest covers every tracked file except itself. The Git attributes preserve file bytes across platforms. The archive has no embedded repository history. Run from the project root on Linux with KiCad CLI 10.0.8, Python 3 and a C11 compiler.

```sh
sha256sum -c SHA256SUMS
python3 verify.py
python3 front_panel/verify_panel.py
sh firmware/check.sh
```

The [release logs](docs/release_checks) record both projects under their active checks. Inspect the ignored rules in the reports and the D522 exception in [the main design rules](kicad/LBMS_PCB.kicad_dru). After edits, rerun the design checks. The verifier compares saved reports and the Rev. 49 board fingerprint. DRC reports nothing on either board.

```sh
for project in kicad/LBMS_PCB kicad_front_panel/LBMS_FP
do
  name=$(basename "$project")
  kicad-cli sch erc --severity-all --exit-code-violations -o "/tmp/$name-erc.rpt" "$project.kicad_sch"
  kicad-cli pcb drc --refill-zones --all-track-errors --schematic-parity --severity-all --exit-code-violations -o "/tmp/$name-drc.rpt" "$project.kicad_pcb"
done
```

Run `sh simulation/supply/replay.sh` in a working copy with GCC and Python 3. It replaces its CSV files. See the analysis notes for the more demanding mesh workflow. Regenerate checksums when issuing a new revision.
