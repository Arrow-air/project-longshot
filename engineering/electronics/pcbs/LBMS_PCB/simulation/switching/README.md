# Seven MOSFET branches · Rev. 25 study

Historical comparison model only. The results are simulated and establish no safe operating limits.

## Reproduction

Run in a disposable copy of this folder on Linux with Python 3, NumPy and libngspice.so.0 (originally ngspice 44.2). Keep analysis/rev26/base matrices in their relative path. The following commands overwrite tables.

```sh
python3 routes.py
python3 charge.py
python3 audit.py
python3 study.py
python3 sensitivity.py
python3 compare.py
```

- extract_tracks.py requires KiCad 10 pcbnew only for re-extracting tracks.json. routes.csv counts centerlines, excluding pad crossings and vertical via lengths. The common run ends at the first split. Later partial sharing is simplified.
- charge_check.csv integrates to 10 V at 75 V, 20 A per device and 10 mA gate current per nominal device (70 mA for seven). Compare one instance, m=7 and seven explicit instances. Charge during the 99% to 1% drain voltage fall approximates Miller charge. Conclusions about multiplicity apply to this implementation and netlist.
- archive_audit.csv compares the archived approach with individual devices at the same nodes, then a refitted curve. The wiring stays unchanged for that comparison. summary.csv includes added resistance and inductance distribution.
- summary.csv, branches.csv and cases.json describe 56 cases with seven branch results per case and deviations from baseline. Selected executable .cir files and decimated CSV series accompany them. CSV time zero is 2 µs in the netlist. Metrics use full traces.
- fast_summary.csv and fast_branches.csv vary the gate-drain characteristic. compare.csv, compare_branches.csv and compare_cases.json cover other variants. input_margin.csv estimates driver LED current as supply minus LED and transistor drops, divided by actual resistance. Power is I²R. The transient model assumes no delay improvement from extra input current.

## Interpretation

nominal starts a synthetic output short from 80 A. off150 requests turn-off at 150 A into an RL load. late and off150_late change several Q509 parameters together without statistical weighting. R100 through R680 vary all seven gate resistors. combined applies a fault from 150 A with low pack resistance, low external inductance, altered clamp, delay and device spread. Peaks around 2 kA and 168 mJ in the most heavily stressed device involve substantial extrapolation and provide no upper bound.

switch.py sets the baseline. BATT− and PACK− use reduced copper conductances. Positive paths are lumped. Driver, sensing, latch, cable, diode, TVS and uncoupled inductances are approximate. Measured switching curves, electromagnetic coupling, thermal feedback, dynamic failure modes and a real ESC model are absent. Verify clamp currents and parallel diode sharing. Safe turn-off, protective device ratings and supply failure behavior remain open.

The fit targets 148 nC total and about 40 nC during the drain fall. Curve shape and partial charges remain uncertain. Pre-plateau charge is about 33 nC against 58 nC data sheet Qgs. On-resistance assumes 10 V gate voltage. Integrated terminal energy differs from a specified avalanche test. Column peaks can occur at different times.

## Original sources

- [SiliUp SP015N03BGHTO V1.1](https://www.siliup.com/upload/pdf/202504/SP015N03BGHTO.pdf) and [V1.0](https://www.siliup.com/upload/pdf/202409/SP015N03BGHTO.pdf). Confirm revision for purchased lot.
- [ISOMICRON ICPL-314P-500EAXW V01](https://www.lcsc.com/datasheet/lcsc_datasheet_2412311447_ISOMICRON-ICPL-314P-500EAXW_C42432174.pdf), pp. 4–6. Manufacturer timing conditions differ from a seven-device load.
- [Yageo RC0603FR-07270RL](https://www.lcsc.com/product-detail/C137754.html). Check thermal margin in the assembly.
