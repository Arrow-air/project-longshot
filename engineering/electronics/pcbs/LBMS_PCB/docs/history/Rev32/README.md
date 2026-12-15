# Longshot 14S9P · Revision 32

Historical bench prototype based on 31. The 23-sheet design retains schematic revision 29a. D520 and D522 metadata gained supplier information. The D522 footprint used here was superseded in Rev. 33. See README_assembly.md for the historical assembly notes. The front panel, mechanical files and firmware were unchanged.

The layout review compares sixteen pairs on pp. 2–9, checks model fit on p. 10 and covers twelve outer-layer tiles on pp. 11–22. Both layers use top-view KiCad coordinates. Selected path points were transferred by script. A final fillet pass avoided pad entries and junctions. Checks used saved, refilled copper.

- 603 front and 480 back arcs. 356 radii were within 0.001 mm of 1 mm. Eleven remaining free 135° corners preserve straight entries and carry K1–K11 labels. 98 free junctions use 90°/135°/135°. One 90°/90°/180° tee keeps VS_C8 straight at 0.60 mm.
- Outer centerlines fell from 4,586.18 to 4,554.38 mm. LTC_DRIVE fell from 13.36 to 7.03 mm across layers excluding barrels. One via eliminated the In3 leg while preserving VREF2 clearance. See Track_lengths.csv for the outer comparison.
- Straightened R404.1, R516.1, R541.1, R557.1, Q506.9, R109.2, R312.2 and Q303.2. Removed acute taps at C542.1 and TP105 and a loop at C311.1.
- The 0.25 mm GND drill at 203.85 / 216.15 moved to 203.82 / 216.19 mm with a 0.30 / 0.60 mm via. An adjacent via and In3 link changed. Total 1,404 vias.
- The old symmetric TVS pair was replaced. Four vias moved at D522. The proposed pad offset needed review with the assembler. See the archived note for dimensions and sourcing.
- STEP envelopes from VRML bounds covered 17 missing parts. Q502 and Q503 were centered in XY. No same-side envelope overlap was found. Minimum modeled gap was 0.3072 mm from U506 to C204. Fit_check.csv also includes both TVS devices. Enclosure, rails, joints and tolerances remain open.

KiCad 10.0.8 reported zero active-rule DRC, opens, schematic mismatches, ERC errors or warnings. All 1,358 pin assignments matched. See Fabrication_check.txt. No EMC qualification. The experimental 380/420 ms sequencer and gate monitor still required integration. A2, A6, J35, latch and gate resistors remained unchanged. Check R555/R556 and rear R529/R530. The board has no independent main fuse. The current operating note describes the retained reset, feedback and restart limitations. See analysis/rev32 for the historical solve. Rev. 23 switching estimates are withdrawn.
