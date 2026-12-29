# Supply and precharge study

The Rev. 33 supplementary study is included here for the unchanged converter circuits. The English release reruns its models with the same constants and the packaged precharge.h. These are circuit scenarios. They do not extract new parasitics from the Rev. 34 layout.

Run `sh replay.sh` in a working copy with GCC, libm and Python 3. It replaces these tables.

- switch.c writes gate.csv (21 startup variants), gate_ramp.csv (three example traces) and buck.csv (36 regulated load steps from 0.10 to 0.85 A and back with 3 µs ramps over 3 ms).
- sensitivity.c adds 24 startup cases with modeled enable thresholds, 0.1 or 5 ms input ramps and one or two active branches. Paired branches are identical and synchronous. Current is per branch. The model uses fixed thresholds near 200 mV, constant inductance, approximate diodes and equivalent loads. Saturation, adaptive hysteresis and unequal sharing can change the result. t10_ms records the first crossing of a comparison voltage.
- linear.py writes uvlo.csv for the enable divider at ±1% and assumed thresholds. ldo.csv estimates junction temperature as ambient plus dissipation times an assumed thermal resistance.
- fwtest.c calls the shipped pc_step at 1 ms with 58.8 V and five purely capacitive loads. Each has 131 independently imposed gate readiness times from 20 to 150 ms. The assumed series path is 7.8 Ω plus 70.2 mΩ (Rev 38: two 3.9 Ω resistors in series). The latch is idealized. In fwtest.csv, −1 means the event never occurred. The delay starts at the gate-power command. No complete ESP32 application or hardware timing model is involved.

- loaded_start.c finds the largest constant-power load that still starts, over pack voltage, load capacitance, gate delay and ±5% resistor tolerance. 15 W starts in every case from 42 V up with 4.7 mF or less. −1 means that even an unloaded output of that capacitance runs into the time limit.

See the final report and operating note under docs for interpretation. Raw values are retained to support reproduction.

The extra example.csv trace logs inputs before the ideal latch update and GPIO outputs after pc_step for 4.7 mF and 60 ms readiness. Stage indices 0 to 7 follow the enum in precharge.h. The RC calculation continues to RUN and omits the physical turn-on of the main switch.
