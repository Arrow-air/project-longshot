# LBMS_PCB Rev 46 · changes from Rev 45

29 December 2026. Bench prototype, not built yet. Read this after the [Rev 45 note](LBMS_Rev45_Changes.md). The points come from an external review of the Rev 45 firmware. The decisions are in [Design_Decisions.md](Design_Decisions.md).

**Only firmware and notes change. The board stays Rev 42.** Schematic, layout, Gerbers, BOM and CPL are the same files as before. An order placed with the Rev 42 files is valid. For a new order use the board files of [Rev 49](LBMS_Rev49_Changes.md), they have cleaner tracks and the same circuit. The script `longshot_bms.lisp` did not change either.

**The firmware is frozen here until the first board was measured.** Start with the monitor image on a current-limited supply and leave P08 unconnected. Charging on the dock and flight come after the checks at the end.

## One rule for P08

**P08 connects only while the main switch really conducts:** the latch is on, the gate of Q501 has voltage and at most 4 V stand across the switch.

Up to Rev 45 there was a second way. With the main switch off, P08 could connect onto an output that still held charge near pack voltage, and the firmware switched the main switch on afterwards. That way is gone, together with its exceptions:

| Situation | Rev 45 | Rev 46 |
| --- | --- | --- |
| Voltage channel at the main switch stuck near zero, output empty | output looked charged, P08 closed onto it | stays open, no start, no lock |
| Dead gate driver, load below about 1.2 W | P08 closed, also onto a source that is too low, and the 5 s limit did not end it | stays open, SWITCH FAULT |
| Voltage reading up to 100 ms old | could connect P08 onto an output that had fallen meanwhile | no connection with the main switch off, readings older than 10 ms do not count |
| Charger plugged in while the output still holds charge | connected at once | waits until the output is nearly empty, then the usual start |

The last line is the price: about 30 s of waiting with running avionics, up to 80 s without a load. It matters only if the charger is plugged in right after key OFF.

A generator that is connected in flight stays connected if one of the measurements fails. After an interruption or a restart of the controller it does not come back then. SWITCH FAULT on the display and in CAN frame 0x0B5 shows a gate or voltage reading that does not fit.

## Key OFF always blocks

Key OFF blocks charging and the automatic start until the source was gone for 300 ms or the output is started by key. Up to Rev 45 it did so only if the port saw the source at that very moment. A plug that bounced for 50 ms could start the aircraft again half a minute later.

## Smaller points

- **After a trip in flight** the generator now survives a missing voltage reading for 0.3 s. Rev 45 cut it off at the first one. A measured breakdown of the output still ends it at once.
- **Revision and watchdog.** The start-up messages announced for Rev 45 exist only in the emulator build, the log console is off in both delivered images. The log on the card now has two more columns, `rev` and `wdt` (7 means that the watchdog has all three services). The monitor image shows both in the display header: REV 46 WDT 3/3.

## Left as it is

If a cell recovers from 3.09 to 3.10 V in the very last scan before a forgotten pack is switched off, or if a single scan fails during the 30 minutes, the output can still go off. That is on the ground, below 2 A and with an almost empty pack.

## Checks

| Check | Result |
| --- | --- |
| Schematic, layout and manufacturing files against Rev 42 | identical, checksums compared |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 89 pass lines, 114 script checks |
| The rule itself ([test_supervisor.c](../firmware/test_supervisor.c)) | 8,448 combinations of latch, gate, voltage, source, lock, trip and restart. 480 connect, all of them with a conducting main switch |
| Closed-loop test ([test_dock.c](../firmware/test_dock.c)) | checks the rule at every connection. New: 210 cases with a stuck voltage channel, 300 with a dead gate driver and 0 to 1.5 W, 54 key OFFs with a bouncing plug |
| Reviewer's own programs against Rev 46 | none of the reported P08 and restart cases left |
| Firmware image in QEMU | [five runs](../firmware/emulator/run.txt) |

The hardware watchdog timer still has not been seen to fire, see the [Rev 44 note](LBMS_Rev44_Changes.md#checks). Nothing here has run on hardware.

## Checks on the first board, in this order

1. Monitor image, current-limited supply, P08 open. Header MONITOR BUILD, REV 46 WDT 3/3. Compare cell voltages, currents, temperatures and the voltages in the log with a multimeter.
2. Power image, P08 open. Start by key without and with a load of about 15 W, key OFF, `wdt` = 7 in the log. Let a task stall on purpose (test build) and see the restart with the main switch still on.
3. Dead gate driver: short pins 1 and 3 of U507, start by key. SWITCH FAULT has to appear.
4. P08 with a source limited to 1 A: record current and voltage of Q202 while it closes, then raise the current step by step to 20 A and compare the temperatures with RT101 and RT102.
5. Dock: key OFF while charging, controller reset with the charger attached. The aircraft has to stay off both times. No propellers.
6. Overcurrent trip with a current-limited source at P08.
7. Forgotten pack with a short `LS_REST_MS` and `LS_REST_NOTICE_MS`.

The details are under "Open points" in the notes of [Rev 45](LBMS_Rev45_Changes.md#open-points), [Rev 44](LBMS_Rev44_Changes.md#open-points) and [Rev 43](LBMS_Rev43_Changes.md#open-points).
