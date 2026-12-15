# Additional geometry checks · Rev. 33

These three tables come from the supplementary review of board SHA-256 `bd320e48b559150a005f5832e8d85d1bb08000904e43715b0b5ee2fa4f4f937c`. Positions use millimeters in the KiCad top view. Use the Rev. 34 archive for fabrication.

- [Silkscreen](silk.csv) contains 71 visible text or field objects with a height of 0.8 mm. Among footprint graphics, 70 positive line widths fall between 0.06 and 0.12 mm inclusive. The count excludes board-level shapes and fills with zero stroke.
- [Via junctions](junctions.csv) has two same-layer 45° departures. ISNS_P is at X 167.75, Y 143.70 on B.Cu. +5V is at X 168.10, Y 219.70 on F.Cu.
- [Close via pairs](close_pairs.csv) reports five same-net pairs below 0.90 mm center spacing.

These are review flags. The results describe the prior geometry and were carried forward for visual inspection.
