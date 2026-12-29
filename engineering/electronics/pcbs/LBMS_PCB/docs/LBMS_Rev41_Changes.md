# LBMS_PCB Rev 41 · changes from Rev 40

> [LBMS_Rev42_Changes.md](LBMS_Rev42_Changes.md) replaces R208, keeps sources below the pack voltage off P08 and corrects the temperatures given here.

27 December 2026. Bench prototype, not built yet. Read this after the [Rev 40 note](LBMS_Rev40_Changes.md). The points come from an external review of Rev 40. What was decided about each of them is in [Design_Decisions.md](Design_Decisions.md). The flight rule is unchanged: the BMS never opens the main switch because of voltage or temperature.

Copper, holes, nets and part positions are the same as in Rev 40. Only the revision text in the rear silkscreen differs in the Gerbers.

## Charge MOSFETs

| Q201, Q202 | Rev 40 | Rev 41 |
| --- | --- | --- |
| Part | IPT015N10N5, C108964 | IPT020N13NM6ATMA1, C22443521 |
| Voltage | 100 V | 135 V |
| RDS(on) at 10 V, max | 1.5 mΩ | 2.0 mΩ |
| Package | PG-HSOF-8 | PG-HSOF-8, same land pattern |

**Why more than 100 V.** With reversed polarity at P08, a full pack and a 58.8 V source add up to 117.6 V across one MOSFET. D523 does not conduct at that voltage. A surge that D523 clamps at 103 V can also stand across Q202 when the main switch is off and the output is discharged. The Rev 37 note said the parts were 150 V types. That was wrong.

**Why not 150 V.** The gate driver VOM1271T gives about 7 to 8 V, not 10 V. The best 150 V part in this package that JLCPCB stocks, IPT025N15NM6, then has typically 2.4 to 2.7 mΩ, the 135 V part 1.8 to 2.0 mΩ. The table shows the estimated MOSFET temperature in still air at 40 °C with the busbars bolted on.

> The temperatures in this section are too low, they used old data for the fuse F201. The [Rev 42 note](LBMS_Rev42_Changes.md#p08-current-and-heat) has the new ones. The choice of the 135 V part does not change.

| Typical part | 20 A | 30 A | RT102 at 30 A |
| --- | --- | --- | --- |
| Rev 40, 100 V | 61 °C | 95 °C | 61 °C |
| **Rev 41, 135 V** | 68 to 70 °C | 120 to 128 °C | 70 to 72 °C |
| 150 V, IPT025N15NM6 | 76 to 81 °C | 159 °C to above 175 °C | 84 to 94 °C |

The limit of all three parts is 175 °C. The numbers are a [board model](../analysis/README.md#temperature-of-the-charge-pair), nothing was measured. A 135 V part with the highest RDS(on) reaches 170 °C at 30 A in the same model. **Until the first board is measured, run P08 at 20 A for longer periods.** If 150 V is wanted, IPT025N15NM6ATMA1 (C30698831) fits the same pads, but only up to about 25 A.

**RT102 limit.** RT102 sits beside the MOSFETs and reads 50 to 80 °C less at 30 A. The old limit of 100 °C at the sensor would have been too late. P08 now opens at 85 °C and closes again below 70 °C. This also applies in flight. The main switch is not affected.

A surge on a reversed input is still not covered: D523 clamps at 103 V in that direction too, together with the pack that is up to 162 V.

## Firmware

| Point | Rev 40 | Rev 41 |
| --- | --- | --- |
| Precharge into a shorted output | off after 30 ms, 6.5 J per resistor, up to 8.3 J with one late tick | off after 20 ms, 4.4 J, up to 6.3 J with one late tick |
| Key OFF, P08 not seen open within 1 s | switches off | refused if the last valid reading is 5 A or more, in either direction |
| Key OFF without a valid reading | switches off after 1 s | not changed |
| RT102 limit for P08 | 100 °C, back at 80 °C | 85 °C, back at 70 °C |

The new precharge check looks at the voltage across the main switch 20 ms after the resistors were connected. 4.7 mF stands at 58 % of the pack voltage then, 10 mF at 78 %, a short at 100 %. From 90 % on it is a short. The pulse curve of the resistors allows 6.9 J in 32 ms. Starts with up to 4.7 mF and a 15 W load work as before. This note first said 6.8 mF, see the [correction in Rev 42](LBMS_Rev42_Changes.md#corrections).

Not changed: if the ESP32 hangs while the output is shorted, only the 524 ms hardware window ends the pulse, see the [Rev 38 note](LBMS_Rev38_Changes.md).

## Corrections

- The comment in [supervisor.h](../firmware/supervisor.h) said the 35 A limit protects the port. It only limits the charge current of the pack. The source must limit its own current.
- J35 carries the number of the part on order, ET60S-D06-0-00-D06-**L**-V1-S, in schematic, BOM and lists.
- `front_panel/verify_panel.py` stopped with an error since R406 and R407 were added in Rev 40. It now checks both resistors too.
- SHA256SUMS lists the three large STEP files as they are stored. The hashes of the unpacked files are in [STEP_unpacked.sha256](../front_panel/CAD/STEP_unpacked.sha256).

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning as in Rev 40 |
| Gerbers against Rev 40 | all copper, mask, paste and outline layers and the drill file identical, only the revision text in the rear silkscreen differs |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 54 pass lines, 114 script checks |
| Firmware image in QEMU | the Rev 40 sequence again, plus a start into a shorted output: off after 20 ms, no switch-on ([log](../firmware/emulator/run.txt)) |

Nothing here has run on hardware.

## Parts supply

Q201 and Q202 are the only new part. JLCPCB had 25 pcs on 27 December, 5.02 USD each at 10 pcs, enough for 12 boards. Reserve them early. The JLCPCB entry names a wrong package, see the [assembly notes](../manufacturing/README_assembly.md#assembly).

## Open points

Those of the [Rev 40 note](LBMS_Rev40_Changes.md#open-points), and:

1. Measure Q201, Q202 and F201 with a thermal camera at 10, 20 and 30 A on P08 and compare with RT102. Then set the RT102 limit and the permitted current.
2. Measure the gate voltage of Q201 and Q202, cold and warm.
3. Check the precharge stop with a shorted output from a current-limited supply, not from the pack.
