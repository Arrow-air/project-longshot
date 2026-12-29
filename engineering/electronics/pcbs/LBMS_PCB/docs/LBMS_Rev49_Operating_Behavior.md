# BMS operating behavior

> Rev 49 board, Rev 46 firmware. History of each change: [Rev37](LBMS_Rev37_Changes.md) · [Rev38](LBMS_Rev38_Changes.md) · [Rev39](LBMS_Rev39_Changes.md) · [Rev40](LBMS_Rev40_Changes.md) · [Rev41](LBMS_Rev41_Changes.md) · [Rev42](LBMS_Rev42_Changes.md) · [Rev43](LBMS_Rev43_Changes.md) · [Rev44](LBMS_Rev44_Changes.md) · [Rev45](LBMS_Rev45_Changes.md) · [Rev46](LBMS_Rev46_Changes.md) · [Rev47](LBMS_Rev47_Changes.md) · [Rev48](LBMS_Rev48_Changes.md) · [Rev49](LBMS_Rev49_Changes.md).

## Operating Behavior Overview

The Longshot 14S9P BMS switches the aircraft’s negative return through seven parallel MOSFETs. The ESP32-S3 supervises precharge. Hardware latch U501 sustains the main gate drive. The Tattu charger uses the main power terminals. A separate input, P08, allows the BMS to disconnect an auxiliary charging source.

The BMS never opens the main switch in flight because of voltage or temperature. It raises an alarm on CAN and the flight controller lands. The main switch opens in four cases only: the hardware overcurrent trip, the key sequence, loss of the latch supply, and on the ground for a forgotten pack.

### Front-panel command sequence

Use the same sequence for ON and OFF. Press SW701 for 50–500 ms, release it, then start a second press within 2 s of release. Hold the second press for at least 2 s. Only the start of the second press has to fall within the 2 s window. In deep sleep the press that wakes the board does not count. Release the key, then start the sequence.

![A 250 ms tap and 900 ms pause put the start of the hold at 1.15 s. The command fires once at 3.15 s.](figures/Gesture.png)

### Command selection

| Initial condition | Response |
|-------------------------------|---------------------------------------------------------------------|
| Single tap | The button service posts a status event on release. The LED bar shows the state of charge for 5 s. The main latch retains its state. |
| IDLE with latch low | A complete sequence requests ON. The controller checks the start permit and voltage measurements before enabling precharge. |
| LOCKED with latch low | A complete sequence clears the lock and does nothing else. The next sequence starts with all checks. |
| RUN with latch high | A complete sequence requests local OFF. The firmware opens P08, checks the load, resets U501 and checks the latch feedback. |
| Start or reset in progress | The service discards additional button sequences until the transition ends. |

> Local OFF requires no CAN connection or disarmed indication. From 5 A pack current on, in either direction, the firmware refuses OFF. Below that a valid sequence still cuts the output, so an aircraft that glides with stopped motors is not protected. See [Rev 40](LBMS_Rev40_Changes.md#key-off-under-load).

The Rev 46 firmware passes the host tests and runs in QEMU with a model of the board. Nothing has run on hardware. Target integration requires live measurements, operating permissions and display updates. See page 10 for charging, page 13 for battery drain and page 14 for panel connections.

## Power domains and startup state

SW301 controls the BMS supply. SW701 requests a change in the main output state. With SW301 in ON, the controller can monitor the pack and process button events while the discharge path remains open.

### From STORAGE to ON

In STORAGE, SW301 disables Q301. As VBAT_SW decays, the controller loses its normal supply and SW701 can no longer wake it. The cell taps and the LTC6813-1 supply remain connected. Local OFF leaves SW301 unchanged. After shutdown the controller stays in IDLE until the sleep timeout, then enters deep sleep.

In ON, Q301 supplies U301. Its +5 V output feeds separate 3.3 V regulators for the ESP32 and the latch circuitry. This separation allows a controller reset to occur without resetting U501. Both regulators still depend on the same +5 V source.

| Rail | Function during operation |
|--------------------------|--------------------------------------------------------------------------|
| +3V3 | U302 powers the ESP32 and the button input bias. |
| 3V3_SAFE | U508 supplies U501, the interlock, the current comparators and the reset supervisor. Since Rev 40 R195 and R196 also feed half of it to LTC6813 GPIO9 as the current zero point. |
| +3V3_P and +5V_CAN | The controller switches the panel and peripheral supply separately from the CAN transceiver supply. CAN communication requires both rails. |
| 12V_GATE_V | U504 and U505 supply the precharge and main gate drivers. This rail starts on demand, 160 ms before the precharge resistors are connected. |

### Reset release and button qualification

U514 holds the latch in reset for approximately 200 ms after 3V3_SAFE recovers. The ESP32 has no direct POR_SAFE input. A start request during that interval can miss the edge required to arm precharge.

The button service samples SW701 every 2 ms and debounces both edges for 25 ms. A button held at boot must first be released. A single long press or two short taps cannot toggle the output.

The sampling task, the button service and the supervisor feed the task watchdog. If one of them stands still for 5 s, the chip restarts. The main switch keeps its state in U501. P08 opens during the restart. See [Rev 40](LBMS_Rev40_Changes.md#other-firmware-changes).

> Panel power and main output state are independent. The e-paper display can retain an earlier image after its supply is removed.

## Precharge and voltage qualification

Q506 connects the motor controllers’ DC-link capacitors through F501 and R529 and R530 in series. The two 3.9 Ω TE SMW3 resistors give 7.8 Ω, 7.87 Ω with the MOSFET and fuse. At 58.8 V with a discharged DC link, the ideal initial current is about 7.5 A and each resistor takes 218 W. The avionics run from the pack and draw up to 15 W during precharge. See [Rev 38](LBMS_Rev38_Changes.md#precharge-resistors).

### Voltage criteria for handover

The ESP32 uses the sum of the 14 cell-group voltages as its reference. As the DC link charges, the measured drop from BATT− to PACK− falls. The controller checks that the drop passes through the intermediate range before accepting the final value. A running load leaves a steady drop, so the final value is a fixed voltage, not a percentage.

| Stage | Required measurement |
|-----------------------|-----------------------------------------------------------------------------|
| POWER | The input to the gate converters must reach 95–105% of pack voltage. Initial switch drop must be 80–105% of pack voltage. The gate supply runs for 160 ms before RAMP. POWER times out at 260 ms. A drop below 80% from 60 ms on means the output still holds charge. The start is then refused without a lock. |
| RAMP | At least one sample must show a drop of 15–75% of pack voltage. This rejects an abrupt transition to zero without intermediate readings. A start for a charger on the dock also accepts a drop that collapses at once, because a pack without an aircraft has almost no output capacitance. |
| Final dwell | The drop must stay at or below 4 V and move by no more than 0.5 V within 20 ms, over at least three fresh samples. A larger change starts the next dwell. |

The ramp also stops, and the controller locks, in three cases:

- 20 ms after RAMP entry 90% or more of the pack voltage is still across the switch. That is a shorted output. One resistor has taken 4.4 J at 58.8 V. See [Rev 41](LBMS_Rev41_Changes.md#firmware).
- One resistor has taken 6.5 J. 4.7 mF needs 4.0 J.
- 250 ms in RAMP without progress.

A late software tick or a missing sample before SET ends the attempt without a lock. One open resistor means no precharge at all and the controller locks. A partial short of about 1 Ω is not recognised at 20 ms, the energy limit ends it after a little under 40 ms.

| Pack | Largest load that starts, up to 4.7 mF, resistors ±5 % |
| --- | --- |
| 58.8 V | 26 W |
| 50.4 V | 22 W |
| 42 V | 18 W |
| 36 V | 15 W |

Plan with 4.7 mF or less at the output, see the [correction in Rev 42](LBMS_Rev42_Changes.md#corrections).

![Modeled startup with a 58.8 V pack and a 4.7 mF DC link, from simulation/supply/example.csv. The gate supply starts at the accepted ON request. Q506 connects the resistors at 160 ms and the controller issues SET at 340 ms.](figures/Precharge_Rev49.png)

### Timing limits

The controller must issue SET before 380 ms and complete the sequence before 420 ms, both measured from RAMP entry. U509 independently limits the precharge window to approximately 524 ms. Converter startup consumes part of this window. If the ESP32 hangs with a shorted output, only this hardware window ends the pulse and the resistors will not survive it. A timeout locks the controller and blocks automatic retry.

## Main latch and reset behavior

U501 stores the main ON command in two cross-coupled NOR gates powered by 3V3_SAFE. Its output Q drives the main gate-control path and keeps the gate converters enabled after the ESP32 releases its startup outputs.

### Setting the latch

After the voltage checks pass, the ESP32 pulses GPIO6 for at least 2 ms. U513 accepts a rising edge only while PC_DRIVE is active. U513 asserts MAIN_SET, which sets U501 if LATCH_RST is inactive. A GPIO6 level already high before precharge cannot produce the required edge.

The ESP32 reads Q on GPIO3 during CONFIRM. If Q is still low 25 ms into CONFIRM, the sequencer locks out. On confirmation, it enters RUN and releases the precharge and converter requests. This clears MAIN_SET. With both MAIN_SET and LATCH_RST low, U501 retains its state. Q keeps the gate converters enabled through R313 and Q303. It also drives U507 through Q503.

### Response to a reset or supply interruption

| Event | Latch and output response |
|-------------------------------|---------------------------------------------------------------------|
| ESP32 reset during RUN | With 3V3_SAFE and gate power intact and no reset signal asserted, U501 holds Q high. On reboot, the controller reads Q and resumes RUN without repeating precharge. A generator on P08 comes back after about one second. |
| Local OFF or overcurrent | U515 asserts LATCH_RST. Q goes low, removing the main gate command and the converter hold signal. |
| Loss of 3V3_SAFE | The latch cannot retain a valid state without its supply. U514 holds reset active during recovery. |
| Loss of gate power only | Q can remain high while the main MOSFETs lose drive. The firmware raises SWITCH FAULT. Restoring the rail can reconnect a discharged DC link without another precharge cycle. |

### Interpreting latch feedback

A high Q confirms the stored ON command, not conduction. With a dead gate driver U507 or a dead 12 V gate supply the latch is on and the MOSFETs stay open. The firmware raises the warning SWITCH FAULT, bit 14 in CAN frame 0x0B5, when Q is high but more than 4 V stand across the main switch or the gate of Q501 has less than 6 V, for 0.5 s. It is a warning, not "land now", because a broken divider looks the same. See [Rev 45](LBMS_Rev45_Changes.md#p08-follows-the-measured-voltage).

To assess conduction, correlate Q with the gate voltage, switch drop and pack current under load. GATE_FB samples Q501 only. It cannot establish current sharing across all seven MOSFETs.

## Local shutdown and overcurrent trip

Local OFF and the hardware overcurrent trip both reset U501. The firmware distinguishes a commanded shutdown from an unexpected loss of latch feedback so that a fault cannot initiate an automatic restart.

### Commanded OFF

A generator on P08 can hide the load. The firmware therefore opens P08 first and waits for two new cell scans, 0.2 to 0.3 s. At 5 A or more it refuses OFF and P08 closes again. If P08 is not seen open within 1 s, the last valid reading decides. Without a valid current reading the key switches off after 1 s. See [Rev 41](LBMS_Rev41_Changes.md#firmware).

The ESP32 then clears the SET, precharge and converter requests before pulsing GPIO45 for a nominal 20 ms. D205 routes the pulse to TRIP_RAW. U515 resets the main latch, and the interlock withdraws precharge permission.

After the pulse, the service requires Q to remain low for 20 ms continuously. Confirmation must complete before 100 ms from the OFF command. A confirmed normal shutdown returns the controller to IDLE. Missing confirmation leaves it LOCKED. A successful OFF does not clear a pre-existing lockout.

Every key OFF also blocks P08 and the automatic start on the dock until the source was gone for 300 ms or the output is started by key. This holds across a restart of the controller. See [Rev 46](LBMS_Rev46_Changes.md#key-off-always-blocks).

### Independent overcurrent path

Six 0.30 mΩ shunts in parallel give 50 µΩ. With the INA241A3 gain of 50 V/V, I_SENSE changes by 2.5 mV/A around half of 3V3_SAFE, nominally 1.65 V. Since Rev 40 the firmware measures this zero point on LTC6813 GPIO9 in the same scan, so a drift of 3V3_SAFE cancels out. Positive current denotes discharge.

| Pack current | Nominal I_SENSE | Interpretation |
|-------------------------|-------------------------|--------------------------------------------------|
| −254 A | 1.015 V | Lower U203 threshold |
| −80 A | 1.450 V | Tattu target, upper current |
| −70 A | 1.475 V | Tattu target, midpoint |
| −60 A | 1.500 V | Tattu target, lower current |
| −30 A | 1.575 V | Auxiliary input target |
| 0 A | 1.650 V | Zero-current reference |
| +80 A | 1.850 V | Normal discharge example |
| +254 A | 2.285 V | Upper U203 threshold |

Either comparator can assert TRIP_RAW without ESP32 intervention. The input filter has a nominal 2.2 µs time constant. Total interruption time also includes comparator, driver and MOSFET delays. The circuit has no timed 150 A limit or independent main fuse. The ±254 A trip is the fuse of this pack. The firmware warns above 150 A for 3 s.

After a trip or a failed start the controller is locked. The first complete sequence clears the lock, the second starts with all checks. The lock survives deep sleep and a restart of the controller, not a loss of its supply (SW301).

> OFF removes the main gate command. The positive terminal stays connected and the DC link can retain charge. Neither charging path relies on U501 for charge termination.

### Alarm and forgotten pack

The firmware sends CAN frame 0x0B5 every 200 ms in every state. Byte 0 is 0 for ok, 1 for a warning and 2 for "land now". "Land now" is set below 3.10 V on the lowest cell for 1 s, above 4.25 V on the highest cell, above 70 °C on a cell, above 105 °C at RT101 and at once if the output drops without a command. The flight controller has to act on it. The full alarm table is in the [firmware notes](../firmware/README.md#alarm).

On the ground the firmware switches off a forgotten pack. The output goes off after 30 minutes in which at least one cell was below 3.10 V, the pack current below 2 A and P08 open, without a break. The display shows OFF IN 5 MIN for the last five minutes and bit 13 is set in frame 0x0B5. The same load check as for key OFF runs first. See [Rev 44](LBMS_Rev44_Changes.md#forgotten-pack).

## MOSFET and cell temperature monitoring

The LTC6813-1 reads four external cell probes and two board-mounted NTCs. RT101 monitors the main bank in the common return. RT102 monitors Q201 and Q202, which carry auxiliary charging current only.

![Top copper. RT101 sits between Q504 and Q505. RT102 is adjacent to Q202, with Q201 on the reverse side. The yellow outlines mark the sensor locations.](figures/Sensor_locations.png)

### Acquisition and conversion

| Channel | LTC6813-1 inputs | Bias and filter |
|----------------------------|----------------------------------|--------------------------------------|
| Main bank · RT101 | GPIO4, pin 42 | R191 · 33 kΩ, C191 · 100 nF |
| Auxiliary pair · RT102 | GPIO5, pin 43 | R192 · 33 kΩ, C192 · 100 nF |
| Cell probes T1–T4 | GPIO1, 2, 6 and 7 | 10 kΩ and 1 µF per channel |
| Current zero point | GPIO9 | R195, R196 · 10 kΩ each from 3V3_SAFE, C176 · 2.2 µF |

For each board channel, the firmware calculates NTC resistance from the measured VREF2 and divider voltage in the same auxiliary scan. A 10 kΩ reading at 25 °C corresponds to 0.698 V with VREF2 at 3.00 V. The conversion uses a nominal beta of 3434 K and reports invalid or near-rail readings separately.

### Interpreting thermal transients

In the low-cooling model, a 3 s pulse at 150 A after steady operation at 80 A produced a peak board rise of 46.6 K. The RT101 location reached 38.0 K above ambient. The 8.6 K difference applies to that load and cooling case. It cannot serve as a fixed correction for junction temperature.

RT102 sits beside Q201 and Q202 and reads 50 to 80 °C less than the MOSFETs at 30 A in the board model. See [Rev 42](LBMS_Rev42_Changes.md#p08-current-and-heat).

> Neither board channel opens the main switch. RT101 raises a warning above 90 °C for 3 s and "land now" above 105 °C for 1 s. RT102 above 85 °C opens P08, which closes again below 70 °C. These limits come from a board model, not from a measurement.

## Charging paths and cell balancing

The Tattu charger uses the aircraft power contacts on J35. Both charging paths share the negative return and the six pack shunts. Only the auxiliary input has a dedicated disconnect on the PCB.

| Source and target | J35 contacts | Current control |
|-----------------------|---------------------------|--------------------------------------------------|
| Tattu · 60–80 A | P09–P12 positive, P01–P05 negative | The charger must stop current at the source. This path bypasses Q201, Q202 and F201. |
| Auxiliary · 30 A target, 20 A until measured | P08 positive, P05 common negative | Clearing CHG_EN (GPIO46) opens Q201 and Q202 through U202. The 40 A fuse F201 protects this branch only. |

### Main-terminal charging

At the Tattu target, all seven main MOSFETs must be fully enhanced. Verify gate drive and the voltage drop across the bank before allowing high current. If gate drive falls, charging can continue through the body diodes and generate substantial heat. The charger must stop on loss of gate drive or a charge fault. Key OFF is refused at 5 A or more of charge current, so a bulk charger cannot push its current through the body diodes by a mistake at the key.

CHG_DET_ESP monitors P08 only. TP201 measures net pack current. If the charger supplies 80 A and an aircraft load draws 20 A, the cells receive about 60 A and TP201 reads approximately 1.500 V. Check the charger output independently to confirm termination.

### Auxiliary cutoff

A current-limited CV supply can use P08. The source must limit its own current and should block reverse current. Potential applications include the Project Quiver dock and a regulated generator interface for Project Spearhead.

Q201 and Q202 are 135 V IPT020N13NM6 parts with 2.0 mΩ maximum. With reversed polarity a full pack and a 58.8 V source add up to 117.6 V across one MOSFET. D523, an SMBJ64CA between CHG_IN and BATT−, clamps surges at 103 V. R208 in the P08 divider is a 200 V type. Run P08 at 20 A until Q201, Q202 and F201 were measured. See [Rev 41](LBMS_Rev41_Changes.md#charge-mosfets) and [Rev 42](LBMS_Rev42_Changes.md#r208-voltage-divider-at-p08).

The charge current returns through the main MOSFETs. **P08 connects only while the main switch really conducts:** the latch is on, the gate of Q501 has voltage and at most 4 V stand across the switch. With the main switch off nothing connects. See [Rev 46](LBMS_Rev46_Changes.md#one-rule-for-p08).

| Step on the dock, aircraft off | Behavior |
|-------------------------------|---------------------------------------------------------------------|
| Charger plugged in | It counts as present above 45 V for 0.3 s. A charger above 47.5 V also wakes the ESP32. |
| Output still charged | The firmware waits until the output is nearly empty, about 30 s with running avionics and up to 80 s without a load. |
| Start | Precharge as for a start by key. The source is measured with the output up. A dead source, or one more than 2.5 V below the pack, ends the attempt before the main switch, without a lock. |
| Main switch, then P08 | P08 closes about 0.4 s after the main switch. The aircraft is on and the propulsion is live, with the full pack behind it. |
| Charger unplugged | The main switch stays on. Only the key or the forgotten pack rule switches it off. |

P08 must not close onto an empty output, see [Rev 43](LBMS_Rev43_Changes.md#why-p08-must-not-close-onto-an-empty-output). A failed start on the dock locks the controller and P08 stays open. After a restart of the controller with the main switch off, an attached source is ignored until it was unplugged for 300 ms or the output was started by key. See [Rev 44](LBMS_Rev44_Changes.md#restart-of-the-controller).

While the port is closed, a source has to be at most 3 V below the pack. The firmware opens P08 when the script reports full, too cold or too hot, at 4.25 V per cell, at RT102 above 85 °C, on lost cell data, and for one minute after more than 35 A into the pack for 1 s. The script allows charging from 3 to 42 °C and ends it at 4.21 V per cell. While the pack delivers 2 A or more, cell voltage, cell temperature and sensor faults do not open P08, so a generator stays connected in flight. See [Rev 40](LBMS_Rev40_Changes.md#generator-on-p08).

After an overcurrent trip in flight, a generator that was connected stays connected and supplies the avionics. Its current flows into the pack through the body diodes, about 0.8 W per ampere. P08 opens above 90 °C at RT101, when the output falls more than 4 V below the pack, or at a charge limit. See [Rev 45](LBMS_Rev45_Changes.md#generator-after-a-trip).

### Cell supervision

Monitor all 14 groups during charging. Each enabled 33 Ω branch draws about 127 mA at 4.20 V and dissipates 0.53 W in the resistor. Account for this heat when scheduling balancing.

> Local OFF and the ±254 A trip reset U501. Neither guarantees that charging has stopped. Rev 49 requires external Tattu termination. The Rev 46 firmware supervises P08. The flight controller has to keep the motors disarmed on the dock.

## State interpretation and diagnostics

Start with the command state, then compare it with the electrical measurements. This separates a denied request, a control fault and a power-stage fault that can produce similar symptoms at the aircraft connector.

| Observation | Interpretation and diagnostic check |
|---------------------------------|-------------------------------------------------------------------|
| A tap produces no visible response | Check SW301, +3V3 and the SW701 input on ESP32 GPIO5. A tap shows the state of charge on the LED bar. Without the BMS script there is no state of charge. In deep sleep the first press only wakes the board. |
| A valid sequence leaves the output off | Check IDLE, the start permit and measurement freshness. If the controller was locked, the sequence only cleared the lock. A denied request consumes the gesture. A new request requires a fresh sequence. |
| Key OFF is refused | The pack carries 5 A or more in either direction. Check the pack current and the source on P08. |
| Startup stops in POWER | Compare the converter input and initial switch drop with the cell sum. A partially charged DC link puts the initial drop below the 80% lower limit and the start is refused without a lock. Wait until the output has discharged. |
| Startup stops in RAMP | Compare the 12 V gate rail, Q506 drive and switch drop on a common time base. A short, 6.5 J per resistor or 250 ms without progress lock the controller. |
| Q is high after an ESP32 reboot | The controller resumes RUN from latch feedback. Check the gate rail and switch drop to establish whether the power path is conducting. |
| SWITCH FAULT | Q is high but the switch drop or the Q501 gate voltage does not fit. Check U507, the 12 V gate rail and the drop divider. P08 makes no new connection. |
| Q falls unexpectedly in RUN | The sequencer enters LOCKED. Review TRIP_RAW, POR_SAFE and 3V3_SAFE. The first key sequence clears the lock. |
| OFF cannot be confirmed | Compare GPIO45, LATCH_RST and Q. Confirm the actual gate voltage, terminal voltage and current before interpreting the output state. |
| A charger on P08 does not start the aircraft | Check for a key OFF or a controller restart: unplug the charger for 0.3 s or start by key. A charged output delays the start. A source below the pack voltage stays off. |

### Engineering references

The Control and circuit reference gives pin assignments, state timing and measurement points. The Final engineering report covers the SL_PCB conversion, layout revisions, simulation results and prototype validation plan.

Rev 49 is a bench prototype and has not been built yet. The host tests and the QEMU runs exercise the Rev 46 firmware with simulated inputs. Live acquisition and physical switching tests remain part of system integration. Start with the monitor image, a current-limited supply and P08 open, see the [checks on the first board](LBMS_Rev46_Changes.md#checks-on-the-first-board-in-this-order).


## Battery drain by operating state

The storage switch has the largest effect on parked battery drain. With SW301 in ON, the firmware enters deep sleep after the sleep timeout, 60 s at the earliest, and never with the main switch on. It wakes on the key, on a charger above 47.5 V and every 60 s for 3 s to listen on CAN.

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.545 mA | 13.1 mAh | 392 mAh | 0.67% |
| Deep sleep · with CAN wake every 60 s | 0.919 mA | 22.1 mAh | 662 mAh | 1.13% |
| Light sleep | 0.574 mA | 13.8 mAh | 413 mAh | 0.71% |
| IDLE · MCU awake | 3.89 mA | 93.4 mAh | 2.80 Ah | 4.79% |
| Monitoring + CAN | 8.03 mA | 193 mAh | 5.78 Ah | 9.88% |
| RUN · no external load | 20.6 mA | 495 mAh | 14.84 Ah | 25.36% |

These estimates use 50.4 V, a nominal 58.5 Ah pack and a constant state for 30 days. They include the 0.165 mA of the R195/R196 reference divider added in Rev 40. They exclude cell self-discharge, balancing, external loads and unbudgeted leakage. The second row illustrates sensitivity to leakage. Neither STORAGE row is a measured board current or a shelf-life rating.

### What changes when the controller sleeps

In STORAGE, SW301 removes power from the controller and the button cannot wake it. The LTC6813-1 remains connected to the cells. Its typical sleep current accounts for 4.39 mAh per month. Every additional 10 µA of leakage adds 7.2 mAh per month.

With SW301 in ON, 3V3_SAFE keeps the current amplifier and trip circuit active even during MCU sleep. Deep sleep uses about 0.39 Ah per month in this model. Leaving the controller awake in IDLE raises that to 2.80 Ah.

### Periodic wake and RUN

Three seconds of monitoring with CAN each minute raise the deep-sleep estimate to 0.919 mA on average, or 0.66 Ah per month. In RUN, the gate converters, indicators and gate bias draw current even with the aircraft disconnected. An aircraft left switched on is switched off by the forgotten pack rule 30 minutes after its lowest cell went below 3.10 V, if the pack carries less than 2 A and P08 is open.

> Use the awake estimate until the board demonstrates sleep entry and wake timing on the bench. Measure storage leakage at the cells. TP201 cannot resolve this drain.

The Control and circuit reference, pages 17–18, gives the assumptions and measurement procedure. The project includes an editable [drain calculator](LBMS_Rev49_Drain_Calculator.html).


## Front-panel operation

FP154-D4 carries the 1.54-inch display, SW701 and four yellow-green LEDs on the front. The LED register, display bias circuit and both connectors sit on the rear. The ESP32-S3 on the main PCB controls the panel.

![J704 and J801 use matching pin numbers. Teal arrows show the main board outputs. Orange arrows show return signals.](figures/Panel_link.png)

### Button and wake behavior

The button grounds J801 pin 10 through SW701. The main board pulls this line up to +3V3, so GPIO5 can detect a press even when +3V3_P is off. The key is a wake source of deep sleep. The press that wakes the board does not count as part of the sequence. In STORAGE, SW301 removes the controller supply and a button press has no effect.

### LED bar

A short press generates LS_STATUS. The power manager can then enable +3V3_P. On wake the panel service deselects both SPI devices and latches 0x00. With OE tied low, a brief flash remains possible before this first write. U701 shares the SPI clock and data lines with the display and microSD card. The rising edge on J801 pin 9 transfers the pattern to D705–D708. A tap shows the state of charge for 5 s. The LEDs blink during "land now".

### E-paper display

The Hirose FH12A at J703 connects the 24-contact flex of the bare V2 display to the panel PCB. The ESP32 selects the display on J801 pin 5, controls data mode and reset on J801 pins 6 and 7, and reads BUSY on J801 pin 8. Before rail-off, wait for BUSY to clear, release the SPI bus and stop SD and CAN. The panel service clears the LEDs and drives the panel outputs low before disabling GPIO38. The last image can remain visible after shutdown.

The display redraws on a change of state or alarm, otherwise at most every 5 minutes. The monitor image shows MONITOR BUILD and REV 46 WDT 3/3 in its header.

> A displayed status can be stale. Use live telemetry to establish whether the main output is energized. The front-panel guide shows both board faces and the complete pinout.
