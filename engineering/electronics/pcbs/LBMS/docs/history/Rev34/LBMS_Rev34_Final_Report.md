# Final engineering report

## Revision 34 closes the layout review

The main board and front panel passed the enabled KiCad checks. The release preserves the Rev. 34 PCB and fabrication outputs. Three questions remain before a load trial. When does Q506 actually turn on? Do the main gates stay driven through a controller reset? How hot do the power path and contacts become in the assembled enclosure?

> Disposition · Archive this revision as the bench-prototype baseline. Procurement and assembly checks remain open. No measurements establish a continuous current rating, flight readiness or safe fault interruption.

### Changes from Rev. 33

| Area | Rev. 34 result |
|------------------------|----------------------------------------------------------------------------|
| Balancing | Replaced 15 GND vias with 28 at 8 mm pitch, two per R151–R164. The main PCB now has 164 GND vias. B.Cu ground fill per 4 × 10 mm window spans 20.1–22.6 mm². The resistor pads retain their original nets. |
| Return copper | Below Y = 167.2 mm, the reviewed In2 PACK− fill fell from 2,564 to 1,240 mm². A 24.2 mm strip remains at the gate supply. In1 and In4 provide logic ground references. NT201 retains the single-point connection. |
| Cell routes | VS_C9 and VS_C11 share a concentric 45° turn on F.Cu, 0.60 mm wide at 1.00 mm center spacing. Outer-layer length changed by +4.95 and −0.36 mm respectively. Endpoints are unchanged. |
| Unchanged scope | Electrical design 29a, component placement, panel, control logic and mechanical concept. The board legend identifies Rev. 34. Previous silk and minor routing observations remain open. |

### Checks repeated for the English release

KiCad 10.0.8 reported zero active DRC violations, open connections, parity findings, ERC errors or warnings on both projects. The DRC run refilled zones without saving board edits. The reports list ignored checks, including footprint filter and ERC settings. Front-panel exclusions differ from the main board.

The verifier checked the main PCB digest and 1,358 pin assignments against the saved reference. It also checked the stored results, assembly exports, TVS geometry and 28 new ground drills. The host suite passed 19 control cases, the ESP32 mock, 501 restart offsets, 16 restart combinations and 19 passive monitor checks.

See docs/release_checks for the logs and LBMS_Rev34_Layout_review.pdf for the layer comparisons. Static checks do not establish EMC, transient response or physical fit.

## Converter startup sets the timing margin

The gate-power command and the start of conduction are separate events. The software can start its RAMP timer when the converter input looks valid at 20 ms. All 45 model cases still had a gate rail below 7 V at that point.

![Three modeled gate-rail startups from gate_ramp.csv. The dashed line marks a comparison voltage. The drivers’ actual readiness requires measurement.](figures/Gate_supply.png)

### Results from the replay

The unchanged Rev. 33 converter models were rerun with the packaged control core. Across 21 base cases and 24 sensitivity cases the combined supply reached 4.00–6.72 V at 20 ms. Its first 10 V crossing ranged from 45.17 to 110.93 ms. Constant inductance and simplified current limiting leave L501/L502 saturation and branch sharing unresolved.

The 36 regulated +5V load steps from 0.10 to 0.85 A and back produced an overall span of about 5.00–5.23 V. Startup, dropout and actual RF load bursts require separate tests. U302 would dissipate 0.935 W at 0.55 A with a 5.0 V input and 3.3 V output.

### Which capacitors reached SET?

| Load | SET / 131 | Latest modeled readiness that passed |
|-----------------------|----------------------|-------------------------------------------------------|
| 2.2 mF | 131 | 150 ms, the sweep boundary |
| 4.7 mF | 96 | 115 ms |
| 5.6 mF | 44 | 63 ms |
| 6.8 and 10 mF | 0 each | No successful point in either sweep |

Each sweep imposed readiness from 20 to 150 ms at 1 ms increments with an ideal 58.8 V source. The controller had to observe intermediate progress and a stable final drop before 380 ms of RAMP. These 655 deterministic cases are sensitivity results. They cannot establish a permissible load capacitance or a success probability.

## Power loss and temperature rise

The saved Rev. 34 electrical study covers 101 DC cases. Its nominal model uses 25 °C copper properties, seven 3.30 mΩ switches, six 0.30 mΩ shunts, 70/61 µm copper and 20 µm via walls. The PCB hash and reference cases were checked for this release. The mesh was retained.

| Discharge | Copper | MOSFETs | Shunts | Board | With contacts | Total drop |
|-------------|-------------|---------------|------------|--------------|------------------|---------------|
| 70 A | 0.533 W | 2.310 W | 0.246 W | 3.089 W | 3.628 W | 51.83 mV |
| 80 A | 0.696 W | 3.018 W | 0.321 W | 4.035 W | 4.739 W | 59.23 mV |
| 150 A | 2.447 W | 10.609 W | 1.129 W | 14.184 W | 16.659 W | 111.06 mV |

At 150 A the modeled main branches carry 20.89–21.75 A. The nominal peak is Q507. Contact sharing assumes 0.20 mΩ per J35 group and 0.03 mΩ per bolt. Confirm the installed contact resistances. External cables, cells and auxiliary loads lie outside these totals.

![Board temperature above ambient at the end of each 150 A pulse, starting at steady 80 A. Each point comes from analysis/rev34/thermal.csv.](figures/Pulse_train.png)

At 8 W/(m²·K), the nominal peak board rise is 38.0 K at steady 80 A, then 46.5 K after a single 3 s pulse. Rev. 33 gave 45.5 K for that pulse. At 30 W/(m²·K) the Rev. 34 result drops to 24.7 K. The hot sensitivity assumes 80 °C copper and 6.46 mΩ per switch. It gives 84.0 K after one pulse under low cooling.

> The model includes only four power nets and fixed resistances. It omits the new balancing GND distribution, enclosure and cell heating. Junction temperatures, a heatsink decision and peak duration require physical data.

## Assembly decisions and open tests

Keep the complete repository separate from the fabrication upload. The main-board Gerber ZIP contains 15 entries. BOM and CPL cover 419 positions, 211 top and 208 bottom. The 115 BOM groups represent 113 distinct manufacturer part numbers.

### Before committing the order

| Check | Disposition |
|---------------------------|-------------------------------------------------------------------------|
| Stack and assembly | Confirm JLC061622-1080, finished copper and hole plating. Review rotations, paste, polarity, rear-mounted R529/R530 and inspection of hidden joints. |
| Connector | J35 alone has no LCSC code in the placement set. Confirm supply, mating contacts and current rating for the actual contact population and cooling. |
| D520 and D522 | Both use the Bourns pattern with 0.70 mm land gap. The added 1 mm clearance exception applies within D522. Verify real spacing, narrow pad orientation and process for C6630092. Prior stock was zero. Confirm current stock and the wave-soldering listing. |
| Print and geometry | Rev. 33 flagged 71 texts at 0.8 mm and 70 thin footprint strokes. Check the legend proof. Two V-shaped via departures and five close pairs remain. Rev. 32 model fit evidence is retained. No full new mechanical clearance test was run. |

### First-article evidence required

| Priority | Measurement and decision |
|--------------------------|--------------------------------------------------------------------------|
| 01 · Startup | Capture POR_SAFE, both converters, Q506 drive, switch drop and load inrush. Check actual capacitance, low-end ADC accuracy, timeout, saturation and pulse heating before accepting timing. |
| 02 · Fault response | Record ESP reset, OFF, loss and restoration of each rail, trip thresholds and all seven gate responses. Resolve reconnect without precharge and define independent fault containment. |
| 03 · Thermal | Check U302, inductors, shunts, contact groups, both board faces and balancing heat. Correlate measured temperatures with the installed cooling and component limits. |
| 04 · Charge | Check current sharing on both sides of F201 and charge interruption. The 40 A copper study covers Q201.9 to F201.1 only. Its 0.075 mm mesh gives 137.53 µΩ, 5.50 mV and 0.220 W. F201.2 requires separate evidence. |
| 05 · Integration | Approve button actions, supervisor logic, cell and temperature limits, diagnostics and charger policy on a target build. Capture the build ID and pass criteria with each trace. |

Retain the original logs and measurements with the hardware serial number. Historical Rev. 23 switching limits were withdrawn. They cannot serve as acceptance criteria for this assembly.
