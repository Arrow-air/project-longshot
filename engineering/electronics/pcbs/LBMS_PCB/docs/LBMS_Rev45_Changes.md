# LBMS_PCB Rev 45 · changes from Rev 44

> [LBMS_Rev46_Changes.md](LBMS_Rev46_Changes.md) replaces the firmware of this revision. Two statements below were wrong for Rev 45: P08 could still close with the main switch off or with a dead gate driver at a light load, and the start-up messages about revision and watchdog are not in the delivered images.

28 December 2026. Bench prototype, not built yet. Read this after the [Rev 44 note](LBMS_Rev44_Changes.md). The points come from an external review of the Rev 44 firmware. The decisions are in [Design_Decisions.md](Design_Decisions.md).

**Only firmware and notes change. The board stays Rev 42.** Schematic, layout, Gerbers, BOM and CPL are the same files as before. An order placed with the Rev 42 files is valid. The script `longshot_bms.lisp` did not change either.

**Until the checks at the end are done:** start with the monitor image on a current-limited supply, leave P08 unconnected, no charging on the dock and no flight.

## What the review found

All points were reproduced with the reviewer's programs.

| Situation | Rev 44 | Rev 45 |
| --- | --- | --- |
| SW_STATE is high but the main switch does not carry | P08 could close onto a low output | P08 closes only if the output is measured within 4 V of the pack |
| Forgotten pack: one condition ends during the last 0.2 s before the switch-off | switched off anyway | ends the attempt, 30 full minutes again |
| Forgotten pack: current reference broken | could switch off right after it recovered | that time does not count |
| Restart on the dock, one low reading or 250 ms without contact | counted as unplugged, the aircraft could start by itself | 300 ms of valid readings in a row without a source |
| Overcurrent trip in flight with a generator | P08 opened after 5 s if more than 2 A flowed into the pack | stays until the main switch is hot |

## P08 follows the measured voltage

SW_STATE is the output of the latch U501. It says that the main switch should be on, not that it is. With a dead gate driver U507 or a dead 12 V gate supply the latch is on and the MOSFETs stay open. Rev 44 then closed P08 after a start: in the model onto 34 V at a 56 V pack. The charge switch Q202 is not made for that, see the [Rev 43 note](LBMS_Rev43_Changes.md#why-p08-must-not-close-onto-an-empty-output).

Every new connection now needs a valid reading of at most 4 V across the main switch. An existing connection does not, so a broken divider cannot cut a generator in flight.

**New warning SWITCH FAULT**, bit 14 in CAN frame 0x0B5: the latch is on, but more than 4 V stand across the main switch or the gate of Q501 has less than 6 V, for 0.5 s. It is a warning and not "land now", because a broken divider looks the same and the aircraft flies on.

The review also asks to keep P08 open whenever the controller is locked. This firmware makes one exception: latch on **and** main switch measured to carry. A dropout of SW_STATE for one 2 ms step locks the controller for the rest of the flight. Without the exception a generator would not come back after an interruption.

## Generator after a trip

If the overcurrent trip opens the main switch in flight, the motors are off. The generator then pushes its full current into the pack, through the body diodes of the main switch, and it is the only supply of the avionics. Rev 44 opened P08 after 5 s in this case. The statement in its note that the generator keeps the avionics alive was true only below 2 A.

P08 now stays closed until one of these is true:

- RT101 at the main switch is above 90 °C
- the output falls more than 4 V below the pack
- a charge limit is reached: full, too cold, too hot, more than 35 A for 1 s

It does not close again until the lock was cleared by key. The heat is about 0.8 W per ampere, 16 W at 20 A. How long that takes to 90 °C was not measured. After a failed start on the dock the 5 s limit still applies.

## Smaller points

- **Age of the last measurement.** The Rev 44 note said that the source is measured in the same 2 ms step in which the main switch closes. That was wrong. The newest ADC reading decides. It is normally up to 2 ms old, and readings older than 5 ms are refused. Nothing was changed here: a plug that is pulled 1 ms after the main switch closed has the same effect, and P08 is checked separately for 0.3 s.
- **Watchdog.** The start-up messages now say for each of the three services whether the watchdog watches it.
- **Build time.** The Rev 44 images carried the build time of Rev 43. Every image now has its own, and the first message after a start names the revision.

## Checks

| Check | Result |
| --- | --- |
| Schematic, layout and manufacturing files against Rev 42 | identical, checksums compared |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 88 pass lines, 114 script checks |
| Closed-loop test of the dock ([test_dock.c](../firmware/test_dock.c)) | 40 starts with a dead gate driver, SW_STATE stuck high, 505 interruptions of up to 250 ms, trips with 0.5 to 20 A from the generator for 10 minutes each |
| Closed-loop test of the forgotten pack ([test_rest.c](../firmware/test_rest.c), new) | 86 interruptions around the 30 minutes, none switches off. The same test fails with the Rev 44 sources |
| Reviewer's own programs against Rev 45 | none of the reported cases left. Where the latch comes on late and the main switch really carries, P08 still closes, on purpose |
| Firmware image in QEMU | [five runs](../firmware/emulator/run.txt), the fifth with a dead gate driver |

The hardware watchdog timer still has not been seen to fire, see the [Rev 44 note](LBMS_Rev44_Changes.md#checks). Nothing here has run on hardware.

## Open points

Those of the [Rev 44 note](LBMS_Rev44_Changes.md#open-points), and:

1. Dead gate driver: short pins 1 and 3 of U507, start by key with a load of about 15 W on a current-limited supply. SWITCH FAULT has to appear and P08 has to stay open.
2. Trip with a current-limited source at P08. Watch RT101 and the MOSFETs with a thermal camera at 2, 10 and 20 A.
3. Forgotten pack with a short `LS_REST_MS`: pull 2.5 A for a moment during the last seconds. The output has to stay on and the time has to start again. Shorten `LS_REST_NOTICE_MS` as well.
4. Read the start-up messages: the watchdog has to watch ls_button, ls_fast and ls_super.
