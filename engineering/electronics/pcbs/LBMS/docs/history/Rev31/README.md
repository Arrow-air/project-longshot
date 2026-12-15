# Longshot 14S9P · Board 31 and schematic 29a

Historical bench prototype. See the current root README for operating constraints and verification. Front panel, mechanics, assembly, schematic and firmware did not change from board 30.

## Routing changes

The 24-page review shows measurements, twelve detail pairs, twenty copper spurs and twelve outer-layer tiles. All coordinates use the top view. Warm colors indicate replaced tracks and teal indicates replacements. Views use extracted tracks, vias, pads and filled zones. Paths were selected individually and applied by script.

- Outer centerlines fell from 4,602.64 to 4,586.18 mm, including reductions of 9.02 mm on GND and 5.90 mm on C14. The original table covered 270 nets. Length alone cannot qualify timing or EMC.
- C310 gained a shared +5 V node. U101, U201 and interlock fan-outs changed. U101.59/60 now join at an external via. Only one of 1,405 vias moved, near TRIP_OK, retaining GND on F.Cu, In1, In4 and B.Cu.
- Twenty local pour keepouts removed flagged spurs. Four more clear gaps at U101, U201 and U604. They affect only the respective outer fill. U401.41 retains its split pad. The filter can miss short or broad features.
- Free routes have no 90° turns or inline width changes. All 102 free junctions have 135°/135°/90° angles. VBAT_GATE, VBAT_SW and VS_C8 change width at branches. Other changes occur at contacts. Round test pads and J401 retain some diagonal connections.
- Saved and refilled DRC with schematic parity passed. ERC used the existing rules. Historical Gerbers are superseded.

## Drawing history

Sheet 2 uses two cell columns and eleven frames for supplies, references, bias, filtering, temperature and diagnostics. U101 and TP101–TP106 use aligned axes. Sheets 1 and 17–22 gained label space and the two 12 V branches on sheet 21 match. Sheets 3–16 and 23 received only the 29a revision text. The 23 sheets in ten files retain 1,358 assignments and 444 records. Sheet 23 groups the interlock into six wired blocks. Symbols are in LBMS_Logic.kicad_sym. LBMS_Rev28 retains its library name.

All 19 test points have signal names. CN1–CN4 and J704 show pin order. TP404 remains by BOOT. Fixture coordinates changed since 28. Revision 30 shortened outer runs by about 33.5 mm and rounded functional silk frames. JP1, JP2, PAD1 and PAD2 are copper features. See the adjacent Rev30 folder for earlier records.

The 380/420 ms experimental controller limits and passive monitor were pending integration. A2, A6, J35, gate resistors, latch and absence of independent main fuse were unchanged. Check R555/R556 by the rail and bottom-mounted R529/R530. See the current operating note for the inherited reset, gate feedback and restart limitations. Historical comparisons use analysis/rev31 and the earlier datasets. The Rev. 23 switching predictions were withdrawn.
