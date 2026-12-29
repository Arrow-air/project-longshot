# LBMS_PCB Rev 43 · changes from Rev 42

> [LBMS_Rev44_Changes.md](LBMS_Rev44_Changes.md), [LBMS_Rev45_Changes.md](LBMS_Rev45_Changes.md) and [LBMS_Rev46_Changes.md](LBMS_Rev46_Changes.md) replace the firmware of this revision. P08 no longer connects with the main switch off. Three statements below were wrong for Rev 43: P08 could still close while the controller was locked, sources below the pack were accepted above about 4.04 V per cell, and key OFF on the dock was forgotten by a restart of the controller.

28 December 2026. Bench prototype, not built yet. Read this after the [Rev 42 note](LBMS_Rev42_Changes.md). The points come from an external review of Rev 42. The decisions are in [Design_Decisions.md](Design_Decisions.md). The flight rule is unchanged: the BMS never opens the main switch because of voltage or temperature.

**Only firmware and notes change. The board stays Rev 42.** Schematic, layout, Gerbers, BOM and CPL are the same files as before, and the board carries "rev 42". An order placed with the Rev 42 files is valid.

**Do not connect a charger to P08 with Rev 42 firmware or older while the pack is in an aircraft that is switched off.**

## P08 with the main switch off

| Situation at P08 | Rev 42 | Rev 43 |
| --- | --- | --- |
| Aircraft off, output empty, charger plugged in | P08 closes onto the empty capacitors | precharge, source is measured, main switch, then P08 closes |
| Aircraft off, output still charged from the last run | P08 closes | P08 closes if the output is at most 4 V below the pack, otherwise it waits until the output has discharged |
| Dead charger, or source more than 3 V below the pack | could be connected | stays off, the aircraft stays off too |
| Failed start, output shorted | P08 closed onto it | the controller locks, P08 stays open |
| Main switch on, generator in flight | | unchanged |

**The aircraft on the dock now switches on as soon as a fitting charger is plugged in**, after about 0.6 s. P08 closes 0.3 s later. Before, the aircraft switched on half a second after the charge current had started. The propulsion is live on the dock, with the full pack behind it. The flight controller has to keep the motors disarmed there.

### Why P08 must not close onto an empty output

U202 turns Q201 and Q202 on with about 19 µA. That takes one to two milliseconds, and during that time Q202 carries the charging current of the aircraft capacitors at up to 58 V.

| P08 closes with | Source capacitor | Peak current | Hottest millisecond | Compared with the 1 ms limit |
| --- | --- | --- | --- | --- |
| main switch off, output empty | 0.1 mF | 37 A | 0.8 kW | 3.6 times |
| | 1 mF | 87 A | 1.9 kW | 6.9 times |
| | 3 mF | 129 A | 2.7 kW | 9.1 times |
| main switch off, output 4 V below a 42 V pack | 3 mF | 83 A | 0.5 kW | 0.6 times |
| main switch on, 42 V pack | 3 mF | 85 A | 0.5 kW | 0.5 times |

These are [estimates](../analysis/charge/p08_inrush.csv) for 4.7 mF at the output, a 58.8 V source with a 20 A limit and typical parts ([script](../analysis/charge/p08_inrush.py)). The limit is the safe operating area of the sister type IPTG020N13NM6 at 25 °C case temperature. Nothing was measured.

### Why the voltage check failed

The divider at P08 measures against PACK−, the source returns to BATT−. With the main switch off, the voltage across the main switch adds to the reading. A 51 V source at a 56 V pack read 54.4 V with 52.6 V left on the output, and P08 closed. The pack could not discharge into the source that way, because the main switch was open. The firmware now subtracts the voltage across the main switch.

On an empty output the sum is beyond the ADC range, which ends at about 59.5 V. The firmware then only knows that something is there. It therefore starts the precharge and measures again once the output is up. The reading is exact then. If the source does not fit, the start ends 0.33 s after the precharge began, the main switch stays off and nothing locks. The avionics see a short pulse in that case. The same source is not tried again until it was unplugged or the aircraft was started by key.

## Limits to know

- With only bleed resistors at the output it takes up to about 40 s (10 kΩ, 4.7 mF) until a partly charged output is empty enough for a start, on the dock and by key.
- A failed start on the dock locks the controller. Clear the lock with the key gesture. Then unplug the charger once or start by key.
- A pack without an aircraft has no capacitor at its output. A start for the charger accepts that, a start by key still locks. For the first tests on the bench, connect a capacitor of 0.5 to 4.7 mF to the output.
- Key OFF on the dock keeps the output and P08 off until the charger was unplugged. Unplugging never switches the aircraft off.

## Monitor image

The display header of `ve_monitor.bin` reads MONITOR BUILD. Rev 42 had no visible sign, only the checksum told the images apart. The automatic start is off in that image.

## Other points of the review

- R208 may carry 141 V continuously (100 mW). The 158 V of a clamped surge are fine as a pulse only.
- D520 and D522: the ten parts on order cover five boards without a spare.
- 20 A stays the limit for P08 and 4.7 mF the limit for the output until both were measured.

## Checks

| Check | Result |
| --- | --- |
| Schematic, layout and manufacturing files against Rev 42 | identical, checksums compared |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 65 pass lines, 114 script checks |
| New closed-loop test ([test_dock.c](../firmware/test_dock.c)) | 1,728 starts on an empty output, 180 on a partly charged one, 1,144 dead chargers, 1,017 cases with 51 V at a 56 V pack, 4,032 sources from 0 to 58.8 V |
| Firmware image in QEMU | [log](../firmware/emulator/run.txt): the dock start with precharge, main switch and P08, and a 48 V source that leaves the main switch off |

Nothing here has run on hardware.

## Open points

Those of the [Rev 42 note](LBMS_Rev42_Changes.md#open-points), and before P08 is used in an aircraft:

1. Main path first, with P08 disconnected.
2. Read the port voltage with a 58.8 V source and an empty output (`bms-get-vchg` in VESC Tool). It has to show at least 58 V, otherwise the dock start never triggers.
3. 51 V source at a 56 V pack, main switch off and on, with a full, half and empty output. GPIO46 and the main switch must stay off.
4. Current and voltage of Q202 while P08 closes, first with a source limited to 1 A.
