# Longshot 14S9P BMS · Rev 49 · FP154-D4

**Routed prototype · 15 December 2026**

FP154-D4 combines the display carrier and button board. It uses a bare Waveshare 1.54-inch monochrome V2 display, four status LEDs and one button. A single ten-wire harness connects the panel to the Rev 49 main PCB. The panel itself is unchanged since Rev 36. The control positions stay aligned with the cover openings.

![Panel and connections inside the cover](Views/wired.png)

## Build files

| Task | File |
| --- | --- |
| Review the design | [Schematic](Documentation/FP154_D4_Schematic.pdf) and [technical BOM](Documentation/FP154_D4_BOM.csv) |
| Check fit and flex | [Five-page fit guide with printable templates](Documentation/Longshot_FP154_D4_Fit.pdf) and [dimensions](Checks/Fit_review.txt) |
| Inspect routing | [Six marked copper views](Documentation/FP154_D4_Routing_Review.pdf), [branches](Checks/Branches.csv) and [lengths by net](Checks/Trace_lengths.csv) |
| Fabricate the panel | [Manufacturing instructions](Manufacturing/README.md) and [Gerbers with both drill files](Manufacturing/FP154_D4_Gerbers.zip) |
| Assemble all 31 SMD parts | [Full BOM](Manufacturing/FP154_D4_BOM.csv) and [full CPL](Manufacturing/FP154_D4_CPL.csv) |
| Assemble all 31 positions at JLC | [JLC data](Manufacturing/JLC_Assembly) and [non-SMD items](Manufacturing/Separate_sourcing.csv) |
| Verify the exports | [Electrical](Checks/ERC.rpt), [layout](Checks/DRC.rpt), [routing](Checks/Routing.txt) and [Gerber review](Checks/Export_Review.txt) |

## What changed

D4 retains the D3 netlist and all 113 pad assignments. The new Hirose FH12A land pattern moves the connector datum 0.355 mm toward the left edge in front view. The SPI and display control bundle clears both hold-down lands. Both copper layers have ground fills. The bond face is clear of signal tracks, vias, legends and components. The layout has 36 vias with 0.60 mm lands and 0.30 mm drills, including 23 ground stitches. All two-way bends are tangent arcs.

[The revised cover](CAD/FP154_D4_Cover.step) retains the four display mounting points. The two superseded screw bosses and two support posts for the old button board have been removed. Four 3.57 mm spacers set board depth. The bottom extension rests on two separate support pads. The plunger position and the original panel openings stay fixed.

The 14.30 mm tail folds once into J703 through the existing 2.067 mm edge relief. With the assumed 0.50 mm tail height and tip position, the model has a 1.625 mm centreline radius and 0.306 mm nominal clearance at the rear corner. Verify the seating geometry on the first unit.

## CAD files

| File | Contents |
| --- | --- |
| [Display board](CAD/FP154_D4_Display_Board.step.gz) | Integrated board with film, glass, flex, connector and components |
| [Seated body](CAD/J703_Seated.step) and [open envelope](CAD/J703_Open_Envelope.step) | Connector in battery coordinates. The second model reserves the 3.60 mm opening height for access checks. |
| [Front assembly](CAD/FP154_D4_Front.step.gz) | Cover, mounting hardware, control stack and harness |
| [Complete battery](CAD/FP154_D4_Pack.step.gz) | Front assembly and harness installed at the Rev 36 main PCB |
| [Substrate](CAD/FP154_D4_Substrate.step), [mounts](CAD/FP154_D4_Mounts.step) and [harness](CAD/FP154_D4_Harness.step) | Individual models in the common battery frame |
| [PCB profile](CAD/FP154_D4_Profile.dxf) and [adhesive outline](CAD/FP154_D4_Bond.dxf) | Front views with a common lower-left datum, in millimetres |
| [Fit blank](CAD/FP154_D4_Fit_blank.stl) and [spacer gauge](CAD/FP154_D4_Spacer_gauge.stl) | Trial parts in millimetres. Print one blank and four spacers. Measure them before checking clearances. |

## Front PCB and wiring

Open the [project](../kicad_front_panel/LBMS_FP.kicad_pro) with KiCad 10. The [schematic](Documentation/FP154_D4_Schematic.pdf) and the [panel map](Documentation/J703_FPC.csv) describe the raw display circuit. J802 and its module cable are removed. [Harness A](Documentation/Harness_A.csv) gives pin assignments and the nominal path from J704 to J801. Add termination and service allowance to the modelled lengths.

**J703 numbering follows the panel.** Viewed from the rear with the controls below the display, the flex enters from the right. Pin 1 is at the top and pin 24 is at the bottom. Pads 25 and 26 are mechanical anchors. Before substituting a generic socket library, verify the physical order of the contacts. The stiffener faces the board and the exposed fingers face away from it.

J703 is a Hirose FH12A-24S-0.5SH(55), C506794. Its 24 top contacts have 0.50 mm pitch. BS1 at ground selects four-wire SPI. L701 stays at 10 µH per the schematic on page 8 of the V2 panel drawing. D705–D708 are Everlight 19-217/G7C-AN1P2/6T, C2986030, with 1 kΩ per channel.

See [panel power](../firmware/Panel_power.md) for the shared rail sequence and [first article](Checks/First_article.csv) for the inspection record. The LED register has no hardware blanking interval. Its output pattern is indeterminate until the first latch edge.


## First article

1. Confirm the panel type and flex contact order. Measure the actual tip width and exposed contact length. Fit the sample to J703 before bonding. The panel and connector drawing tolerances overlap only in part. See page 4 of the fit guide.
2. Check contact witness marks, insertion, retention, bend radius, hinge access and window alignment. The socket model includes a nominal slot. Confirm the adhesive, pressure and bend requirements with the panel supplier.
3. Check SW701 travel with the original plunger, support compression, screw engagement, wire slack and off-axis visibility in the closed cover. The displayed values in the CAD images are examples.
4. Verify harness continuity and polarity with power disconnected. Exercise the switched supply, push button, LEDs, bias circuit, reset, BUSY and full display refresh on the bench before final bonding. A retained e-paper image can persist without power.

## Manufacturer references

- [Waveshare 1.54-inch bare panel, SKU 12561](https://www.waveshare.com/1.54inch-e-paper.htm)
- [Panel V2 specification and mechanical drawing](https://files.waveshare.com/upload/e/e5/1.54inch_e-paper_V2_Datasheet.pdf)
- [Hirose FH12A-24S-0.5SH(55)](https://www.hirose.com/en/product/p/CL0586-0555-2-55)
- [Hirose FH12 catalog, pages 6, 10 and 17](https://atta.szlcsc.com/upload/public/pdf/source/20240705/273A7571A132BE005F40394564F0F7F4.pdf)
- [J703 supply record and model source](https://www.lcsc.com/product-detail/C506794.html)
- [Everlight yellow-green LED](https://jlcpcb.com/partdetail/EverlightElec-19_217_G7C_AN1P26T/C2986030)
- [Sunlord SWPA series, SWPA4030S land pattern, page 3](https://datasheet.lcsc.com/datasheet/pdf/dc27f0913034a1bfb18554ababd47a88.pdf)
- [JST GH connector family](https://www.jst-mfg.com/product/pdf/eng/eGH.pdf)
