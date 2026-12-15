# BMS operating behavior

## Operating Behavior Overview

The Longshot 14S9P BMS switches the aircraft’s negative return through seven parallel MOSFETs. The ESP32-S3 supervises precharge. Hardware latch U501 sustains the main gate drive. The Tattu charger uses the main power terminals. A separate input allows the BMS to disconnect an auxiliary charging source.

### Front-panel command sequence

Use the same sequence for ON and OFF. Press SW701 for 50–500 ms, release it, then start a second press within 2 s of release. Hold the second press for at least 2 s. Only the start of the second press has to fall within the 2 s window.

![A 250 ms tap and 900 ms pause put the start of the hold at 1.15 s. The command fires once at 3.15 s.](figures/Gesture.png)

### Command selection

| Initial condition | Response |
|-------------------------------|---------------------------------------------------------------------|
| Single tap | The button service posts a status event on release. The main latch retains its state. |
| IDLE with latch low | A complete sequence requests ON. The controller checks the start permit and voltage measurements before enabling precharge. |
| RUN with latch high | A complete sequence requests local OFF. The controller resets U501 and checks the latch feedback. |
| Start or reset in progress | The service discards additional button sequences until the transition ends. |

> Local OFF requires no CAN connection or disarmed indication. A valid sequence in flight can interrupt propulsion.

The Rev. 36 control sequence has passed host tests. Target integration requires live measurements, operating permissions and display updates. See page 7 for charging, page 9 for battery drain and page 10 for panel connections.

## Power domains and startup state

SW301 controls the BMS supply. SW701 requests a change in the main output state. With SW301 in ON, the controller can monitor the pack and process button events while the discharge path remains open.

### From STORAGE to ON

In STORAGE, SW301 disables Q301. As VBAT_SW decays, the controller loses its normal supply and SW701 can no longer wake it. The cell taps and the LTC6813-1 supply remain connected. Local OFF leaves SW301 unchanged. The controller can stay awake in IDLE after shutdown.

In ON, Q301 supplies U301. Its +5 V output feeds separate 3.3 V regulators for the ESP32 and the latch circuitry. This separation allows a controller reset to occur without resetting U501. Both regulators still depend on the same +5 V source.

| Rail | Function during operation |
|--------------------------|--------------------------------------------------------------------------|
| +3V3 | U302 powers the ESP32 and the button input bias. |
| 3V3_SAFE | U508 supplies U501, the interlock, the current comparators and the reset supervisor. |
| +3V3_P and +5V_CAN | The controller switches the panel and peripheral supply separately from the CAN transceiver supply. CAN communication requires both rails. |
| 12V_GATE_V | U504 and U505 supply the precharge and main gate drivers. This rail starts on demand. |

### Reset release and button qualification

U514 holds the latch in reset for approximately 200 ms after 3V3_SAFE recovers. The ESP32 has no direct POR_SAFE input. A start request during that interval can miss the edge required to arm precharge.

The button service samples SW701 every 2 ms and debounces both edges for 25 ms. A button held at boot must first be released. A single long press or two short taps cannot toggle the output.

> Panel power and main output state are independent. The e-paper display can retain an earlier image after its supply is removed.

## Precharge and voltage qualification

Q506 connects the motor controllers’ DC-link capacitors through F501 and the parallel combination of R529 and R530. The two 33 Ω resistors give 16.5 Ω. At 58.8 V with a discharged DC link, the ideal initial current is 3.56 A.

### Voltage criteria for handover

The ESP32 uses the sum of the 14 cell-group voltages as its reference. As the DC link charges, the measured drop from BATT− to PACK− falls. The controller checks that the drop passes through the intermediate range before accepting the final value.

| Stage | Required measurement |
|-----------------------|-----------------------------------------------------------------------------|
| POWER | The input to the gate converters must reach 95–105% of pack voltage. Initial switch drop must be 80–105% of pack voltage. The controller checks these conditions from 20 ms until the 100 ms timeout. |
| RAMP | At least one sample must show a drop of 15–75% of pack voltage. This rejects an abrupt transition to zero without intermediate readings. |
| Final dwell | The drop must stay at or below 3% for at least three fresh samples spanning at least 10 ms. At 58.8 V, the limit is 1.764 V. A higher reading restarts the dwell. |

![Modeled startup with a 58.8 V pack and 4.7 mF DC link. RAMP starts at 20 ms, Q506 begins conducting at 60 ms and the controller issues SET at 344 ms. Time zero is the accepted ON request.](figures/Precharge_plain.png)

### Timing limits

The controller must issue SET before 380 ms and complete the sequence before 420 ms, both measured from RAMP entry. U509 independently limits the precharge window to approximately 524 ms. Converter startup consumes part of this window. A timeout blocks automatic retry.

## Main latch and reset behavior

U501 stores the main ON command in two cross-coupled NOR gates powered by 3V3_SAFE. Its output Q drives the main gate-control path and keeps the gate converters enabled after the ESP32 releases its startup outputs.

### Setting the latch

After the voltage checks pass, the ESP32 pulses GPIO6 for at least 2 ms. U513 accepts a rising edge only while PC_DRIVE is active. U513 asserts MAIN_SET, which sets U501 if LATCH_RST is inactive. A GPIO6 level already high before precharge cannot produce the required edge.

The ESP32 reads Q on GPIO3 during CONFIRM. If Q is still low 25 ms into CONFIRM, the sequencer locks out. On confirmation, it enters RUN and releases the precharge and converter requests. This clears MAIN_SET. With both MAIN_SET and LATCH_RST low, U501 retains its state. Q keeps the gate converters enabled through R313 and Q303. It also drives U507 through Q503.

### Response to a reset or supply interruption

| Event | Latch and output response |
|-------------------------------|---------------------------------------------------------------------|
| ESP32 reset during RUN | With 3V3_SAFE and gate power intact and no reset signal asserted, U501 holds Q high. On reboot, the controller reads Q and resumes RUN without repeating precharge. |
| Local OFF or overcurrent | U515 asserts LATCH_RST. Q goes low, removing the main gate command and the converter hold signal. |
| Loss of 3V3_SAFE | The latch cannot retain a valid state without its supply. U514 holds reset active during recovery. |
| Loss of gate power only | Q can remain high while the main MOSFETs lose drive. Restoring the rail can reconnect a discharged DC link without another precharge cycle. |

### Interpreting latch feedback

A high Q confirms the stored ON command. To assess conduction, correlate Q with the gate voltage, switch drop and pack current under load. GATE_FB samples Q501 only. It cannot establish current sharing across all seven MOSFETs.

## Local shutdown and overcurrent trip

Local OFF and the hardware overcurrent trip both reset U501. The firmware distinguishes a commanded shutdown from an unexpected loss of latch feedback so that a fault cannot initiate an automatic restart.

### Commanded OFF

The ESP32 clears the SET, precharge and converter requests before pulsing GPIO45 for a nominal 20 ms. D205 routes the pulse to TRIP_RAW. U515 resets the main latch, and the interlock withdraws precharge permission.

After the pulse, the service requires Q to remain low for 20 ms continuously. Confirmation must complete before 100 ms from the OFF command. A confirmed normal shutdown returns the controller to IDLE. Missing confirmation leaves it LOCKED. A successful OFF does not clear a pre-existing lockout.

### Independent overcurrent path

Six 0.30 mΩ shunts in parallel give 50 µΩ. With the INA241A3 gain of 50 V/V, I_SENSE changes by 2.5 mV/A around a nominal 1.65 V midpoint. Positive current denotes discharge.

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

Either comparator can assert TRIP_RAW without ESP32 intervention. The input filter has a nominal 2.2 µs time constant. Total interruption time also includes comparator, driver and MOSFET delays. The circuit has no timed 150 A limit or independent main fuse.

> OFF removes the main gate command. The positive terminal stays connected and the DC link can retain charge. Neither charging path relies on U501 for charge termination.

## MOSFET and cell temperature monitoring

The LTC6813-1 reads four external cell probes and two board-mounted NTCs. RT101 monitors the main bank in the common return. RT102 monitors Q201 and Q202, which carry auxiliary charging current only.

![Top copper. RT101 sits between Q504 and Q505. RT102 is adjacent to Q202, with Q201 on the reverse side. The yellow outlines mark the sensor locations.](figures/Sensor_locations.png)

### Acquisition and conversion

| Channel | LTC6813-1 inputs | Bias and filter |
|----------------------------|----------------------------------|--------------------------------------|
| Main bank · RT101 | GPIO4, pin 42 | R191 · 33 kΩ, C191 · 100 nF |
| Auxiliary pair · RT102 | GPIO5, pin 43 | R192 · 33 kΩ, C192 · 100 nF |
| Cell probes T1–T4 | GPIO1, 2, 6 and 7 | 10 kΩ and 1 µF per channel |

For each board channel, the firmware calculates NTC resistance from the measured VREF2 and divider voltage in the same auxiliary scan. A 10 kΩ reading at 25 °C corresponds to 0.698 V with VREF2 at 3.00 V. The conversion uses a nominal beta of 3434 K and reports invalid or near-rail readings separately.

### Interpreting thermal transients

In the low-cooling model, a 3 s pulse at 150 A after steady operation at 80 A produced a peak board rise of 46.6 K. The RT101 location reached 38.0 K above ambient. The 8.6 K difference applies to that load and cooling case. It cannot serve as a fixed correction for junction temperature.

> Both board channels provide telemetry. Rev. 36 applies no automatic thermal shutdown to these readings.

## Charging paths and cell balancing

The Tattu charger uses the aircraft power contacts on J35. Both charging paths share the negative return and the six pack shunts. Only the auxiliary input has a dedicated disconnect on the PCB.

| Source and target | J35 contacts | Current control |
|-----------------------|---------------------------|--------------------------------------------------|
| Tattu · 60–80 A | P09–P12 positive, P01–P05 negative | The charger must stop current at the source. This path bypasses Q201, Q202 and F201. |
| Auxiliary · 30 A | P08 positive, P05 common negative | Clearing CHG_EN opens Q201 and Q202. The 40 A fuse F201 protects this branch only. |

### Main-terminal charging

At the Tattu target, all seven main MOSFETs must be fully enhanced. Verify gate drive and the voltage drop across the bank before allowing high current. If gate drive falls, charging can continue through the body diodes and generate substantial heat. The charger must stop on loss of gate drive or a charge fault.

CHG_DET_ESP monitors P08 only. TP201 measures net pack current. If the charger supplies 80 A and an aircraft load draws 20 A, the cells receive about 60 A and TP201 reads approximately 1.500 V. Check the charger output independently to confirm termination.

### Auxiliary cutoff

A current-limited CV supply can use P08. The application can clear CHG_EN at a cell limit while the main output remains enabled. Potential applications include the Project Quiver dock and a regulated generator interface for Project Spearhead. Each requires a validated cutoff policy.

### Cell supervision

Monitor all 14 groups during charging. Each enabled 33 Ω branch draws about 127 mA at 4.20 V and dissipates 0.53 W in the resistor. Account for this heat when scheduling balancing.

> Local OFF and the ±254 A trip reset U501. Neither guarantees that charging has stopped. Rev. 36 requires external Tattu termination and application-level charge supervision.

## State interpretation and diagnostics

Start with the command state, then compare it with the electrical measurements. This separates a denied request, a control fault and a power-stage fault that can produce similar symptoms at the aircraft connector.

| Observation | Interpretation and diagnostic check |
|---------------------------------|-------------------------------------------------------------------|
| A tap produces no visible response | Check SW301, +3V3 and the SW701 input on ESP32 GPIO5. A tap produces a software event. Panel power and display updates are separate. |
| A valid sequence leaves the output off | Check IDLE, the start permit and measurement freshness. A denied request consumes the gesture. A new request requires a fresh sequence. |
| Startup stops in POWER | Compare the converter input and initial switch drop with the cell sum. A partially charged DC link can put the initial drop below the 80% lower limit. |
| Startup stops in RAMP | Compare the 12 V gate rail, Q506 drive and switch drop on a common time base. Delayed conduction reduces the time available for the final dwell. |
| Q is high after an ESP32 reboot | The controller resumes RUN from latch feedback. Check the gate rail and switch drop to establish whether the power path is conducting. |
| Q falls unexpectedly in RUN | The sequencer enters LOCKED. Review TRIP_RAW, POR_SAFE and 3V3_SAFE before reinitializing the controller. |
| OFF cannot be confirmed | Compare GPIO45, LATCH_RST and Q. Confirm the actual gate voltage, terminal voltage and current before interpreting the output state. |

### Engineering references

The Control and circuit reference gives pin assignments, state timing and measurement points. The Final engineering report covers the SL_PCB conversion, layout revisions, simulation results and prototype validation plan.

Rev. 36 is a bench prototype. The host tests exercise the control logic with simulated inputs. The ESP32 target build, live acquisition and physical switching tests remain part of system integration.


## Battery drain by operating state

The storage switch has the largest effect on parked battery drain. With SW301 in ON, a local OFF command can leave the controller awake in IDLE. Deep sleep requires the application to suspend polling and configure wake sources.

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.523 mA | 12.6 mAh | 377 mAh | 0.64% |
| Light sleep | 0.552 mA | 13.3 mAh | 398 mAh | 0.68% |
| IDLE · MCU awake | 3.87 mA | 92.9 mAh | 2.79 Ah | 4.76% |
| Monitoring + CAN | 8.00 mA | 192 mAh | 5.76 Ah | 9.85% |
| RUN · no external load | 20.6 mA | 494 mAh | 14.82 Ah | 25.33% |

These estimates use 50.4 V, a nominal 58.5 Ah pack and a constant state for 30 days. They exclude cell self-discharge, balancing, external loads and unbudgeted leakage. The second row illustrates sensitivity to leakage. Neither STORAGE row is a measured board current or a shelf-life rating.

### What changes when the controller sleeps

In STORAGE, SW301 removes power from the controller and the button cannot wake it. The LTC6813-1 remains connected to the cells. Its typical sleep current accounts for 4.39 mAh per month. Every additional 10 µA of leakage adds 7.2 mAh per month.

With SW301 in ON, 3V3_SAFE keeps the current amplifier and trip circuit active even during MCU sleep. Deep sleep uses about 0.38 Ah per month in this model. Leaving the controller awake in IDLE raises that to 2.79 Ah.

### Periodic wake and RUN

One second of monitoring with CAN each minute raises the deep-sleep estimate to 0.65 mA on average, or 0.47 Ah per month, before startup overhead. In RUN, the gate converters, indicators and gate bias draw current even with the aircraft disconnected.

> Use the awake estimate until the integrated firmware demonstrates sleep entry and wake timing. Measure storage leakage at the cells. TP201 cannot resolve this drain.

The Control and circuit reference, pages 14–15, gives the assumptions and measurement procedure. The project includes an editable drain calculator.


## Front-panel operation

FP154-D4 carries the 1.54-inch display, SW701 and four yellow-green LEDs on the front. The LED register, display bias circuit and both connectors sit on the rear. The ESP32-S3 on the main PCB controls the panel.

![J704 and J801 use matching pin numbers. Teal arrows show the main board outputs. Orange arrows show return signals.](figures/Panel_link.png)

### Button and wake behavior

The button grounds J801 pin 10 through SW701. The main board pulls this line up to +3V3, so GPIO5 can detect a press even when +3V3_P is off. A sleeping controller needs a configured wake source. In STORAGE, SW301 removes the controller supply and a button press has no effect.

### LED bar

A short press generates LS_STATUS. The power manager can then enable +3V3_P. On wake the panel service deselects both SPI devices and latches 0x00. With OE tied low, a brief flash remains possible before this first write. U701 shares the SPI clock and data lines with the display and microSD card. The rising edge on J801 pin 9 transfers the pattern to D705–D708. The application defines how the four LEDs represent charge and faults.

### E-paper display

The Hirose FH12A at J703 connects the 24-contact flex of the bare V2 display to the panel PCB. The ESP32 selects the display on J801 pin 5, controls data mode and reset on J801 pins 6 and 7, and reads BUSY on J801 pin 8. Before rail-off, wait for BUSY to clear, release the SPI bus and stop SD and CAN. The panel service clears the LEDs and drives the panel outputs low before disabling GPIO38. The last image can remain visible after shutdown.

> A displayed status can be stale. Use live telemetry to establish whether the main output is energized. The front-panel guide shows both board faces and the complete pinout.
