# Longshot 14S9P BMS · Rev36

> **Status:** not tested on hardware yet. In the battery prototype this board replaces [SL_PCB](../SL_PCB/README.md), which stays in the repo.


**Bench prototype · 15 December 2026**  
The main PCB now has two local GND fill exclusions on F.Cu. They clear the gap below the four main drain pads and the narrow strip between the PACK− contact and Q506. Use the main-board Gerber ZIP in this package for this build. The main PCB and front panel carry the Rev36 marking. FP154-D4 identifies the integrated front-panel design. Wiring, firmware behavior and mechanical dimensions remain unchanged.

[Before and after, with removed copper highlighted](docs/Rev36_FCu_Review.pdf) · [Copper and release checks](docs/release_checks/FCu_review.txt)

FP154-D4 integrates the bare 1.54-inch V2 panel, SW701 and four yellow-green LEDs. D4 replaces the flex socket with a Hirose FH12A-24S-0.5SH(55) and adds an ESP-IDF component for the peripheral power sequence. The cover uses the four display mounts. The archive includes the KiCad projects, CAD, wiring, manufacturing files and host tests.

![LBMS_PCB Rev36, whole main board, component side](docs/figures/LBMS_PCB_Rev36_bottom.png)

![LBMS_PCB Rev36, whole main board, pack side with J35 and the busbar pads](docs/figures/LBMS_PCB_Rev36_top.png)

Whole-board renders of the Rev36 main PCB from KiCad 10 (`kicad-cli pcb render`).

## Prototype files

| Task | Main PCB | Integrated front panel |
| --- | --- | --- |
| Edit in KiCad 10 | [LBMS_PCB](kicad/LBMS_PCB.kicad_pro) | [LBMS_FP](kicad_front_panel/LBMS_FP.kicad_pro) |
| Fabricate separately | [Rev 36 Gerbers](manufacturing/LBMS_Rev36_Gerber.zip) | [FP154-D4 Gerbers](front_panel/Manufacturing/FP154_D4_Gerbers.zip) |
| Assemble | [Main board notes](manufacturing/README_assembly.md) | [Panel ordering and J703](front_panel/Manufacturing/README.md) |
| Review | [Rev 36 analysis](analysis/README.md) | [Annotated routing review](front_panel/Documentation/FP154_D4_Routing_Review.pdf) |

[Complete battery STEP](front_panel/CAD/FP154_D4_Pack.step.gz) · [Cover and control assembly](front_panel/CAD/FP154_D4_Front.step.gz) · [Fit guide](front_panel/Documentation/Longshot_FP154_D4_Fit.pdf) · [Panel index](front_panel/README.md)

![Front panel and main board](front_panel/Views/wired.png)

**Front panel order** · Both BOM/CPL pairs include all 31 placements. J703 is C506794. D705–D708 are C2986030. Confirm the rear connector orientation in the assembler preview. Measure the flex before bonding. The [fit guide](front_panel/Documentation/Longshot_FP154_D4_Fit.pdf) compares the panel and connector tolerances on page 4.

**First power-up** · Use the [D4 bench checklist](front_panel/Checks/First_article.csv) and [panel power API](firmware/Panel_power.md). The component is host-tested. Target integration, display waveform measurements and first-article fit remain bench tasks.

The complete battery STEP is approximately 175 MB, over GitHub's 100 MB file limit. In this repo the three largest STEPs (Pack, Front and Display_Board) are stored gzipped as `.step.gz`. Run `gunzip -k front_panel/CAD/*.step.gz` before opening them or running `sha256sum -c SHA256SUMS`. The manifest lists the uncompressed files.

![RT101 and RT102 on the top copper](docs/figures/Sensor_locations.png)

## Tap and hold for ON or OFF

Tap for **50–500 ms**, release, then begin a **2 s hold within 2 s**. A single tap posts a software status event. ON runs the precharge sequencer. OFF resets the main latch locally, even without CAN or an aircraft-state indication. This can cut propulsion in flight. It does not isolate the positive terminal or turn off the separate charge driver.

## Charging interfaces

The **Tattu charger** uses the main J35 terminals, P09–P12 (BATT+_S) and P01–P05 (BATT−). The 60–80 A target requires fully enhanced main MOSFETs and charger-side termination. The existing shunts and U201 cover the range. TP201 reads 1.500 V at −60 A and 1.450 V at −80 A nominally. Verify the cell profile, contact temperatures and fault response on the assembled pack. The P08 switch and F201 sit outside this path.

The **auxiliary input** uses P08 (CHG_IN) and P05 (common BATT−). GPIO46 controls Q201/Q202 through U202, allowing independent cutoff while the main output stays enabled. The 30 A target and 40 A fuse F201 apply to this branch. Candidate applications include the Project Quiver dock and a regulated generator supply for Project Spearhead.

CHG_DET_ESP senses P08 only. The shunts measure net pack current on both paths. Local OFF cannot guarantee charge termination. The host-tested button service does not implement source-specific charge control. See [Operating behavior, page 7](docs/LBMS_Rev36_Operating_Behavior.pdf#page=7).

## Battery drain

[Open the offline drain calculator](docs/LBMS_Rev36_Drain_Calculator.html) in a browser to compare states, change capacity or enter bench readings. See [Operating behavior, page 9](docs/LBMS_Rev36_Operating_Behavior.pdf#page=9) and the [engineering basis, pages 14–15](docs/LBMS_Rev36_Control_Reference.pdf#page=14).

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.523 mA | 12.6 mAh | 377 mAh | 0.64% |
| Light sleep | 0.552 mA | 13.3 mAh | 398 mAh | 0.68% |
| IDLE · MCU awake | 3.87 mA | 92.9 mAh | 2.79 Ah | 4.76% |
| Monitoring + CAN | 8.00 mA | 192 mAh | 5.76 Ah | 9.85% |
| RUN · no external load | 20.6 mA | 494 mAh | 14.82 Ah | 25.33% |

The table models the electronics at 50.4 V. It excludes cell self-discharge and balancing. STORAGE depends on unmeasured leakage. The extra 50 µA is an example. Local OFF does not put the MCU to sleep. The Rev. 36 service needs a separate wake and sleep implementation.

## Start here

| Document | Git view | PDF |
|---|---|---|
| Operating behavior · power states, precharge, latch and diagnostics | [Read](docs/LBMS_Rev36_Operating_Behavior.md) | [10 pages](docs/LBMS_Rev36_Operating_Behavior.pdf) |
| Control and circuit reference · timing, signals and measurement points | [Read](docs/LBMS_Rev36_Control_Reference.md) | [16 pages](docs/LBMS_Rev36_Control_Reference.pdf) |
| Specification · targets, timing and connector tables | [Read](docs/LBMS_Rev36_Spec_Sheet.md) | [2 pages](docs/LBMS_Rev36_Spec_Sheet.pdf) |
| Final engineering report · project goals, design evolution, studies and prototype validation | [Read](docs/LBMS_Rev36_Final_Report.md) | [12 pages](docs/LBMS_Rev36_Final_Report.pdf) |
| Temperature channel checks | [C implementation](firmware/mosfet_ntc.h) | [Local board rise](analysis/rev36/RT101_site.csv) |
| Front panel · PCB views, harness, display and pin assignments | [Read](docs/LBMS_Rev36_Front_Panel.md) | [3 pages](docs/LBMS_Rev36_Front_Panel.pdf) |
| Schematic exports | [Pin map](docs/pin_map.csv) and [test points](docs/Test_points.csv) | [Main board](docs/LBMS_PCB_Rev36.pdf) and [front panel](docs/LBMS_FP_Schematic.pdf) |

## Front-panel interface

![Main board to lid and display connections](docs/figures/Panel_link.png)

J704 on the main board connects one-to-one to J801 on the lid through a 10-position JST GH harness. J703 accepts the 24-contact display flex. FP154-D4 accepts the bare monochrome V2 panel directly. Harness A is the only board-to-board cable. See the [front-panel guide](docs/LBMS_Rev36_Front_Panel.pdf) for KiCad views and pin assignments.

## What changed

- RT101 monitors the main bank on U101 GPIO4, pin 42. RT102 monitors the auxiliary charge pair on GPIO5, pin 43. GPIO9 remains spare. Each input has a 33 kΩ pull-up to VREF2 and a 100 nF filter. No temperature limit commands OFF.
- The [button service](firmware/longshot_button) owns GPIO5 on the ESP32 and calls the precharge core. Its status and temperature events are available to the target application. See [integration notes](firmware/README.md).
- All six added parts are on the top side. U101 and other existing placements are preserved. [Rev. 34 documentation](docs/history/Rev34) is historical.
- See the [assembly notes](manufacturing/README_assembly.md) before sourcing. The full ZIP is for the project archive. Only [the Gerber archive](manufacturing/LBMS_Rev36_Gerber.zip) goes to the main PCB fabrication uploader. The BOM and CPL in that folder apply to the main board. Use front_panel/Manufacturing for FP154-D4.

## Repository map

- [Main project](kicad/LBMS_PCB.kicad_pro) and [panel project](kicad_front_panel/LBMS_FP.kicad_pro) use KiCad 10. Keep each project's local libraries and tables with it. Local KiCad session preferences are omitted.
- [Firmware](firmware/README.md) contains the experimental C headers, adapter, monitor, mocks and host tests. The historical Rev. 21 patch targets vedderb/vesc_express c085911. The upstream tree, live measurement producer and target build remain external.
- [Mechanical files](mechanical/README.md) point to the revised cover, complete battery, harness, fit gauges and original plunger.
- [DC and thermal analysis](analysis/README.md) describes the Rev. 36 matrices, results and local P08 charge study. [Reset and gate data](analysis/reset_gate) includes the static truth table, pin coordinates, divider estimates and [blank measurement form](analysis/reset_gate/Bench_log.csv). Linear estimates omit clipping, ADC errors, ground shift and transients.
- [Supply and precharge replay](simulation/supply/README.md) uses the unchanged converter study with the packaged control core. The original layout review describes what was run when Rev. 36 was created. The English release adds a separate model replay and a reproducible [start trace](simulation/supply/example.csv).
- [History](docs/history) retains English versions of earlier reports and comparison tables. [Historical switching study](simulation/switching/README.md) uses older matrices and excludes the feedback branch. [Rev. 23 estimates](simulation/reference23/README.md) are withdrawn.

## Operating limits

SW701 is a logic input. The ESP32 service recognizes the gesture on the active-low input. The core blocks a new SET at 380 ms and ends precharge commands at the first tick at or beyond 420 ms from RAMP entry. The 12 V driver rail can lag the software request. Verify startup, charge interruption, switching transients, contact heating and restart behavior on instrumented prototypes.

The latch is intended to hold across an MCU reset when its supplies stay valid. GPIO45, the comparator or a low 3V3_SAFE can reset it. Restoration of gate power with Q high may reconnect a load without precharge. Monitoring G501 alone cannot establish continuity. There is no independent main fuse or timed 150 A limit. A2, A6, J35 and the gate resistors retain the earlier design decisions. Confirm clearance at R555/R556 and rear installation of R529/R530.

## Reproduce the checks

Use a fresh extraction. The manifest covers every tracked file except itself. The Git attributes preserve file bytes across platforms. The archive has no embedded repository history. Run from the project root on Linux with KiCad CLI 10.0.8, Python 3 and a C11 compiler.

```sh
sha256sum -c SHA256SUMS
python3 verify.py
python3 front_panel/verify_panel.py
sh firmware/check.sh
```

The [release logs](docs/release_checks) record both projects under their active checks. Inspect the ignored rules in the reports and the D522 exception in [the main design rules](kicad/LBMS_PCB.kicad_dru). After edits, rerun the design checks. The verifier compares saved reports and the Rev. 36 board fingerprint.

```sh
for project in kicad/LBMS_PCB kicad_front_panel/LBMS_FP
do
  name=$(basename "$project")
  kicad-cli sch erc --severity-all --exit-code-violations -o "/tmp/$name-erc.rpt" "$project.kicad_sch"
  kicad-cli pcb drc --refill-zones --all-track-errors --schematic-parity --severity-all --exit-code-violations -o "/tmp/$name-drc.rpt" "$project.kicad_pcb"
done
```

Run `sh simulation/supply/replay.sh` in a working copy with GCC and Python 3. It replaces its CSV files. See the analysis notes for the more demanding mesh workflow. Regenerate checksums when issuing a new revision.
