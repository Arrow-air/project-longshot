# LBMS_PCB Rev 49 · changes from Rev 48

29 December 2026. Bench prototype, not built yet. The firmware stays [Rev 46](LBMS_Rev46_Changes.md).

**Only copper changes.** Schematic, netlist, parts, part positions, BOM and CPL are the same as in Rev 42 to Rev 48. Order with `LBMS_Rev49_Gerber.zip`. Boards made from the older Gerbers have the same circuit and also work with this firmware.

![Eight of the changed places, Rev 48 and Rev 49 side by side](figures/Track_corners_Rev49.png)

## Rounded junctions

The inner corners of the junctions are now rounded. The radius is 0.5 mm, less where pads or other tracks are close. 109 of 138 junctions have a rounding. The others lie inside a pad or a copper area of the same net, or directly at a via, where no corner is visible.

**When a track is moved in KiCad:** each rounding is a filled copper shape with the net of the track. It does not move with the track. Move it along or delete it. DRC reports a shape that is too close to another net. A shape left behind on its own shows up only as a copper sliver warning, if at all.

The 36 older fillers on the inner layers are replaced by the new shapes.

## Tracks

| Place | Rev 48 | Rev 49 |
| --- | --- | --- |
| Net F501 pad 2, front | Sharp turn to the left and back | Two flat bends, shorter |
| PACK− at R526 and at LED502 | Track kinks through the small pad | Track runs past the pad, short branch to it |
| +3V3_P at R723 | Corner with a via beside it | Straight track, the via sits on the junction (moved by 0.34 mm) |
| +3V3 at C401 and C402 | S-curve, enters the pad at an angle | One bend, straight into the pads |
| 32 connections to pads | Leave the pad at an angle | Leave it straight |
| BATT− on inner layer 3, +5V at U303 | Detour | Shorter |

Seven connections at the USB connector J401 still leave their pads at an angle. There is no room for another way between the pins.

## GND on inner layer 1

A piece of GND copper of 142 mm² between BATT− and PACK− hung on a single via. It had no function and is no longer filled. The GND area of inner layer 1 now starts at y = 164 mm. The two temperature sensors RT101 and RT102 get their GND over inner layer 4 as before.

## Checks

| Check | Result |
| --- | --- |
| Netlist, 1,402 pins | identical to Rev 48 |
| BOM, CPL, Assembly, part positions | identical to Rev 48 |
| ERC | 0 |
| DRC with zone refill | 0 errors, 0 warnings, 0 unconnected |
| Solder mask, paste, outline, front legend | identical to Rev 48 |
| Drills | 1,687 as before, one via moved |
| Load current copper (BATT+, BATT−, PACK−) | resistance between any two connections changes by at most 0.004 %, calculated on the 0.25 mm mesh |
| Copper of the P08 path at Q201/Q202 | identical |
