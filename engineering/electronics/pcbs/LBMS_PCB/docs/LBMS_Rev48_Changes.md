# LBMS_PCB Rev 48 · changes from Rev 47

29 December 2026. Bench prototype, not built yet. The firmware stays [Rev 46](LBMS_Rev46_Changes.md).

**Only the routing of tracks changes.** Schematic, netlist, parts, part positions, BOM and CPL are the same as in Rev 42 and Rev 47. Rev 48 is replaced by [Rev 49](LBMS_Rev49_Changes.md), order with its Gerbers. Boards made from the Rev 42 or Rev 47 Gerbers have the same circuit and also work with this firmware.

## Junctions of tracks

All 140 places where three or more tracks meet were checked, 89 changed. The rule is now:

- The trunk runs straight through and a branch leaves it at a right angle.
- Where two neighbouring pins join, a symmetric Y with a straight stem or a small square loop is used. Neighbouring pins of an IC are still not linked directly.
- Tracks leave a junction straight before they bend.

![Eight of the changed places, Rev 47 and Rev 48 side by side](figures/Track_junctions_Rev48.png)

| Place | Rev 47 | Rev 48 |
| --- | --- | --- |
| 3V3_SAFE at U511, U512 | Waves around three vias, three slanted junctions | One straight rail with square branches |
| 3V3_SAFE at C533 | Runs back in a hook to the neighbouring track | Meets it at a right angle, the hook is gone |
| 3V3_SAFE at U509, U510, U513 | Curved junctions | Straight trunk, square branches |
| Cell taps VS_C0 to VS_C13, rear | Trunk bulges at every resistor | Straight trunk |
| PACK− at Q506 and at C525, C526 | Trunk bulges at every pad | Straight trunk |
| D506, D507, D512, D513, U301, U604 | Curved junctions, vias beside the track | Straight trunk, vias on the track |
| GND_CD and +3V3 on the inner layers | Slanted junctions | Square branches |
| VS_C8, rear | Tilted by 0.5° over 57 mm | Straight |

Two vias moved so that the rail at U512 can run straight: SPI_MISO by 0.015 mm and one GND via by 0.2 mm. 765 track pieces became 494. Track widths did not change.

Left as it is: a few places on the inner layers where a via sits right at the junction, and the junctions of the test points and pads that were already clean.

## Checks

| Check | Result |
| --- | --- |
| Netlist, 1,402 pins | identical to Rev 47 |
| BOM, CPL, Assembly, part positions | identical to Rev 47 |
| ERC | 0 |
| DRC with zone refill | 0 errors, 0 warnings, 0 unconnected |
| Solder mask, paste, outline, front legend | identical to Rev 47 |
| Load current copper (BATT+, BATT−, PACK−) | resistance between any two connections changes by at most 0.11 %, calculated on the 0.25 mm mesh |
| Copper of the P08 path at Q201/Q202 | identical |
