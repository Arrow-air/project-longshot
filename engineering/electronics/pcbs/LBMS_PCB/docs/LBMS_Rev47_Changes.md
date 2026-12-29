# LBMS_PCB Rev 47 · changes from Rev 46

29 December 2026. Bench prototype, not built yet. The board goes from Rev 42 to Rev 47. The firmware stays [Rev 46](LBMS_Rev46_Changes.md).

**Only the routing of tracks changes.** Schematic, netlist, parts, part positions, BOM and CPL are the same as in Rev 42. Rev 47 is replaced by [Rev 48](LBMS_Rev48_Changes.md) and [Rev 49](LBMS_Rev49_Changes.md). Order with the Gerbers of Rev 49. A board made from the Rev 42 Gerbers has the same circuit and also works with this firmware.

## Tracks cleaned up

Some tracks still had bends from earlier revisions: small S-curves, detours and steps of 0.05 to 0.2 mm in otherwise straight lines. All six copper layers were searched for them. 69 places on 41 nets are now simpler, 589 track pieces became 374.

![Twelve of the changed places, Rev 42 and Rev 47 side by side](figures/Track_cleanup_Rev47.png)

| Place | Rev 42 | Rev 47 |
| --- | --- | --- |
| PACK− at TP103, rear | S-curve, 9.0 mm | One bend around the two vias, 7.4 mm |
| BCAN_H and BCAN_L at their vias | H dips towards L and comes back | Both go straight into the parallel run |
| 12V_GATE_V, inner layer 2 | Bulge around a GND via at C204 | Straight. The via moved 0.11 mm |
| 12V_GATE_P1 and P2, inner layer 2 | V-shape | One bend |
| +5V_CAN, inner layer 2 | Passes beside its via | Runs through the centre of the via |
| 3V3_SAFE at C503 | Loop around the pad | Straight through the pad |
| CHG_DET_ESP at TP202 | Leaves the test pad at 45° | Leaves it straight |

Track widths did not change. The layout rules are the same as before: 45° steps, straight out of the pads, rounded corners of about 1 mm.

## Left as it is

These places look similar but have a reason:

- Short steps between two vias or pads where a straight line would come closer than 0.2 mm, for example LTC_IBIAS at U101 and CHG_DET_ESP on inner layer 3.
- The common step of a whole bus around an obstacle: cell taps, SPI and CAN on inner layer 3.
- The small loop between pins 6 and 7 of U201. Neighbouring pins are not linked directly.
- Long ways around the main MOSFETs and the precharge parts.

## Checks

| Check | Result |
| --- | --- |
| Netlist, 1,402 pins | identical to Rev 42 |
| BOM, CPL, Assembly, part positions | identical to Rev 42 |
| ERC | 0 |
| DRC with zone refill | 0 errors, 0 warnings, 0 unconnected |
| Vias | 1,200 as before, one GND via moved 0.11 mm |
| Load current copper (BATT+, BATT−, PACK−) | resistance between any two connections changes by at most 0.07 %, calculated on the 0.25 mm mesh |
| Copper of the P08 path at Q201/Q202 | identical |

The copper sliver warning on inner layer 2 is gone. The Rev 37 note took it for a rounding effect in the checker, that was wrong. KiCad found a real piece: a filler of 0.01 mm² that was left at the VREG via near U101 when a track changed in an earlier revision. It is removed. Three other fillers in the corners of T-joints moved with their tracks (+5V_CAN and ISNS_P).
