# Final engineering report

> Rev 49 board, Rev 46 firmware. History of each change: [Changes in Rev37](LBMS_Rev37_Changes.md) · [Rev38](LBMS_Rev38_Changes.md) · [Rev39](LBMS_Rev39_Changes.md) · [Rev40](LBMS_Rev40_Changes.md) · [Rev41](LBMS_Rev41_Changes.md) · [Rev42](LBMS_Rev42_Changes.md) · [Rev43](LBMS_Rev43_Changes.md) · [Rev44](LBMS_Rev44_Changes.md) · [Rev45](LBMS_Rev45_Changes.md) · [Rev46](LBMS_Rev46_Changes.md) · [Rev47](LBMS_Rev47_Changes.md) · [Rev48](LBMS_Rev48_Changes.md) · [Rev49](LBMS_Rev49_Changes.md).

## Longshot 14S9P battery management system

Longshot is the overall project to develop a 14S9P aircraft battery. As part of that work, we converted the original SL_PCB into a full-featured battery management system (BMS). The new six-layer board combines cell monitoring and balancing with smart features such as voltage-controlled precharge, push-button power control and CAN communication.

![Main board viewed from the cover side. This Rev. 34 rendering shows the power connector at the top and the monitoring and control electronics below. The sensor detail on page 11 shows the final layout.](figures/Board.png)

### The design brief

| Design input | Project value | How it shaped the design |
|------------------------|----------------------|------------------------------------------------------|
| Cell arrangement | 14S9P · 126 cells | Fourteen series groups each contain nine parallel BAK 65E cells. The monitor measures each group separately. |
| Pack capacity and voltage | 58.5 Ah · 58.8 V full | The pack calculation uses 6.5 Ah per cell and 4.20 V per group at full charge. |
| Aircraft demand | 70–80 A normally, 150 A briefly | Seven switches share the load. The thermal study includes a three-second climb and repeated pulses. |
| Avionics | 15 W from the pack, also during the start | The precharge path starts into a running load. See [Rev 37](LBMS_Rev37_Changes.md#precharge-with-a-running-load). |
| Charging | 60–80 A main, 30 A auxiliary | Tattu controls main-path termination. The BMS switches the separate P08 input. P08 runs at 20 A until the first board is measured, see [Rev 42](LBMS_Rev42_Changes.md#p08-current-and-heat). |

### What the PCB project delivered

The release brings together the main board, front panel, cover and button concepts, control software, manufacturing files and engineering studies. The work covered circuit review, layout refinement, power sequencing, heat flow, production checks and operator documentation. Board Revision 49 with firmware Revision 46 is the delivery point for that work. The firmware is frozen at Rev 46 until the first board was measured.

> The BMS has reached the bench-prototype stage. The board has not been built yet. Tests on the first assembled board will establish its operating limits under the actual load, cooling and fault conditions.

## System architecture and power paths

The ESP32-S3 supervises startup using two independent measurements. U101 provides the sum of the 14 cell-group voltages, while the ESP32 ADC measures the voltage across the discharge MOSFET bank. The difference between them tracks DC-link charging across the pack voltage range.

### Cell monitoring and balancing

The four cell harnesses bring the stack taps and temperature signals to the board. The LTC6813-1 measures the voltage difference between successive taps. The four unused upper cell inputs share the top tap, C14. The ESP32-S3 reads the monitor over SPI and can compare the sum of the 14 group voltages with the measurements at the power switches.

The sense wires C0 and C14 reach the pack copper through R15 + F15 and R16 + F16, 2.2 Ω and 0.5 A each. They replace the solder bridges JP1 and JP2, so a loose busbar cannot push pack current through a sense wire. See [Rev 40](LBMS_Rev40_Changes.md#circuit).

Each balancing channel switches a 33 Ω, 1 W resistor across its cell group. At 4.20 V, the ideal bleed current is 127 mA and resistor dissipation is 0.53 W. Simultaneous operation of all 14 channels would dissipate approximately 7.5 W in the resistors alone. Channel selection and duty cycle therefore affect the thermal budget.

### Power paths and charge termination

| Connection | What the hardware does |
|-------------------------|---------------------------------------------------------------------------|
| Aircraft supply | Current leaves the cells at BATT+, crosses the shunt bank and reaches the aircraft through J35. It returns through BATT− and the seven main MOSFETs to PACK−. |
| Tattu charging | J35 P09–P12 and P01–P05 carry the 60–80 A target with all seven main MOSFETs fully enhanced. Tattu controls termination. Current bypasses Q201, Q202 and F201. |
| Auxiliary charging | P08 and P05 accept a current-limited source. Q201 and Q202, 135 V types, can disconnect P08 without interrupting the aircraft supply. F201 (40 A) protects this branch only. D523, an SMBJ64CA, clamps surges at the charge input at 103 V. R208 in the P08 divider is a 200 V type. |
| Ground references | NT201 connects logic GND to PACK− at one point. JP402 links the CAN-side reference to BATT−. A grounded instrument or cable can bridge the switched return. |

The charger minus and the output share BATT−, so the P08 charge current returns through the main MOSFETs. **P08 connects only while the main switch really conducts:** the latch is on, the gate of Q501 has voltage and at most 4 V stand across the switch. See [Rev 46](LBMS_Rev46_Changes.md#one-rule-for-p08). On a dock the firmware therefore starts the aircraft first and closes P08 after it. The propulsion is live on the dock, the flight controller has to keep the motors disarmed there. See [Rev 43](LBMS_Rev43_Changes.md#p08-with-the-main-switch-off).

The firmware closes P08 when a source above 45 V is present for 0.3 s and is at most 3 V below the pack. It opens P08 at 4.21 V per cell, outside 3 to 42 °C, at RT102 above 85 °C, on lost cell data and after more than 35 A into the pack for 1 s. While the pack delivers 2 A or more, cell voltage, cell temperature and sensor faults do not open P08, so a generator stays connected in flight. The source must limit its own current and should block reverse current. Candidate applications include the Project Quiver charging dock and a regulated generator interface for Project Spearhead. Each still requires validation with the real source.

### Controls, data and enclosure

The FP154-D4 front panel integrates the 1.54-inch display, push button, four LEDs and display bias supply on a single PCB. A ten-wire harness connects it to the main board. The cover retains the four display mounting points and the original control positions.

The main board provides CAN, USB-C and microSD interfaces. CAN runs at 1 Mbit/s. Frame 0x0B5 carries the alarm state every 200 ms, and the flight controller has to turn "land now" into a landing. Separate power controls let the controller listen for a button press while the display is asleep. The storage switch removes the normal controller supply. The cells and their sense leads still carry voltage in storage.

## Precharge, latch and overcurrent trip

The precharge branch limits inrush into the motor controllers’ DC link while the avionics already draw power. The ESP32 monitors the residual voltage across the main bank, V(BATT−) − V(PACK−), and issues SET only after detecting both an intermediate voltage and a small, settled final drop.

### Startup criteria and timing budget

A fixed delay cannot account for changes in load capacitance or gate-converter startup. The sequence combines voltage qualification with an energy limit and a firmware deadline. A separate hardware timer limits precharge if the processor stops executing.

| Step | Decision and physical effect |
|-----------------------|-----------------------------------------------------------------------------|
| Enable | The controller checks the cell sum, measured switch voltage and permission to start. It enables the two gate converters that power the MOSFET drivers 160 ms before the resistors are connected. |
| Precharge | Q506 enables a path through F501 and R529 and R530, two 3.9 Ω resistors in series. With MOSFET and fuse the path is 7.87 Ω, which limits initial current to about 7.5 A with a discharged DC link at 58.8 V. |
| Confirm progress | The voltage across the main switch bank must pass through 15–75% of pack voltage. It must then stay at or below 4 V and move by no more than 0.5 V within 20 ms, across at least three fresh readings. A 15 W load leaves 2.0 V at 58.8 V and 3.0 V at 42 V. |
| Stop on a fault | 20 ms after the resistors are connected, less than 90% of pack voltage must be left across the switch. A shorted output stops there, after 4.4 J per resistor at 58.8 V. The ramp also ends at 6.5 J per resistor, or after 250 ms without progress. 4.7 mF takes 4.0 J. After either stop the controller is locked. |
| Transfer | A new ON command must begin before 380 ms in the ramp stage. After latch confirmation, the controller releases precharge. The active sequence times out at 420 ms from ramp entry. U509 separately limits the hardware window to about 524 ms. |

If the ESP32 hangs with a shorted output, only the 524 ms window ends the pulse, and the resistors will not survive it. See [Rev 38](LBMS_Rev38_Changes.md#precharge-resistors) and [Rev 41](LBMS_Rev41_Changes.md#firmware).

### Latch retention during an ESP32 reset

U501 sustains the main driver command and the gate-converter enable through R313. With 3V3_SAFE and gate power intact, an ESP32 reset leaves the latch set unless a reset input asserts. If only gate power fails, Q can remain high. Restoring that rail can reconnect a discharged DC link without another precharge cycle.

A stalled task restarts the ESP32 after 5 s and the main switch stays on. When the latch is on but more than 4 V stand across the main switch, or the gate of Q501 has less than 6 V, for 0.5 s, the firmware raises the warning SWITCH FAULT. It is not "land now", because a broken divider looks the same. See [Rev 45](LBMS_Rev45_Changes.md#p08-follows-the-measured-voltage).

### Independent overcurrent trip

Six 0.30 mΩ shunts in parallel produce an effective 50 µΩ. The INA241A3 turns this voltage into 2.5 mV per ampere around a 1.65 V midpoint. At 80 A, TP201 reads 1.850 V on discharge and 1.450 V on charge. The existing front end covers the full Tattu target. The firmware measures the zero point on LTC6813 GPIO9 as half of 3V3_SAFE in the same scan, so drift of that rail cancels out. The two U203 comparators detect opposite current directions and reset the main latch at approximately ±254 A without waiting for software.

> The trip removes the main gate command. The body diodes can still carry charge current. Tattu termination and the P08 cutoff are separate functions. There is no independent main fuse or timed 150 A limit. By design decision the hardware trip is the fuse of this pack.

The BMS never opens the main switch in flight because of voltage or temperature. It raises an alarm and the flight controller lands. The main switch opens only at the trip, by key, at loss of the latch supply, and on the ground for a forgotten pack.

## PCB layout development

The six-layer board combines high-current paths, millivolt-level shunt sensing and digital control within a 200 × 115 mm envelope. Reviews covered current distribution, the separation of PACK− and logic GND, pad access for inspection and routing continuity.

### From schematic to copper

The schematic work grouped circuits by function and made local connections easier to trace. On the board, the reviews used enlarged views of both outer layers to catch problems that a connection check accepts, including unnecessary detours, small copper spurs and traces that joined adjacent pins inside the soldering area.

| Stage | Design work and evidence |
|----------------------|------------------------------------------------------------------------------|
| Through Rev. 30 | The fabrication review checked the extra holes near F201 and divided the large MOSFET paste openings into smaller windows. The exported paste layers contained 120 windows across ten devices. |
| Rev. 31–32 | We reviewed pad exits and junctions, moved joins away from IC pads and rounded turns where clearance allowed. Total outer-layer track length fell from 4,602.64 to 4,554.38 mm over these two passes. LTC_DRIVE shortened from 13.36 to 7.03 mm across layers. |
| Rev. 33 | The layout aligned 26 PACK− vias, regularized via sizes and restored the Bourns land pattern on D522. The 1 mm clearance rule has a local exception between features within D522. |
| Rev. 34 | Each balancing resistor gained a consistent pair of nearby ground vias. VS_C9 and VS_C11 follow parallel turns. Within the lower review area, the In2 PACK− fill fell from 2,564 to 1,240 mm². In1 and In4 provide logic ground references. |
| Rev. 35 | Six top-side parts and eleven vias add two temperature channels. Existing component locations and the main power via counts were retained. |
| Rev. 37–38 | Decoupling capacitors moved to their pins, for example C402 from 27.9 to 0.5 mm. D523 sits next to J35. Two SMD resistors replaced the large precharge resistors and sit side by side. U201 moved to the SOT-23-8 package. |
| Rev. 39–40 | The gate parts of the main MOSFETs now stand in the gaps between the switches. The PACK− copper from the busbar bolts to all sources fell from 27.5 to 22.2 µΩ. The precharge path is 0.6 mm wide. R15, F15, R16 and F16 replaced the bridges at the ends of the stack, and the CAN transceiver gained its small capacitors at the pins. |
| Rev. 41–46 | No copper change. Rev 41 and Rev 42 changed parts only (Q201, Q202 and R208). Rev 43 to Rev 46 changed firmware and notes. |
| Rev. 47–49 | Copper only. 69 places with S-curves and steps were simplified, 89 of 140 junctions got a straight trunk with square branches, and 109 of 138 junctions got rounded inner corners. A real 0.01 mm² copper sliver on In2 was removed. An unused 142 mm² GND piece on In1 between BATT− and PACK− is no longer filled. Load-current copper resistance changed by at most 0.11%. See [Rev 47](LBMS_Rev47_Changes.md#tracks-cleaned-up), [Rev 48](LBMS_Rev48_Changes.md#junctions-of-tracks) and [Rev 49](LBMS_Rev49_Changes.md#rounded-junctions). |

### Auxiliary charge-link resistance

The local charge-link study compared the same endpoints from F201 pad 1 to Q201 pad 9 on a 0.075 mm mesh. The calculated resistance fell from 157.03 µΩ on Rev. 32 to 137.53 µΩ on Rev. 33 and stayed there through Rev. 49. This 12.4% reduction brings the modeled loss on that segment to 0.220 W at 40 A. This model excludes the Tattu path and the rest of the auxiliary branch.

The copper from F201 to the P08 contact is 0.44 mΩ at 20 °C and 0.54 mΩ at 80 °C. With the current F201 data (1.30 mΩ cold, 110 mV at 40 A), the board model estimates these temperatures in still air at 40 °C with the busbars bolted on:

| Q201 and Q202, typical part | MOSFET | F201 pads | RT102 |
|--------------------|----------------|----------------|----------------|
| 20 A | 70 to 72 °C | 70 to 71 °C | 51 to 52 °C |
| 25 A | 93 to 97 °C | 92 to 95 °C | 60 to 61 °C |
| 30 A | 133 to 141 °C | 129 to 134 °C | 75 to 78 °C |

At 30 A the fuse pads are the tighter limit for FR4. Nothing was measured. See [Rev 42](LBMS_Rev42_Changes.md#p08-current-and-heat).

The archived layout reviews in docs/history retain the before-and-after views. The underlying charge calculations are in analysis/charge/result.csv and analysis/charge/p08_path.csv.

## Local control and restart behavior

The control firmware evolved from a standalone precharge sequencer to an ESP32 service that processes SW701, samples the hardware latch and controls both startup and shutdown. The service uses the latch state to select the command and rejects a pending sequence if that state changes.

### SW701 timing

Tap the button for 50–500 ms and release it. Start the second press within two seconds of release and hold it for two seconds. The second press can finish after the start window closes. For example, a 250 ms tap, a 900 ms pause and a two-second hold produce one command 3.15 seconds after the first press. In deep sleep the first press only wakes the board. Release it, then start the gesture.

| Starting state | Response in the control software |
|--------------------------|--------------------------------------------------------------------------|
| Output off | The service requests precharge. It keeps the request active through confirmation, so the operator can let go once the hold has registered. |
| Output on | The service opens P08 and waits for two new cell scans, 0.2 to 0.3 s. From 5 A pack current in either direction OFF is refused and P08 closes again. Otherwise it clears startup requests and pulses the reset line for 20 ms. Latch feedback must stay low for at least 20 ms after the pulse, within 100 ms of the command. See [Rev 40](LBMS_Rev40_Changes.md#key-off-under-load). |
| Locked | After a trip or a failed start the first complete gesture clears the lock and does nothing else. The second one starts with all checks. The lock survives deep sleep and a restart, not a loss of supply. |
| Tap only | The LED bar shows the state of charge for 5 s. A double tap or a long press alone leaves the power state unchanged. |
| Button held at boot | The controller waits for a stable release before accepting a new gesture. The software filters contact bounce over 25 ms and prevents repeat commands during one hold. |

Key OFF also opens P08 and blocks charging and the automatic start until the source was gone for 300 ms or the output is started by key. See [Rev 46](LBMS_Rev46_Changes.md#key-off-always-blocks). After a restart of the controller with the main switch off, an attached source is ignored until it was unplugged or the output was started by key. See [Rev 44](LBMS_Rev44_Changes.md#restart-of-the-controller).

### Restart tests and gate feedback

The Rev. 26 tests injected a controller restart at 501 offsets during a simulated startup and exercised 16 combinations of inputs. At boot, the sequencer entered RUN whenever Q was high, even with full pack voltage across the switch bank. Latch feedback alone cannot establish conduction.

Rev. 27 added GATE_FB at Q501 downstream of its gate resistor. Comparing this signal with Q, the switch drop and pack current helps distinguish a driver outage from a cleared latch. A single gate measurement cannot establish current sharing across the seven branches.

> Local OFF deliberately works without CAN or an aircraft-state signal. From 5 A it is refused. Below 5 A the same complete gesture still removes propulsion power, so an aircraft that glides with stopped motors is not protected. The flight operating procedure must account for access to the button.

### Forgotten pack

An aircraft left switched on is switched off after 30 minutes in which at least one cell is below 3.10 V, the pack carries less than 2 A and P08 is open, without a break. The display shows OFF IN 5 MIN for the last five minutes and bit 13 is set in frame 0x0B5. A flight cannot meet these conditions. See [Rev 44](LBMS_Rev44_Changes.md#forgotten-pack).

## MOSFET temperature monitoring

The four external NTC channels measure cell temperature. For local measurements at the main and auxiliary MOSFETs, we assigned two spare LTC6813-1 auxiliary inputs to RT101 and RT102. GPIO9 measures the zero point of the current amplifier since Rev 40.

![Top copper of the released design. RT101 sits between Q504 and Q505. RT102 sits beside Q202, with Q201 on the reverse side. The yellow outlines identify the two sensors.](figures/Sensor_locations.png)

| Location | Monitor input | Measurement circuit |
|----------------------------|------------------------|------------------------------------------------|
| Main bank · RT101 | GPIO4 · pin 42 | R191 and C191 filter the main-bank reading. |
| Auxiliary pair · RT102 | GPIO5 · pin 43 | R192 and C192 serve Q201 and Q202. |
| External cell probes | GPIO1, 2, 6 and 7 | The four existing 10 kΩ pull-ups and 1 µF filters remain in place. |
| Other inputs | GPIO3, 8 and 9 | GPIO3 reads one gate, GPIO8 reads current and GPIO9 reads half of 3V3_SAFE through R195, R196 and C176. |

### Ratiometric NTC conversion

Each board channel uses a 10 kΩ Murata NTC, a 33 kΩ pull-up to VREF2 and a 100 nF filter. At 25 °C and VREF2 = 3.00 V, the nominal divider voltage is 0.698 V. Firmware calculates resistance from the measured divider ratio and converts it to temperature using a nominal beta of 3434 K. Invalid readings generate a diagnostic status. Neither channel opens the main switch. RT101 raises a warning above 90 °C and "land now" above 105 °C. RT102 opens P08 above 85 °C and allows it again below 70 °C, also in flight. RT102 reads 50 to 80 °C less than the MOSFETs at 30 A, so its limit is a backstop. See [Rev 41](LBMS_Rev41_Changes.md#charge-mosfets).

The six nominal divider circuits draw about 740 µA together at 25 °C. The monitor datasheet characterizes VREF2 with a 5 kΩ load, equivalent to 600 µA at 3 V. That test point is not an absolute maximum. Measure the reference with all six probes across the temperature range and calibrate each new channel against an independent probe.

Page 8 compares the modeled board temperature at RT101 with the peak PCB temperature during a current pulse. Junction temperature and the sensor time constant require separate characterization.

## Converter startup sets the timing margin

The POWER stage qualifies the input to the gate converters. In all 45 model cases the combined driver supply was still below 7 V at 20 ms after enable. The firmware therefore runs the gate supply for 160 ms before the resistors are connected. From then on the drop across the switch is a direct measure of the resistor current.

![Three modeled gate-rail startups from gate_ramp.csv. The dashed line marks a comparison voltage. The drivers’ actual readiness requires measurement.](figures/Gate_supply.png)

### Results from the replay

We replayed the startup sequence with different converter delays. Across 21 base cases and 24 sensitivity cases the combined supply reached 4.00–6.72 V at 20 ms. Its first 10 V crossing ranged from 45.17 to 110.93 ms. Constant inductance and simplified current limiting leave L501/L502 saturation and branch sharing unresolved.

The 36 regulated +5V load steps from 0.10 to 0.85 A and back produced an overall span of about 5.00–5.23 V. Startup, dropout and actual RF load bursts require separate tests. U302 would dissipate 0.935 W at 0.55 A with a 5.0 V input and 3.3 V output.

### Start completion versus load capacitance

| Pack | Largest load that starts, up to 4.7 mF, resistors ±5 % |
|-----------------------|-------------------------------------------------------|
| 58.8 V | 26 W |
| 50.4 V | 22 W |
| 42 V | 18 W |
| 36 V | 15 W |

The study allows a gate supply delay up to 150 ms. 8 mF is refused. With readings that are 2 ms old the energy limit can abort a start with 6.8 mF, so 4.7 mF is the limit to plan with. See the [correction in Rev 42](LBMS_Rev42_Changes.md#corrections) and [loaded_start.csv](../simulation/supply/loaded_start.csv). Measure the actual driver startup and aircraft capacitance to establish the operating range.

## Power loss and temperature rise

At 80 A the seven main MOSFETs account for three quarters of the board loss. The Rev. 35 study covers 101 DC cases. Its nominal model uses 25 °C copper properties, seven 3.30 mΩ switches, six 0.30 mΩ shunts, 70/61 µm copper and 20 µm via walls. The mesh was regenerated from the Rev. 36 board.

| Discharge | Copper | MOSFETs | Shunts | Board | With contacts | Total drop |
|-------------|-------------|---------------|------------|--------------|------------------|---------------|
| 70 A | 0.534 W | 2.310 W | 0.246 W | 3.090 W | 3.629 W | 51.84 mV |
| 80 A | 0.697 W | 3.018 W | 0.321 W | 4.036 W | 4.740 W | 59.25 mV |
| 150 A | 2.451 W | 10.609 W | 1.129 W | 14.189 W | 16.664 W | 111.09 mV |

Rev 39 cleared the PACK− copper in front of the main MOSFETs. At 150 A this lowers the PACK− copper loss from 0.67 to 0.55 W and the total drop from 111.1 to 110.2 mV. Rev 47 to Rev 49 change the load-current copper resistance by at most 0.11%. The table and the thermal scenarios were not rerun. See [Rev 39](LBMS_Rev39_Changes.md#main-switch-layout).

At 80 A, RS206 carries the highest shunt current at 14.39 A and dissipates 62 mW. The same resistive losses apply with reversed current under identical contact and gate conditions. The charger harness and cooling require separate verification.

At 150 A the modeled main branches carry 20.89–21.76 A. Q507 carries the highest current. Contact sharing assumes 0.20 mΩ per J35 group and 0.03 mΩ per bolt. Confirm the installed contact resistances. External cables, cells and auxiliary loads lie outside these totals.

![Board temperature above ambient at the end of each 150 A pulse, starting at steady 80 A. Each point comes from analysis/rev36/thermal.csv.](figures/Pulse_train.png)

At 8 W/(m²·K), the nominal peak board rise is 38.0 K at steady 80 A, then 46.6 K after a single 3 s pulse. At the end of the pulse, the front of the board at RT101 is 38.0 K above ambient, 8.6 K cooler than the hottest point. Increasing cooling to 30 W/(m²·K) reduces the peak rise after one pulse to 24.7 K. With 80 °C copper and 6.46 mΩ per switch, the low-cooling case reaches 84.1 K above ambient after one pulse.

After an overcurrent trip in flight, a generator on P08 pushes its current into the pack through the body diodes of the main switch, about 0.8 W per ampere, 16 W at 20 A. P08 then opens when RT101 goes above 90 °C. See [Rev 45](LBMS_Rev45_Changes.md#generator-after-a-trip).

> The model includes only four power nets and fixed resistances. It omits the NTC package dynamics, auxiliary MOSFET dissipation, logic GND, enclosure and cell heating. The separate P08 model covers the charge pair. Junction temperatures, a heatsink decision and peak duration require physical data.

## Battery drain while parked

The front-panel OFF command resets the main latch. SW301 stays in ON, so the control electronics can continue drawing current. The distinction matters for a 58.5 Ah pack parked between flights. Awake IDLE consumes about 2.80 Ah over 30 days in the reference calculation.

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.545 mA | 13.1 mAh | 392 mAh | 0.67% |
| Deep sleep, 3 s CAN listening per minute | 0.919 mA | 22.1 mAh | 662 mAh | 1.13% |
| Light sleep | 0.574 mA | 13.8 mAh | 413 mAh | 0.71% |
| IDLE · MCU awake | 3.89 mA | 93.4 mAh | 2.80 Ah | 4.79% |
| Monitoring + CAN | 8.03 mA | 193 mAh | 5.78 Ah | 9.88% |
| RUN · no external load | 20.6 mA | 495 mAh | 14.84 Ah | 25.36% |

### Storage and sleep serve different purposes

SW301 in STORAGE removes the normal BMS supply. The cell monitor retains a direct supply path. Its typical sleep draw of 6.1 µA accounts for only 4.39 mAh per month. Off-state leakage can dominate the total, so the second row shows what an additional 50 µA would cost. The board leakage remains unmeasured.

In deep sleep the current amplifier remains powered from 3V3_SAFE. Retaining the sensing and trip circuits explains why light sleep and deep sleep give similar results. Moving from awake IDLE to deep sleep saves about 2.41 Ah per month in this model. The firmware enters deep sleep with the main switch off after the sleep timeout, 60 s at the earliest. It wakes on the key, on a charger above 47.5 V and every 60 s for 3 s to listen on CAN. That adds an estimated 0.37 mA to the deep sleep value, see the second row. The current reference divider R195/R196 added in Rev 40 draws 0.165 mA from 3V3_SAFE and is included in all rows.

An aircraft left switched on stays on until the forgotten pack rule ends it. Avionics with 0.3 A empty a full pack in about eight days.

### Measurement plan

These calculations assume a constant 50.4 V, 75% incremental converter efficiency, no external load and no balancing. They exclude cell self-discharge. Measure the complete board at the cell side and include wake events. The control reference on pages 17–18 records the assumptions and the project calculator accepts measured values.

## Front panel and board connections

FP154-D4 carries the 1.54-inch display, SW701 and four yellow-green LEDs on the front. The LED register, display bias circuit and both connectors sit on the rear. The ESP32-S3 on the main PCB controls the panel.

![FP154-D4, 48.00 × 52.58 mm. The glass bonds to the upper front face. J703 and J801 sit on the rear.](figures/Panel_views.png)

### Power, data and feedback

![J704 and J801 use matching pin numbers. Teal arrows show the main board outputs. Orange arrows show return signals.](figures/Panel_link.png)

Harness A connects J704 to J801. The path between plug exits measures 48.90–49.07 mm before adding termination and service slack. The Waveshare 1.54-inch V2 flex folds around the left edge into J703, a Hirose FH12A-24S-0.5SH(55). J703 pin 8 selects four-wire SPI. L701, Q701 and D702–D704 form the bias circuit.

GPIO38 enables U304 to power the panel. SW701 connects pin 10 to ground independently of the switched rail. The main board supplies the button pull-up, so it can sense a press with the display off while +3V3 is present. SW301 in STORAGE removes that supply.

> Check the flex in J703 before bonding the glass. With the controls below the display in rear view, contact 1 is at the top. The exposed contacts face away from the PCB.

## Release verification

The verification work followed the design from the schematic through manufacturing outputs and software behavior. The checks below refer to the files delivered with board Rev. 49 and firmware Rev. 46. Earlier reports remain in the archive so that each design decision can be traced to the evidence available at the time.

| Evidence | Result | What it establishes |
|------------------------|-----------------------------------|-----------------------------------------|
| KiCad 10.0.8 | Both boards passed the enabled electrical and layout checks. ERC 0. DRC with zone refill 0 errors, 0 warnings, 0 open connections and no schematic mismatches. | The saved layout matches the electrical design under the enabled rules. The reports record excluded checks. |
| Pin comparison | 466 schematic entries and 1,402 pin assignments. The netlist of Rev 47 to Rev 49 is identical to Rev 42. | Rev 37 to Rev 40 added the parts and nets in their change notes. Rev 41 to Rev 49 changed no net. |
| Manufacturing | The main BOM and placement file agree on 443 positions, with 219 on top and 224 underneath. The main Gerber ZIP, manufacturing/LBMS_Rev49_Gerber.zip, contains 15 files. | The release checks cover part counts, copper layers, drill locations, paste and output identification. BOM and CPL are the same as in Rev 42. |
| Firmware | 89 host test lines and 114 script checks pass. test_supervisor.c checks 8,448 combinations of the P08 rule, test_dock.c and test_rest.c run the dock and forgotten pack in closed loop. The image runs five sequences in QEMU. | The host tests and the emulator exercise the control logic with simulated input. The hardware watchdog timer has never been seen to fire. Nothing has run on hardware. |
| Power studies | The DC and thermal studies use the Rev. 36 geometry, which the README still treats as valid. The local charge-link study covers every revision to Rev. 49. The P08 temperatures come from the Rev. 42 model. The supply results use the earlier converter and timing models. | The calculations identify where to measure loss and startup delay on the prototype. The withdrawn Rev. 23 switching estimates are excluded. |

### How to use the project archive

Use manufacturing for the main PCB and front_panel/Manufacturing for FP154-D4. Each has a dedicated Gerber ZIP. Order the main board with LBMS_Rev49_Gerber.zip. Boards made from the Rev 42 Gerbers have the same circuit and work with the Rev 46 firmware. The panel BOM and placement file cover 31 parts. Both placement sets include J703 (C506794) and D705–D708 (C2986030). The full archive includes both KiCad projects, CAD, firmware and reports. The schematic export is LBMS_PCB_Rev49.pdf.

SHA256SUMS identifies the delivered files. The project verifier checks the board fingerprint, pin map, production exports and saved results. The C test suite runs separately. The original reports and test output are under docs/release_checks and docs/firmware_check.txt.

## Assembly and prototype validation

First-article validation should correlate the measured startup delay, power-path temperatures and trip-to-current-decay interval with the electrical and thermal models.

### Before committing the order

| Check | Disposition |
|---------------------------|-------------------------------------------------------------------------|
| Stack and assembly | Confirm JLC061622-1080, finished copper and hole plating. Review rotations, paste, polarity, rear-mounted R529/R530 and inspection of hidden joints. Vias have a 0.15 mm annular ring on 2 oz copper, confirm with the fabricator. |
| Connector | J35, ET60S-D06-0-00-D06-L-V1-S, has no LCSC code in the placement set and was ordered through JLCPCB global sourcing. Confirm mating contacts and current rating for the actual contact population and cooling. Plan preheating, its pins sit in solid copper on up to six layers. |
| D520 and D522 | Both use the Bourns pattern with 0.70 mm land gap. The added 1 mm clearance exception applies within D522. Verify real spacing, narrow pad orientation and process for C6630092. The ten parts on order cover five boards without a spare. Resolve the wave-soldering listing with the assembler. |
| Q201 and Q202 | IPT020N13NM6ATMA1 (C22443521) is the tightest item, 25 pcs at JLCPCB on 27 December. Reserve them first. The JLCPCB entry names a wrong package. |
| Print and geometry | Rev. 33 flagged 71 texts at 0.8 mm and 70 thin footprint strokes. Check the legend proof. Recheck small clearances around the added 0402 parts. Rev. 32 model fit evidence is retained. No full new mechanical clearance test was run. |

### Tests on the first assembled board

Follow the order in [Rev 46](LBMS_Rev46_Changes.md#checks-on-the-first-board-in-this-order). Start with the monitor image on a current-limited supply and leave P08 unconnected.

| Priority | Measurement and decision |
|--------------------------|--------------------------------------------------------------------------|
| 01 · Startup | Flash the monitor image first, the header reads MONITOR BUILD, REV 46 WDT 3/3. Then capture POR_SAFE, both converters, Q506 drive, switch drop and load inrush, first with 1 mF, then with a load of about 15 W. Check actual capacitance, low-end ADC accuracy, timeout, saturation and resistor heating before accepting timing. |
| 02 · Fault response | Record ESP reset, OFF at 4.9 A and 5.1 A, loss and restoration of each rail, trip thresholds and all seven gate responses. Short pins 1 and 3 of U507 and check SWITCH FAULT. Let a task stall and check the restart with the main switch on. Resolve reconnect without precharge and define independent fault containment. |
| 03 · Thermal | Check U302, inductors, shunts, contact groups, both board faces and balancing heat. Correlate measured temperatures with the installed cooling and component limits. |
| 04 · Charging | Check live-link startup, TP201 calibration, the current zero point, cell temperatures, gate drive and Tattu cutoff on faults. On P08 record Q202 while it closes with a 1 A source, then raise the current to 20 A and compare Q201, Q202 and F201 with RT102. Measure F201 cold resistance and drop. A source 5 V below the pack must stay off. |
| 05 · Integration | Connect live ADC and cell data, start permission and the operator display. Test ON, OFF, status, sensor faults and charge limits with the physical panel. All CAN nodes run at 1 Mbit/s, connect frame 0x0B5 to the landing action. On the dock, key OFF and a controller reset must leave the aircraft off, no propellers. Test the trip with a source on P08 and the forgotten pack with a short `LS_REST_MS`. |

### Release decision

Use this revision as the baseline for controlled prototype testing. Record the board serial number, firmware build, load and cooling with the traces. Keep P08 at 20 A and the output at 4.7 mF until both were measured. Before flight, establish the connector and thermal limits, confirm how the system interrupts a fault and review the consequences of local OFF and gate-power recovery.
