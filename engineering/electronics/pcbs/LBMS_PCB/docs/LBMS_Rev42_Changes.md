# LBMS_PCB Rev 42 · changes from Rev 41

27 December 2026. Bench prototype, not built yet. Read this after the [Rev 41 note](LBMS_Rev41_Changes.md). The points come from an external review of Rev 41. What was decided about each of them is in [Design_Decisions.md](Design_Decisions.md). The flight rule is unchanged: the BMS never opens the main switch because of voltage or temperature.

> The board files of this revision are replaced by [Rev 47](LBMS_Rev47_Changes.md), [Rev 48](LBMS_Rev48_Changes.md) and [Rev 49](LBMS_Rev49_Changes.md), which clean up copper only.
>
> [LBMS_Rev43_Changes.md](LBMS_Rev43_Changes.md), [LBMS_Rev44_Changes.md](LBMS_Rev44_Changes.md), [LBMS_Rev45_Changes.md](LBMS_Rev45_Changes.md) and [LBMS_Rev46_Changes.md](LBMS_Rev46_Changes.md) replace the firmware of this revision. The voltage check below works only with the main switch on, and P08 could close onto an empty output.

One resistor type changes. Copper, holes, nets and part positions are the same as in Rev 41. Only the revision text in the rear silkscreen differs in the Gerbers.

## R208, voltage divider at P08

| R208 | Rev 41 | Rev 42 |
| --- | --- | --- |
| Part | 0603WAF2003T5E, C25811 | HV03WAF2003T5E, C2778845 |
| Value, package | 200 kΩ, 1 %, 0603 | the same |
| Rated voltage | 75 V | 200 V |

R208 and R209 divide the voltage at P08 for the ESP32. They measure against PACK−. With the main switch off, a load on the output lifts BATT− towards the positive pack voltage. A 58.8 V source at P08 then stands up to 117 V above PACK−, and up to 114 V of that is across R208. A surge that D523 clamps at 103 V adds up to about 158 V. The old type was rated for 75 V.

R302 has the same value and stays the 75 V type, less than 3 V stand across it. **Do not merge the two lines in the BOM.**

## Firmware

| Point | Rev 41 | Rev 42 |
| --- | --- | --- |
| Source at P08 below the pack voltage | connected from 45 V on | stays off if it is more than 3 V below the pack |

Without this check the pack would feed current into a weak or badly set source. The 3 V cover the tolerance of the divider and the ADC. A generator that is set below the pack voltage joins as soon as the pack has come down to it. If a cell reading is missing, only the 45 V limit counts, so a broken sense wire does not cut off a generator.

Two limits of this check:

- Once the port is closed it carries pack voltage. A source that drops later is only noticed at the next look, so the source should block reverse current itself.
- With the main switch off and a load on the output, the reading is too high. A dead source, or one below the pack voltage, can be connected then. Corrected in [Rev 43](LBMS_Rev43_Changes.md#why-the-voltage-check-failed).

The press that wakes the board from deep sleep does not count as part of the key gesture. Release the key, then tap and hold as usual. The firmware did this before, the notes did not say it.

## P08 current and heat

**Run P08 at 20 A until the first board is measured.** 30 A stays the design target.

The Rev 41 table used old data for the fuse F201. Littelfuse changed the 0456040.DR in June 2025 (PCN EFU135-22) and kept the marking:

| F201, 0456040.DR | before | now |
| --- | --- | --- |
| Cold resistance | 1.05 mΩ | 1.30 mΩ |
| Voltage drop at 40 A | 55 mV | 110 mV |
| I²t | 191 A²s | 1700 A²s |

The new fuse gets hotter and tolerates longer pulses. New deliveries should be the new version, old stock can still be the old one.

The copper from F201 to the P08 contact is 0.44 mΩ at 20 °C and 0.54 mΩ at 80 °C, calculated with 18 µm plating ([script](../analysis/charge/p08_path.py), [result](../analysis/charge/p08_path.csv)). Rev 41 assumed 0.35 mΩ.

Estimated temperatures with both corrections, still air at 40 °C, busbars bolted on:

| Q201 and Q202 | Current | MOSFET | F201 pads | RT102 |
| --- | --- | --- | --- | --- |
| Typical part | 20 A | 70 to 72 °C | 70 to 71 °C | 51 to 52 °C |
| Typical part | 25 A | 93 to 97 °C | 92 to 95 °C | 60 to 61 °C |
| Typical part | 30 A | 133 to 141 °C | 129 to 134 °C | 75 to 78 °C |
| Highest RDS(on) | 20 A | 80 °C | 76 °C | 55 °C |
| Highest RDS(on) | 30 A | above 175 °C | 162 °C | 93 °C |

On a bare board without busbars, 20 A gives up to 97 °C in the MOSFET. The limit of the MOSFET is 175 °C. FR4 should stay well below 130 °C in continuous use, so the fuse pads are the tighter limit at 30 A.

The RT102 limit stays at 85 °C. In the model that means up to 162 °C in the MOSFET and up to 154 °C at the fuse pads. It is a backstop, it does not make 30 A safe. Set it again after the measurement.

All numbers come from a [board model](../analysis/README.md#temperature-of-the-charge-pair), nothing was measured.

## Corrections

- The Rev 41 note said starts with 0.5 to 6.8 mF and a 15 W load work. That holds for fresh voltage readings only. With readings that are 2 ms old, the energy limit can abort a start with 6.8 mF. **4.7 mF is the limit to plan with.** A new host test covers it with readings up to 4 ms old and ±5 % resistors.
- `analysis/charge/check.py` stopped at Rev 36. It now knows all revisions up to 42.

## Not changed

- A partial short of about 1 Ω at the output is not recognised after 20 ms. The energy limit of 6.5 J per resistor ends the pulse after a little under 40 ms and the main switch stays off.
- The paste opening of F201 stays as drawn.

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning as in Rev 41 |
| Gerbers against Rev 41 | all copper, mask, paste and outline layers and the drill file identical, only the revision text in the rear silkscreen differs |
| BOM and CPL against Rev 41 | R208 has its own line, positions identical |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 56 pass lines, 114 script checks |
| Firmware image in QEMU | the main sequence of Rev 41 again ([log](../firmware/emulator/run.txt)). The runs with a stalled task and a shorted output are from Rev 40 and Rev 41 |

Nothing here has run on hardware.

## Parts supply

R208 is the only new part. JLCPCB had 3,534 pcs on 27 December. Q201 and Q202 are still the tightest item with 25 pcs, reserve them first. See the [Rev 41 note](LBMS_Rev41_Changes.md#parts-supply).

## Open points

Those of the [Rev 41 note](LBMS_Rev41_Changes.md#open-points), and:

1. Connect a source 5 V below the pack voltage. P08 must stay open. This needs the firmware of [Rev 46](LBMS_Rev46_Changes.md).
2. Measure F201 as delivered: resistance cold, voltage drop at 20 A. That shows which version is on the board.
3. Start into the real output capacitance of the aircraft, with the avionics connected.
