# Longshot 14S9P · Rev. 36 main board

## Top copper update · 15 December 2026

This Rev. 36 build includes the two GND fill trims shown in the [copper review](../docs/Rev36_FCu_Review.pdf). Identify this version by the SHA-256 digest of the main-board Gerber ZIP.

`9e22111556ce9d981407f1ccd048c290b379c064879972534ec644412ac71063`

## PCB order

Use only **LBMS_Rev36_Gerber.zip** in the PCB upload field. This archive contains six copper layers, two masks, two paste layers, both legends, the outline, Gerber job and a metric drill file with four slots. The front panel is a separate project. Keep the complete release ZIP out of the fabrication uploader.

The project specifies six layers, 1.6 mm nominal, JLC061622-1080, 2 oz outer and 2 oz inner options. Confirm 70 / 61 / 61 / 61 / 61 / 70 µm copper in the [stack configurator](https://jlcpcb.com/impedance) and quote. Resolve deviations before ordering. The Gerbers alone cannot select this stack.

Dielectrics from front to back are 0.1375 / 0.350 / 0.231 / 0.350 / 0.1375 mm. The models assume 10 µm solder mask per side and 20 µm barrel walls. Confirm spacing, plating and tolerances with the fabricator. None of the reviewed SMD pads requires via-in-pad. Tent both sides where the process allows. Check mask dams and 0.50 mm holes at F201. The current via count is 1,163 at 0.30 mm drill and 28 at 0.50 mm drill. Contact holes are separate.

## Assembly

BOM.csv and CPL.csv cover 425 positions. Comment holds the MPN. Grouping by MPN, footprint and LCSC produces 117 groups for 115 distinct MPNs. Two parts use two footprint names each. Assembly.csv lists individual positions. Supplier codes carry no stock guarantee or substitution approval.

- RT101 and RT102 are Murata NCU15XH103F6SRC, 0402, C333993. The local Rev35 footprint has 0.45 × 0.50 mm lands with a 0.50 mm gap. Both parts are nonpolar. The 3D file is a generic size proxy. Inspect clearance, solder joints and sensor response on the first assembled board. Keep the 33 kΩ pull-ups distinct from the 10 kΩ external-channel parts.
- J35 alone has no LCSC code. Confirm procurement and assembly separately. Keep BOM and CPL consistent when excluding any consigned or hand-fitted parts.
- D520 and D522 use Bourns PTVS2-066C-H, [C6630092](https://jlcpcb.com/partdetail/C6630092). The previous record showed Extended, zero stock and preorder. Current inventory is unverified. Confirm preorder or consignment and clarify the wave-soldering listing for a rear-side DFN before ordering.
- Both follow the [Bourns drawing, page 4](https://www.bourns.com/docs/product-datasheets/PTVS2-xxxC-H.pdf) with 1.19 × 4.93 and 5.04 × 4.93 mm lands and 0.70 mm gap. The added exception to the BATT− 1 mm rule applies inside D522 only. Confirm physical overlap, spacing and tolerances on real parts.
- Align the narrow terminal to pad 1 on each TVS. The U-shaped silk opens toward pad 2. Paste is 1:1 here. Agree aperture division, paste and void checks with the assembler. Avoid automatic footprint replacements.
- 217 top and 208 bottom positions. H602, J35, J401, R529 and R530 have through-hole connections. Agree assembly order and hand fitting. R529 and R530 sit on the rear.
- Coordinates in mm share the absolute Gerber origin. Positive Y points up so placement Y values are negative. Angles are normalized to [0°, 360°). Review rotations, origins, polarity, pin 1, side and offsets in the assembly preview. Small text and fine strokes may print poorly. Use the placement drawing to cross-check orientation.
- Use the supplied paste layers. Check paste volume before altering the 4 × 3 MOSFET drain windows. Agree foil thickness, webs, reflow, wetting and void limits. Inspect hidden joints by X-ray on first articles.

Read the final report before use. A2, J35, restart behavior and the absence of an independent main fuse remain open. No order has been submitted. Bench prototypes only.
