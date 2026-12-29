# Longshot 14S9P · Rev. 49 main board

Identify this version by the SHA-256 digest of the main-board Gerber ZIP.

`7ed1d580884d74e1e1351442e72133355eefd9cb0e6ad8baa1b3d1f80db9a182`

## PCB order

Use only **LBMS_Rev49_Gerber.zip** in the PCB upload field. This archive contains six copper layers, two masks, two paste layers, both legends, the outline, Gerber job and a metric drill file with four slots. The front panel is a separate project. Keep the complete release ZIP out of the fabrication uploader.

The project specifies six layers, 1.6 mm nominal, JLC061622-1080, 2 oz outer and 2 oz inner options. Confirm 70 / 61 / 61 / 61 / 61 / 70 µm copper in the [stack configurator](https://jlcpcb.com/impedance) and quote. Resolve deviations before ordering. The Gerbers alone cannot select this stack.

Dielectrics from front to back are 0.1375 / 0.350 / 0.231 / 0.350 / 0.1375 mm. The models assume 10 µm solder mask per side and 20 µm barrel walls. Confirm spacing, plating and tolerances with the fabricator. None of the reviewed SMD pads requires via-in-pad. Tent both sides where the process allows. Check mask dams and 0.50 mm holes at F201. The current via count is 1,172 at 0.30 mm drill and 28 at 0.50 mm drill. Contact holes are separate.

## Assembly

BOM.csv and CPL.csv cover 443 positions. Comment holds the MPN. Grouping by MPN, footprint and LCSC produces 126 groups for 123 distinct MPNs. Three parts use two footprint names each. Assembly.csv lists individual positions. Stock and cost on 22 December 2026 are in [Parts_availability_2026-12-22.csv](Parts_availability_2026-12-22.csv), Q201, Q202 and R208 as read on 27 December.

- RT101 and RT102 are Murata NCU15XH103F6SRC, 0402, C333993. The local Rev35 footprint has 0.45 × 0.50 mm lands with a 0.50 mm gap. Both parts are nonpolar. The 3D file is a generic size proxy. Inspect clearance, solder joints and sensor response on the first assembled board. Keep the 33 kΩ pull-ups distinct from the 10 kΩ external-channel parts.
- Q201 and Q202 are Infineon IPT020N13NM6ATMA1 (135 V, C22443521) since Rev 41, on the land pattern of the old part. JLCPCB lists the part as PG-HDSOP-16 with wave soldering. The Infineon data sheet says PG-HSOF-8 (TOLL). Check picture and pin 1 in the preview and ask if the entry causes a question. Do not swap in IPTC020N13NM6, that one has a different package.
- R208 is the 200 V type HV03WAF2003T5E (C2778845) since Rev 42. R302 has the same value but stays 0603WAF2003T5E (C25811, 75 V). Do not merge the two lines and do not accept the 75 V type for R208.
- F201 is 0456040.DR (C720195). Littelfuse changed it in June 2025 (PCN EFU135-22) and kept the marking. Note the date code of the delivered lot for the measurement.
- J401 has 0.20 mm rings on its plated holes. The published JLCPCB value for component holes in 2 oz multilayer boards is 0.254 mm. The footprint has been manufactured like this before and stays. If CAM asks, confirm the holes and pads as drawn. Do not let them enlarge the pads, the gap between them would shrink to 0.09 mm.
- J35 is ET60S-D06-0-00-D06-L-V1-S and has no LCSC code. 10 pcs are on order through JLCPCB global sourcing, expected 8 January 2027. Otherwise consign or solder by hand.
- R529 and R530 are TE SMW33R9JT (3.9 Ω, 3 W, C2092914), SMD, 5.0 mm high, on the rear. They work in series, the firmware expects 3.9 Ω each. No polarity. Their terminals are 1.7 mm wide on 2.2 × 3.6 mm pads.
- U201 is now the SOT-23-8 version INA241A3IDDFR (C6051860). Check pin 1 against the dot in the preview.
- D504, D505, D508 to D511, D514 and D519 are now SMF13CA in SOD-123FL (C19077508), bidirectional, no polarity. They stand upright between the MOSFETs, right below each gate pin.
- R15 and R16 are Vishay CMB02070X2208JB200 (2.2 Ω, 1 W MELF 0207, C2076062), cylindrical, on the rear. Agree the nozzle and the paste volume, a MELF can roll before reflow. F15 and F16 next to them are 0466.500NRHF (0.5 A, 1206, C151133). No polarity.
- C612 to C614, C624, C625, R193, R406 and R407 are 0402. The other new parts are 0603.
- After assembly coat the area of U201 and the cell inputs of U101 with conformal coating. Pads there are 0.2 mm apart at up to 58.8 V.
- CN1 to CN4 are XUNPU WAFER-GH1.25-7PWB (C3029382). The land pattern is the one of JST SM07B-GHS-TB, the header is 4.35 mm high instead of 4.25 mm. Check the fit of one JST GH plug before the crimped harness is made. Alternatives with the same pattern on paper: Bossie BX-GH1.25-7PWT (C18077723), JST (C495552).
- D523 (SMBJ64CA, C123975) is new and bidirectional, no polarity. R209 is now 11 kΩ (C25950). Keep BOM and CPL consistent when excluding any consigned or hand-fitted parts.
- D520 and D522 use Bourns PTVS2-066C-H, [C6630092](https://jlcpcb.com/partdetail/C6630092). JLCPCB has none in stock. 10 pcs are on order through global sourcing, expected 11 January 2027. That is exactly five boards, no spares. JLCPCB lists the part under wave soldering, ask how they mount this rear-side DFN before ordering.
- Both follow the [Bourns drawing, page 4](https://www.bourns.com/docs/product-datasheets/PTVS2-xxxC-H.pdf) with 1.19 × 4.93 and 5.04 × 4.93 mm lands and 0.70 mm gap. The added exception to the BATT− 1 mm rule applies inside D522 only. Confirm physical overlap, spacing and tolerances on real parts.
- Align the narrow terminal to pad 1 on each TVS. The U-shaped silk opens toward pad 2. Paste is 1:1 here. Agree aperture division, paste and void checks with the assembler. Avoid automatic footprint replacements.
- 219 top and 224 bottom positions. H602, J35 and J401 have through-hole connections. Agree assembly order and hand fitting.
- Coordinates in mm share the absolute Gerber origin. Positive Y points up so placement Y values are negative. Angles are normalized to [0°, 360°). Review rotations, origins, polarity, pin 1, side and offsets in the assembly preview. Small text and fine strokes may print poorly. Use the placement drawing to cross-check orientation.
- Use the supplied paste layers. Check paste volume before altering the 4 × 3 MOSFET drain windows. Agree foil thickness, webs, reflow, wetting and void limits. Inspect hidden joints by X-ray on first articles.

Read the final report before use. A2, J35, restart behavior and the absence of an independent main fuse remain open. No order has been submitted. Bench prototypes only.
