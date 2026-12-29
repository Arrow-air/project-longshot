# Current distribution and thermal scenarios

> Rev 37 and Rev 38 keep the copper of the four pack nets and the P08 charge path. Small differences exist only around the precharge resistors, outside the load current path. The Rev 36 results apply unchanged. analysis/rev37 and analysis/rev38 hold the extracted geometry only.
>
> Rev 39 moves the gate parts out of the copper in front of the main MOSFETs. The PACK− copper between the busbar bolts and the sources falls from 27.5 to 22.2 µΩ. [dc_compare_rev38_rev39.csv](rev39/dc_compare_rev38_rev39.csv) holds the comparison, both boards on the 0.25 mm base mesh. The Rev 36 thermal scenarios were not rerun, their copper losses are slightly too high for Rev 39. Repeat with `BMS_VERSION=rev39 python3 mesh.py .25 base`.
>
> Rev 40 keeps the copper of the four pack nets. Only the two voltage taps changed: F15 and F16 replace the solder bridges JP1 and JP2 on B.Cu. analysis/rev40 holds the extracted geometry only.
>
> Rev 41 and Rev 42 change no copper. analysis/rev41 and analysis/rev42 hold the extracted geometry only.
>
> Rev 47 to Rev 49 change signal tracks. The copper of the four pack nets changes by at most 0.11 % per revision in resistance between any two connections (0.25 mm base mesh), and the P08 path at Q201/Q202 is identical. analysis/rev47 to analysis/rev49 hold the extracted geometry only. The files p08_rev42.json and thermal_rev42.csv still apply.

The saved PCB hash in each geometry.json identifies the source. The rev36 directory contains the four power nets, six sets of reduced conductance matrices and 101 DC cases. The root verifier checks 26 aligned PACK− vias and 361 contact holes. Keep rev23 and rev26 through rev36 for comparisons and historical switching studies. Fixed MOSFET resistances do not model changes in gate voltage from sensing.

Rev36 uses the same power networks as Rev35. Re-extraction confirmed that the model geometry is identical. The archived results are carried forward. The board digest reflects the updated revision marking.

## Reproduction

Run in a disposable copy of this directory on Linux with Python 3, NumPy, SciPy and Pillow. Scripts overwrite results. KiCad is only required for new geometry and schematic export.

- Run `python3 network.py` to solve the stored matrices or `BMS_VERSION=rev23 python3 network.py` for the older board.
- Run `sh reproduce.sh` for the Rev. 36 mesh, DC cases and thermal scenarios. Allow several minutes. The cache-rev36 directory is disposable.
- For a changed PCB, refill and save all zones before running `/usr/bin/python3 extract.py` with KiCad 10 pcbnew. Recheck outline, layer, component and path constants first.
- summary.csv contains totals. branches.csv contains individual devices, contacts and bolts. B followed by x in mm identifies a bolt. P01–P05 and P09–P12 are J35 power contacts. cases.json gives overrides.
- layers150.csv and barrels150.csv describe the reference 150 A case. Each barrel current refers to one interlayer section. Positive runs front to back. local.npz stores PACK− grid and loss data. thermal.csv reports temperature rise in K. Time 0 is steady 80 A. Time −1 is hypothetical steady 150 A.

## Electrical assumptions

KiCad zones, pads, tracks and vias of BATT+, BATT+_S, BATT− and PACK− are rasterized separately on square grids. Resistors link adjacent cells within each layer. Rev. 28 onward uses 70 µm outer and 61 µm inner copper. Earlier boards used 70 µm throughout. Resistivity is 17.24 nΩ·m at 20 °C with coefficient 0.00393/K. Rev. 36 copper center spacings are 0.203 / 0.411 / 0.292 / 0.411 / 0.203 mm. Barrels use nominal drills and assumed 20 µm plating. Rings are approximately equipotential per layer. Small holes and narrow bridges are sensitive to mesh size. Actual plating is unknown.

Each terminal groups its pads. The eight solder pins in each J35 group are ideally connected. Contact resistances sit outside the copper matrices. Bolts contact both outer layers to 4 mm radius in the baseline. External rails conduct ideally. The 0.20 mΩ per J35 group and 0.03 mΩ per bolt are model assumptions. Cells, external wiring, auxiliary loads and mating connector thermal conditions are excluded. Lower resistance at one contact can raise its current sharply.

The network couples seven individual MOSFETs and six 0.30 mΩ shunts. Q506 is off for discharge. The solver checks Kirchhoff balance and power conservation. Nominal uses 25 °C and 3.30 mΩ per main switch. max25 uses 3.80 mΩ. The hot sensitivity uses 80 °C copper and 3.80 mΩ × 1.7 for an assumed junction near 100 °C. These are scenarios without a guaranteed upper bound. open removes one branch in practice, low reduces one resistance, ideal minimizes interface resistance. thin uses 60 µm outer, approximately 52.3 µm inner and 15 µm plating. front and back restrict bolt contacts to one side. Base, fine and coarse grids use 0.25, 0.20 and 0.35 mm.

## Thermal assumptions

field.py divides the board into two thermal halves on 2 mm cells. The four power nets determine local conductivity and heat capacity. The approximate outline and smoothing can overestimate transfer across small insulating gaps. Other nets including balancing GND, enclosure, cells, solder, interfaces, auxiliary heat and exact holes are omitted or simplified. Copper uses 390 W/(m·K), 8,940 kg/m³ and 385 J/(kg·K). FR4 uses 0.30 W/(m·K), 1,850 kg/m³ and 1,000 J/(kg·K).

Copper losses follow the 0.25 mm distribution. MOSFET losses enter below the drain, shunt losses across the part and half of interface losses at contacts. Both faces use 8 or 30 W/(m²·K). A third case adds 0.10 W/K per bolt to fixed ambient at eight positions. From steady 80 A, the model applies a single 150 A pulse or ten 3 s pulses with 27 s at 80 A between them. Resistances remain fixed. Results cannot establish junction temperatures, permissible pulse duration, continuous ratings, transient sharing, overvoltage or safe operating area.

## Local auxiliary charge path (P08)

Run `OPENBLAS_NUM_THREADS=1 BMS_VERSION=rev36 python3 charge/check.py` for the stored charge geometries. Compare revisions 28–35 at 70/61 µm. The calculation covers only copper between ideal F201.1 and Q201.9 terminals at 20 °C, 20 µm barrel plating and 40 A. Grids of 0.15, 0.10 and 0.075 mm illustrate discretization sensitivity. peak_barrel_segment_A identifies the most heavily loaded interlayer section. Device resistance, wetting, switching and temperature feedback are excluded. The 30 A design target applies to P08. Tattu charging through P09–P12 bypasses this segment.

### Temperature of the charge pair

[thermal_rev42.csv](charge/thermal_rev42.csv) holds the estimated temperature of Q201 and Q202 for three types of MOSFET, with the F201 data that apply since June 2025. The last three columns show the state in which RT102 reaches its limit of 85 °C. [thermal.py](charge/thermal.py) computes it on the copper of the board, [thermal_extract.py](charge/thermal_extract.py) reads that copper out of the KiCad file. It is an estimate, nothing was measured. The assumptions stand at the top of the script.

The model takes the copper resistance of the whole path from [p08_path.csv](charge/p08_path.csv): F201 to Q201, Q201 to Q202 and Q202 to P08 add up to 0.437 mΩ at 20 °C with 18 µm plating. [p08_extract.py](charge/p08_extract.py) and [p08_path.py](charge/p08_path.py) repeat it.

### Closing P08

[p08_inrush.py](charge/p08_inrush.py) estimates the stress of Q202 while P08 closes, [p08_inrush.csv](charge/p08_inrush.csv) holds the result. The assumptions stand at the top of the script. The firmware of [Rev 43](../docs/LBMS_Rev43_Changes.md#why-p08-must-not-close-onto-an-empty-output) follows from it.

## Tattu main-path sensing and standby budget

For a fixed set of contacts and fully enhanced transistors the DC network is linear. Reversing the terminal current reverses branch currents and preserves I²R loss. The 60–80 A Tattu target uses this symmetry as an estimate. It is outside the P08 study. At 80 A the six nominal shunts in [branches.csv](rev36/branches.csv) total 0.321 W. RS206 reaches 14.39 A and 62 mW. The ideal 50 µΩ bank gives 0.320 W. The source must interrupt charge current if gate drive fails.

The [drain calculator](../docs/LBMS_Rev49_Drain_Calculator.html) models pack-side current at 50.4 V. Inspect the [control reference](../docs/LBMS_Rev49_Control_Reference.pdf#page=17) for the supply assumptions. The calculator starts with the analytic estimates, accepts measured current overrides and integrates periodic wake windows. No measured leakage or cell self-discharge is implied.

## RT101 board field

The Rev. 36 RT101_site.csv uses bilinear interpolation at (220.00, 139.95) mm from four front-side thermal grid centers at X = 219 and 221 mm and Y = 139 and 141 mm. gap_K is the highest board-grid rise across both sides minus this interpolated rise. Neither quantity resolves silicon junction temperature, package thermal lag or NTC conversion error. The auxiliary charge-path study is electrical only. RT102 response requires measurement.
