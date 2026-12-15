# Control and circuit reference

## Control sequence and signal paths

SW701 is active low on ESP32 GPIO5. A 50–500 ms press generates LS_STATUS on release. If a second press begins within 2 s and lasts at least 2 s, the service uses U501 feedback to select an ON request from IDLE or a local OFF request with Q high.

![Example timing. The second press begins 900 ms after release of a 250 ms tap. The event occurs at 3.15 s. A sustained input cannot retrigger it.](figures/Gesture.png)

> Local OFF works without a CAN link or a disarmed indication and can interrupt propulsion in flight. The gesture is implemented in the Rev. 36 ESP32 service and tested on the host. Target integration and physical timing verification remain open.

### Command, response and verification

| Event | Electrical response | Decision or evidence still needed |
|----------------------|--------------------------------------|----------------------------------------|
| Press or release | SW701 changes the logic level on ESP32 GPIO5. | 25 ms debounce. Confirm contact timing and wake behavior. |
| Accept a start | GPIO18 enables supply to two gate converters. | Fresh cell sum, valid samples, permission and a new request. |
| Begin precharge | GPIO7 opens a timed logic window. U506 can drive Q506 once power is available. | A falling switch voltage must show genuine progress. |
| Request main ON | GPIO6 clocks U513 inside the active window. U501 stores the command. | Confirm GPIO3, then compare gate and power measurements. |
| Remain ON | U501 holds gate power and commands U507 after the MCU releases its start outputs. | Healthy supplies, gate drive and a conducting external circuit. |
| Request OFF or trip | GPIO45 or a comparator raises TRIP_RAW. U515 resets the latch. | Verify actual gate discharge, current decay and terminal voltage. |

### Signal conventions

Pages 2–3 cover power and human inputs. Pages 4–6 follow the start sequence and a reproducible timing example. Pages 7–8 trace main conduction, shutdown and failure cases. Pages 9–11 cover charging, supervision and bench observations. Page 12 covers the board sensors. Pages 13–15 cover Tattu sensing and battery drain. Page 16 maps the front-panel cable.

The net names follow the KiCad projects. “Q” in the timing discussion means MOSFET_CONTROL_SIGNAL at U501 pin 3. “Drop” means the voltage from BATT− to PACK−. All times are design or model values unless specifically identified as a software rule.

## Storage, power-up and the reference rails

The board switches the negative output. PAD2 is the cell-stack positive terminal, BATT+. Six shunts connect it to BATT+_S on J35. PAD1 is cell-stack negative, PACK−. The load returns to BATT−. A switch between BATT− and PACK− completes the discharge circuit.

### SW301 in STORAGE

SW301 opens the control path for Q301. As VBAT_SW decays, the normal supply chain loses power. The ESP32 cannot wake from SW701 once +3V3 is gone. U101 still has a cell-derived supply path. Cell taps, passive paths and stored energy remain relevant. Determine storage drain on the assembled board.

### SW301 in ON

Q301 makes VBAT_SW available. U301 starts if its input satisfies the enable network. Its calculated nominal rising and falling thresholds are 36.75 V and 34.30 V. These thresholds describe the converter. The supervisor must separately evaluate every cell.

| Rail | Source | What depends on it |
|---------------------|------------------------------|-------------------------------------------------|
| +5V | U301, LM5164 | Both logic LDOs, optocoupler input circuits and the CAN power switch. |
| +3V3 | U302 | ESP32, main-board button bias and the input to U304. |
| 3V3_SAFE | U508 | Latch, interlock, reset supervisor and current trip circuitry. Shares the upstream +5V supply. |
| +3V3_P | U304 via GPIO38 | Panel, SD and CAN logic. May be disabled while the MCU remains powered. |
| +5V_CAN | U303 via GPIO15 | U604 transceiver supply. Both CAN rails must be ready for communication. |
| 12V_GATE_V | U504 and U505 | U506 and U507 output stages, referenced to PACK−. Enabled separately. |

### Reset at power-up

U514 monitors 3V3_SAFE. Its active-high POR_SAFE holds U515’s reset output high during startup, with a nominal release delay of 200 ms after recovery. U510 holds TRIP_OK low during reset. A start attempted too early can miss the arming edge. The sequencer has no dedicated POR_SAFE input or built-in wait for that delay.

NT201 joins GND to PACK− at one point. JP402 links the CAN-side reference GND_CD to BATT−. External grounded instruments can bridge the switched return. Review all grounds, including USB, before attaching equipment.

## Push button, display and wake events

See page 16 for the cable pinout. SW701 connects BTN_RAW on J801 pin 10 to GND on pin 2. The cable routes the same pins to J704. On the main board R701 pulls the line up to +3V3 through 100 kΩ. R702 feeds GPIO5 through 1 kΩ and C702 filters BTN_WAKE to GND. The panel also has a C702, a separate 10 µF supply capacitor.

| User action | Signal at the controller | Consequence in this release |
|----------------------|------------------------------------|------------------------------------------|
| First tap | GPIO5 goes low for 50–500 ms. | On release the app emits LS_STATUS and opens a 2 s second-press window. |
| Second press | Start by the window deadline. | Hold for 2 s from the sampled edge. Command fires while held. Release before another gesture. |
| Incomplete sequence | Tap alone, long alone, quick double tap or early release. | No power change. Start again with a fresh tap. |
| ON accepted | Q low, IDLE, valid inputs and permit. | The service maintains a request through precharge even after release. Denied starts cannot retry automatically. |
| OFF accepted | Q high, no startup in progress. | Clear all three start outputs. Pulse GPIO45 and confirm Q low. No flight-state check. |
| Boot or restart | Key may already be held. | Wait for a stable release and a new gesture. A held key cannot toggle the latch at startup. |
| SW301 in storage | Button closes a passive contact. | With the MCU unpowered, pressing cannot energize Q301. |

### Panel power and display state

GPIO38 enables +3V3_P on J704 pin 1. Pins 3 and 4 carry the shared SPI clock and MOSI. Pins 5 through 8 carry display select, data/command, reset and busy on GPIO11 through GPIO14. The 1.54-inch V2 display has 200 × 200 pixels. A retained image can outlast the event or power state that produced it.

U701 shifts SPI data on clock edges. A rising LED_LATCH edge on pin 9, GPIO21, transfers the stored byte to the outputs. Bits 7 through 4 drive D705 through D708 via 1 kΩ resistors. Other SPI traffic can change the shift register. Load the intended byte immediately before the latch edge. No LED code table is implemented here.

### Debounce and cancellation

R702 and the input capacitor give approximately 0.1 ms discharge and 10.1 ms recharge time constants. The app qualifies both edges for 25 ms and uses their first stable samples for timing. The 2 ms timer samples GPIO5. A gap over 10 ms or a latch transition cancels an incomplete gesture. The status event needs a display consumer.

### Separate controls

SW401 resets the ESP32 and SW402 selects boot mode. CHG_DET_ESP on GPIO4 can serve as a wake source for P08 if configured. Tattu charging on the main terminals bypasses this detector. CAN reception requires both transceiver rails.

## Starting the gate supplies

The Rev. 36 service reads GPIO3 and GPIO5 and calls ls_step. It supplies pc_step with calibrated ADC readings, an independent 14-cell voltage sum, a validity flag, permission and a maintained request. The target supplies a fresh snapshot through the input callback.

### Boot and start qualification

If Q is high at boot, the sequencer enters RUN even with invalid ADC data. This avoids starting another precharge cycle on a commanded-on pack. With Q low it enters IDLE. It must observe request low before accepting a new high with valid and permit true. An invalid start consumes the gesture.

On acceptance GPIO18 drives R312 and Q303. Q303 pulls down the control of Q302, connecting VBAT_SW to VBAT_GATE. U504 and U505 each feed a 33 µH inductor. D518 and D515 combine the two outputs onto 12V_GATE_V. The branch indicators LED501 and LED502 provide a visual clue only.

| Reading | Circuit | Meaning in POWER |
|---------------------|----------------------------|---------------------------------------------------|
| Pack voltage | Sum from U101 | 35.0–59.5 V during the active checks. This is a plausibility interval. |
| GPIO2 | R546–R548, 33:1 | HV_BUS_SENSE samples VBAT_GATE. Required range is 95–105% of the pack before RAMP. |
| GPIO1 | R543–R545, 33:1 | PRECHARGE_SENSE samples the off-state switch drop. It must initially be 80–105% of the pack. |
| Time | Monotonic clock | POWER can advance at age 20 ms or later. Age 100 ms locks first, even if voltage now looks correct. |

### Why supply timing matters

The MCU sees the input to the gate converters. It has no direct measurement of their combined output at this step. In the 45 supply scenarios, the modeled output was only 4.00–6.72 V at 20 ms. A precharge request can precede usable gate drive. The firmware timer continues to run throughout that delay.

> Capture VBAT_GATE, 12V_GATE_V, GPIO7 and Q506 gate-to-source voltage on the same time base. A plausible GPIO2 reading alone cannot establish the start of conduction.

## Precharge and the hardware window

Q506 provides a temporary path around the seven main MOSFETs. With an initially discharged load capacitor, BATT− can sit near pack positive. As the capacitor charges, BATT− approaches PACK−. A successful precharge therefore produces a falling ADC reading on GPIO1.

### How the logic permits current

| Stage | Signal path |
|----------------------------|------------------------------------------------------------------------|
| Window | GPIO7 rises. U509, an LTC6993-1, produces PC_WINDOW for about 524 ms nominal. A sustained high level cannot extend that pulse. |
| Arm | U511 combines GPIO7 and TRIP_OK into PC_RELEASE. With clear released, U512 clocks a high D input on the rising window edge. |
| Drive | U511 combines PC_ARMED and PC_WINDOW into PC_DRIVE. R511 routes it to Q502. Q502 sinks input current through U506 and R515 from +5V. |
| Conduct | With 12V_GATE_V available, U506 drives Q506 through R524, 20 Ω. Current returns from BATT− via R529 and R530 in parallel, F501 and Q506 to PACK−. |
| Cancel | A trip or GPIO7 low clears U512. Returning high during the same window cannot rearm it without a new clock edge. Window expiry also removes PC_DRIVE. |

### What software must observe

The nominal parallel resistance is 16.5 Ω. With 58.8 V initially across the branch, the ideal initial current is 3.56 A ignoring other resistance. Instantaneous resistor power is about 105 W each. For an ideal 4.7 mF capacitor the energy dissipated in the series path over a complete charge is about 8.13 J. Pulse ratings and repeat intervals require separate validation.

In RAMP, pack voltage must remain within ±5% of its entry value. The supply check continues. At least one sample must fall between 15% and 75% of pack voltage. Then the drop must remain at or below 3% for at least three advancing samples spanning at least 10 ms. An above-limit sample restarts the final dwell.

> At 58.8 V the final limit is 1.764 V, about 53.45 mV at GPIO1. A sudden zero without intermediate progress cannot qualify. Hardware checks the time window and sequence. Firmware alone checks this voltage history.

## Worked start from request to RUN

This example calls the supplied pc_step every millisecond. Time zero is the accepted software request, independent of any button press. The model uses 58.8 V, a 4.7 mF capacitor, 16.5702 Ω total series resistance and an imposed 60 ms delay to conduction.

![Model trace from simulation/supply/example.csv. The upper trace shows voltage across the open main switch. The lower traces show logic levels.](figures/Startup.png)

| Time | Recorded event |
|----------------------|------------------------------------------------------------------------------|
| 0–19 ms | POWER asserts GPIO18. The simulated converter input becomes valid at 2 ms. |
| 20 ms | RAMP asserts GPIO7. The software time budget begins. The capacitor has yet to charge. |
| 60 / 83 ms | The RC model starts conducting at 60 ms. At 83 ms the drop is 43.76 V, inside the intermediate band. |
| 334 ms | First sample below 1.764 V. The drop is 1.744 V and the dwell starts. |
| 344–345 ms | At 344 ms the drop is 1.533 V. GPIO6 goes high for two ticks. The mock returns Q high from 345 ms. |
| 346 / 347 ms | CONFIRM lowers GPIO6. RUN then releases GPIO7 and GPIO18. U501 would now hold the command. |

The calculated time constant is 77.88 ms. The harness keeps the RC equation running through confirmation. Its final 1.475 V value is a model artifact after SET. The harness models neither the main-switch voltage collapse nor the inrush at handover.

## Main MOSFET engagement and hold

R552 and R553 pull GPIO7 and GPIO6 down when undriven. U513 holds MAIN_SET low while PC_DRIVE is low. Once PC_DRIVE rises, U513 requires a fresh rising edge on GPIO6. A high level left over from an earlier state does not create that edge.

### Handover in four steps

| Step | What changes on the PCB |
|--------------------------|--------------------------------------------------------------------------|
| 1 · Capture | GPIO6 rises. U513 clocks a logic one onto MAIN_SET. Lowering GPIO6 after the pulse leaves MAIN_SET asserted until PC_DRIVE falls. |
| 2 · Store | With reset inactive, U501’s two cross-coupled NOR gates store Q high. R403 routes this state to ESP32 GPIO3. R313 keeps Q303 biased, so the converters can remain powered after GPIO18 goes low. |
| 3 · Drive | Q drives Q503 through R513. R516 feeds the input of U507 from +5V. Its output uses 12V_GATE_V to energize SWITCHED_GATE_V. LED503 observes this common drive node. |
| 4 · Conduct | Each gate has its own 470 Ω resistor and 10 kΩ pull-down. Q501, Q504, Q505 and Q507–Q510 connect BATT− to PACK− in parallel. Differences in gate delay and copper resistance can skew current sharing. |

The seven-device path bypasses the precharge resistors. GPIO7 can now go low, removing Q506 drive and clearing U513. With MAIN_SET and LATCH_RST both low, U501 retains its previous state. A brief overlap of the two commands is intentional. The software does not measure overlap current.

### Latch, gate and conduction measurements

| Observation | Interpretation |
|--------------------------------|--------------------------------------------------------------------|
| Q high on ESP32 GPIO3 | The latch commands ON. It can remain high through loss of the driver rail. |
| LED503 or U507 pin 5 high | The common drive node has voltage. Individual gate resistors and devices are downstream. |
| GATE_FB on U101 GPIO3 | One filtered estimate of G501 after R510. U101 and the ESP32 use different GPIO3 pins. |
| Switch drop and current | Compare both under a defined external condition. A charged capacitor alone can also produce a low drop. |

> RUN holds all three sequencer outputs low. Releasing the button, dropping the start request or losing a valid sample in RUN does not command OFF.

## Shutdown, trips and restart behavior

The explicit software OFF path is GPIO45 through D205 to TRIP_RAW. R218 biases the input low. The button service asserts GPIO45 for a nominal 20 ms after clearing GPIO6, GPIO7 and GPIO18. It requires 20 ms of continuous low feedback after the pulse, within 100 ms of the command. Confirmed normal OFF returns to IDLE. Missing confirmation, a missed timing deadline or prior lockout leaves the core LOCKED. A second intentional OFF is possible with Q high. A stalled controller can extend the physical pulse.

### Hardware response

R214 and C204 filter I_SENSE with a nominal 2.2 µs time constant. R215–R217 set the comparator references near 1.015 V and 2.285 V. Either U203 output can raise TRIP_RAW through D203 or D204. These thresholds correspond to about ±254 A at nominal gain. Filter time alone gives no bound on total interruption time.

U515 combines TRIP_RAW and POR_SAFE. Reset drives U501 Q low and U510 drives TRIP_OK low, cancelling the precharge permission. The main driver loses its input and R313 stops sustaining gate power. GPIO18 may still supply the converters until firmware releases it. Switching energy, parasitics and gate discharge determine the actual cutoff transient.

| Disturbance | Expected response and remaining uncertainty |
|--------------------------------|--------------------------------------------------------------------|
| ESP32 restarts with Q high | A stable 3V3_SAFE and no OFF or trip allow hold. BOOT adopts RUN. Verify reset-pin transients and GPIO45 behavior on hardware. |
| ESP32 restarts with Q low | BOOT enters IDLE. A request held high across reboot cannot start a new cycle until a low request has been observed. |
| MCU stalls during RAMP | U509 ends the hardware window even if GPIO7 stays high. If Q already set, ending the window will leave Q stored. |
| 3V3_SAFE falls | U514 can reset Q. A loss of the shared +5V supply also affects both logic regulators and optocoupler inputs. |
| Only gate power falls | Q can stay high while conduction stops. Gate power recovery can reconnect a discharged load without a fresh precharge. |
| Trip while in RUN | Uncommanded loss of Q locks the sequencer. No automatic retry. Intentional OFF has a separate confirmation path. |
| SET and reset overlap | Both NOR outputs can be low. The digital truth table flags this condition. Edge order and recovery require bench observation. |

> OFF is a command. BATT+ remains connected through the shunts. A body diode, a failed switch, stored charge or external wiring can preserve a current path. There is no independent main fuse or timed 150 A cutoff.

## Charging interfaces and telemetry

Both charging paths converge at BATT+_S and pass through RS201–RS206 to BATT+. TP201 shows net pack current. Current supplied directly to a load at J35 bypasses the shunts.

### Tattu charger on the main terminals

The Tattu target is 60–80 A through BATT+_S on P09–P12 and BATT− on P01–P05. See page 13 for expected readings. This bypasses Q201, Q202 and F201. The charger must terminate current at the source. CHG_EN has no control over this connection, and CHG_DET_ESP cannot establish charger presence here.

### Switched auxiliary input

P08 feeds CHG_IN with a 30 A design target. P05 shares BATT−. R208 and R209 divide the P08 voltage by 21. C203 filters the signal and D201 clamps it. At 58.8 V relative to board ground, TP202 and ESP32 GPIO4 read approximately 2.80 V. CHG_IN can remain live after cutoff.

ESP32 GPIO46 drives U202 via R206. R207 pulls CHG_EN low when undriven. U202 biases the common gate of the back-to-back pair. Current flows through Q202, Q201 and F201 to BATT+_S. Clearing CHG_EN disconnects P08 independently of U501. F201 covers this branch only.

On both paths, the main MOSFET body diodes can pass current from PACK− to BATT− when gate drive is absent. A reset of U501 alone cannot establish charge interruption. Verify the main gate state, return-path drop and temperature during charging.

### Measurement channels

| Channel | Path and operating meaning |
|---------------------------|-------------------------------------------------------------------------|
| Pack current | Six 0.30 mΩ shunts give 50 µΩ ideally. U201 has 50 V/V gain. With 3V3_SAFE at 3.30 V, I_SENSE is about 1.65 V plus 2.5 mV/A, positive for discharge. Expect 1.850 V at +80 A and 1.450 V at −80 A. |
| Current readout | TP201 exposes I_SENSE. R554 feeds ESP32 GPIO8. R175 and C175 filter the separate U101 GPIO8 input. Q203 and Q204 gate the sense inputs. |
| Cells and NTCs | U101 reads 14 differences. C15–C18 share C14. Four external NTC channels use VREF2, 10 kΩ pull-ups and 1 µF filters on GPIO1, 2, 6 and 7 of U101. |
| Board temperatures | GPIO4 reads RT101 by Q504/Q505. GPIO5 reads RT102 by Q201/Q202. Each uses 33 kΩ to VREF2 and 100 nF to GND. See page 12. |
| Balancing | For group 1, S1 low drives Q111 via R131. R151 dissipates about 0.535 W at an ideal 4.2 V, about 127 mA in that resistor. D111 and R177 indicate activity. Repeat for the other groups. |

An application must schedule conversions, validate open wires, manage temperatures and balancing duty, enforce charge limits and publish status. The host tests do not exercise those policies.

## Control limits and bench observations

Use this page to interpret a trace alongside the code. Commands are the values returned by pc_step in GPIO18 / GPIO7 / GPIO6 order. The ESP32 wrapper then applies them to hardware.

| State | Outputs | Transition or failure condition |
|---------------------|------------------|-------------------------------------------------------------|
| BOOT / IDLE | 0 / 0 / 0 | Adopt an existing Q or wait for a fresh authorized request. |
| POWER | 1 / 0 / 0 | Accept a plausible start at 20 to less than 100 ms. |
| RAMP | 1 / 1 / 0 | Require intermediate progress and final dwell. No new SET at elapsed time ≥380 ms from RAMP entry. |
| SET_PULSE | 1 / 1 / 1 | Hold for at least 2 ms. Excess drop or invalid input locks. |
| CONFIRM | 1 / 1 / 0 | Accept Q high. Otherwise lock at age ≥25 ms. The overall 420 ms check takes priority. |
| RUN | 0 / 0 / 0 | Q sustains the hardware. Observed loss of Q enters LOCKED. |
| LOCKED | 0 / 0 / 0 | No auto-retry. Inspect Q, physical gates and fault cause before supervisor reinitialization. |

### Timing and data quality

During POWER through CONFIRM, call every 1–5 ms with fresh data. A gap over 10 ms, invalid sample, lost permission or lost request locks the core. Unexpected Q high in POWER or RAMP also locks it. The wrapper accepts 0–1950 mV per ADC pin. The core rejects scaled gate-input or drop readings above 63 V. A GPIO write error triggers best-effort clearing and LOCKED.

The first active tick at or beyond 420 ms from RAMP entry cancels the software commands. The previously discussed five-second timeout is absent. Elapsed time in software cannot force a stopped task to run. The separate U509 window does not validate the ADC or prevent an erroneous SET inside a valid window.

### Reading G501

R555 and R556 feed R557 in parallel with R558. C542 forms a nominal 1.88 ms filter. The monitor multiplies the U101 auxiliary reading by five and rejects stale data or a conversion starting less than 20 ms after the last observed latch change. Provisional low is ≤1 V and high is 10–13 V. Other values are out of band. A contradictory valid band reports disagreement. The estimate is relative to U101 V− and covers only one gate.

See the following page for capture points and source files.

## Trace checklist and source map

The signal names below distinguish a command from a physical effect. Use the connector pin numbers and net assignments in the supplied schematics. A PCB coordinate by itself does not identify a safe probe reference.

| Question | Capture and interpretation |
|---------------------------|-------------------------------------------------------------------------|
| Did the button register? | Compare J704.10 with BTN_WAKE at R702.1, +3V3 at TP302 and the wake reason. Log both edges and contact bounce. |
| Is the reset path clear? | Compare TP301 (+5V), U514.3 (3V3_SAFE), U514.2 (POR_SAFE), U515.4 (LATCH_RST) and U510.4 (TRIP_OK). |
| Did the gate rail start? | Compare GPIO18, VBAT_GATE and C539.1 (12V_GATE_V). Identify the first actual Q506 gate rise relative to PC_WINDOW. |
| Did precharge progress? | Compare GPIO1, GPIO2, U101 cell sum and differential switch drop against a shared time base. Record intermediate and final dwell samples. |
| Was SET accepted? | TP406 is GPIO6. Compare it with U513.5 (MAIN_SET), U501.3 (Q), U507.5 and local gate-to-source traces across several devices. |
| Did OFF work? | Compare D205.2, U515.1 and U515.4 against Q, current and switch drop. Check for residual or returning gate drive. |
| Which path is active? | For Tattu, compare source current with the shunt reading at TP201 and the load current. For P08, also check TP202, GPIO46 and the Q201/Q202 gate-to-source voltage. Verify cutoff at the source. |

### Evidence in the repository

The projects export to LBMS_PCB_Rev36.pdf and LBMS_FP_Schematic.pdf. Use docs/Test_points.csv for dedicated pads and analysis/reset_gate/pads.csv for component pins. Bench_log.csv in that directory is an empty recording form. The release includes no measured switching traces.

See firmware/button_app.h, precharge.h, longshot_button/longshot_button.c, mosfet_ntc.h and gate_monitor.h. The timing figure comes from simulation/supply/fwtest.c and example.csv. The archived base patch predates the interlock. Its command examples do not define current behavior.

### Component references

[Analog Devices · LTC6993 series, trigger modes and pulse width](https://www.analog.com/media/en/technical-documentation/data-sheets/LTC6993-6993-1-6993-2-6993-3-6993-4.pdf)

[Texas Instruments · SN74LVC1G97 configurable gate](https://www.ti.com/lit/ds/symlink/sn74lvc1g97.pdf)

[Texas Instruments · SN74LVC1G74 flip-flop](https://www.ti.com/product/SN74LVC1G74)

[Texas Instruments · TLV810E supervisor](https://www.ti.com/product/TLV810E)

## MOSFET temperature channels

Two 10 kΩ Murata NCU15XH103F6SRC thermistors measure local PCB temperature. The existing external cell probes remain on U101 GPIO1, GPIO2, GPIO6 and GPIO7. GPIO3 monitors one gate, GPIO8 measures current and GPIO9 remains free.

![Top copper and pads from the Rev. 36 layout. RT101 lies between Q504 and Q505. Q201 is directly behind Q202 on the opposite side.](figures/Sensor_locations.png)

| Sensor and location | LTC6813 input | Bias and filter | AUX register |
|-------------------------------|--------------------|--------------------------|------------------|
| RT101 · main switch bank | GPIO4 · pin 42 | R191 and C191 | G4V |
| RT102 · auxiliary MOSFETs | GPIO5 · pin 43 | R192 and C192 | G5V |

### Measurement and calibration

Each 33 kΩ pull-up feeds an NTC to logic GND. The 100 nF capacitor sits near U101. At 25 °C and 3 V reference, expect 0.698 V and 69.8 µA per branch. Both channels together add about 140 µA at 25 °C to VREF2. Verify combined loading with all four external NTCs across temperature. The datasheet’s 5 kΩ test load draws 600 µA at 3 V. All six nominal dividers together draw about 740 µA at 25 °C.

Release the GPIO4/5 pull-downs, leave the secondary serial port idle and read G4V, G5V and VREF2 from RDAUXB after a valid conversion. Allow for reference startup plus at least five nominal RC time constants, up to 16.5 ms for these two filters. Validate actual settling and conversion error. Use R = 33,000 × Vgpio / (Vref2 − Vgpio). The C helper uses typical B25/85 of 3434 K for an estimate. Reject stale, invalid and rail readings.

> At steady 80 A followed by 150 A for 3 s, the low-cooling model gives 38.0 K rise at RT101 and 46.6 K at the board hotspot. Sensor lag and junction temperature remain unknown. Calibrate both channels against independent probes. No automatic trip uses these readings.

[Analog Devices · LTC6813-1, auxiliary conversion and Figure 49](https://www.analog.com/media/en/technical-documentation/data-sheets/ltc6813-1.pdf)

[Murata · NCU15 S series specifications and land pattern](https://www.murata.com/-/media/webrenewal/products/thermistor/ntc/ncu/ncu15-s.ashx?cvid=20240402040000000000&la=en)

## Tattu charging and current sensing

The Rev. 36 analog front end covers the 60–80 A charging target without a gain change. Both J35 charging routes cross RS201–RS206. With 3V3_SAFE at 3.30 V, the nominal transfer function is V(TP201) = 1.650 V + I(pack) × 2.5 mV/A. Charge current has a negative sign.

| Net pack current | Shunt voltage | TP201 | Ideal bank loss | A per cell | C-rate |
|---------------------|------------------|---------------|------------------|---------------|-------------|
| −60 A | −3.00 mV | 1.500 V | 0.180 W | 6.67 | 1.03 C |
| −70 A | −3.50 mV | 1.475 V | 0.245 W | 7.78 | 1.20 C |
| −80 A | −4.00 mV | 1.450 V | 0.320 W | 8.89 | 1.37 C |

The per-cell figures assume equal sharing across nine parallel cells at 6.5 Ah each. BAK specifies 3.175 A standard and 12.7 A maximum charge per N21700CX-65E. The 0–45 °C charging range requires a temperature-dependent current profile. Confirm the profile and worst-case sharing before authorizing a pack limit.

### Signal range and calibration

U201 has 50 V/V gain and a −5 V to 110 V operating common-mode range. At −80 A the output is 435 mV above the lower U203 trip point. The LTC6813-1 GPIO8 range covers the signal. Configure ESP32-S3 GPIO8 attenuation for the full 1.015–2.285 V window and calibrate both channels against TP201. A 1 mV offset represents 0.4 A.

### Shunt heating and main-path checks

The nominal 80 A discharge model gives 0.321 W across the bank. RS206 carries 14.39 A and dissipates 62 mW, the highest of the six 5 W parts. Reversing the same current in a fixed-resistance model preserves I²R loss. This inference requires the same contacts and fully enhanced MOSFETs. Check the actual charger harness, contact temperatures and return drop.

> The Tattu source must terminate charging on a cell limit, fault or loss of gate drive. Verify source current independently. CHG_EN controls P08 only.

[BAK · N21700CX-65E, A/00, printed pages 4–5](https://www.akkuparts24.de/mediafiles/Datenblaetter/BAK/bak%2065e%20datasheet.pdf#page=7)

[Texas Instruments · INA241A3 gain, input range and operating current](https://www.ti.com/lit/ds/symlink/ina241a.pdf)

[Texas Instruments · SLUA952, disabled MOSFET body-diode conduction](https://www.ti.com/lit/an/slua952/slua952.pdf)

## Pack current by power domain

Use pack-side current to compare states. The budget assumes 50.4 V, room temperature, no external connections and no balancing. It treats each buck stage as 75% efficient for incremental load and adds its idle draw separately. These are engineering scenarios pending bench measurements.

| Contribution | Model input and basis |
|-------------------------|---------------------------------------------------------------------------|
| U101 in STORAGE | Use 6.1 µA typical with VREG off and the monitor in SLEEP. Add board leakage separately. D520, Q301, the sense switches, cell circuits and surface leakage remain relevant. |
| SW301 in ON | Direct pack bias is about 137 µA before U101. This includes 8 µA through R309, 10 µA through R301/R302, 38 µA through R211, 70 µA at the two U201 inputs and 10.5 µA for U301. Clamp estimates use 12 V. |
| Base +5 V load | Allow 2.85 mA, including U201 at 2.5 mA through U508. The remaining 0.35 mA covers comparators, timer, feedback, bias, LDOs and logic. The LDO input current follows the 3.3 V load. |
| ESP32-S3 | Assume 20 µA for a sleeping module, 240 µA for light sleep or 25 mA awake with radios off. The chip alone draws about 7–8 µA in deep sleep. Flash, PSRAM and GPIO configuration affect the module total. |
| U101 awake | Use 49 µA in standby. Monitoring assumes 99% standby and 1% conversion at 15.95 mA plus 0.74 mA for probes during conversion. This gives 0.215 mA average directly from the stack. |
| Monitoring + CAN | Add 30 mA on +5 V for a mostly recessive ADM3053 and logic. Active traffic, SD writes, display updates, radio and interface wake transients are outside this example. |
| RUN increment | Add 14 mA on +5 V for the optocoupler and control, 30 mA on 12 V for indicators, drivers and gate bias, and 1.20 mA at the stack for converter idle current and divider paths. |

### Deep-sleep calculation

The pack supplies 0.137 mA of bias and 0.0061 mA to U101. The +5 V load adds 5 × (2.85 + 0.020) / (50.4 × 0.75) = 0.380 mA. The sum is 0.523 mA. Varying the assumed conversion efficiency from 60% to 90% changes the result from 0.62 to 0.46 mA.

> A button OFF command leaves SW301 in its existing position. The Rev. 36 button service has no automatic deep-sleep transition. Treat IDLE as awake until verified.

## Standby drain and bench verification

| State or calculation | Pack current | Per day | Per 30 days | % of 58.5 Ah |
|-------------------------------|------------------|----------------|------------------|-----------------|
| STORAGE · U101 alone | 6.1 µA | 0.146 mAh | 4.39 mAh | 0.0075% |
| STORAGE · example with 50 µA leakage | 56.1 µA | 1.35 mAh | 40.4 mAh | 0.069% |
| Deep sleep | 0.523 mA | 12.6 mAh | 377 mAh | 0.64% |
| Light sleep | 0.552 mA | 13.3 mAh | 398 mAh | 0.68% |
| IDLE · MCU awake | 3.87 mA | 92.9 mAh | 2.79 Ah | 4.76% |
| Monitoring + CAN | 8.00 mA | 192 mAh | 5.76 Ah | 9.85% |
| RUN · no external load | 20.6 mA | 494 mAh | 14.82 Ah | 25.33% |

Thirty-day drain in mAh equals average pack current in mA × 720 h. Divide by 585 mAh for the percentage of nominal capacity. Values use unrounded currents. Cell self-discharge and aging require separate data. The 50 µA leakage case is a sensitivity example.

### How to validate each state

Measure the BMS supply at the cell side with an isolated, current-limited test setup. Include the cell-derived U101 supply and any tap currents. A meter at J35 or TP201 misses internal loads. A 0.523 mA current would produce only 1.31 µV at TP201 even if it all crossed the shunts.

For STORAGE, disconnect the charger, aircraft and USB. Confirm that VBAT_SW has decayed and U101 has entered SLEEP. Record current against stack voltage and temperature. For powered states log the actual rails, latch, MCU mode and CAN duty cycle. Integrate several complete wake periods including startup. Keep high-current tests separate from the low-current setup.

For a periodic wake, multiply each state current by its fraction of the interval and add the results. At 59 seconds asleep and 1 second monitoring with CAN, the model gives 0.648 mA before transitions. Replace modeled currents in the calculator with measured averages.

### Component data for the estimates

[Analog Devices · LTC6813-1, Table 1, core supply current](https://www.analog.com/media/en/technical-documentation/data-sheets/ltc6813-1.pdf#page=20)

[Espressif · ESP32-S3, Tables 5-9 and 5-10, CPU and sleep modes](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf#page=67)

[Analog Devices · ADM3053, recessive and active bus loads](https://www.analog.com/media/en/technical-documentation/data-sheets/adm3053.pdf#page=3)

[Texas Instruments · LM5164 no-load current](https://www.ti.com/lit/ds/symlink/lm5164.pdf)

[Monolithic Power Systems · MP9486, quiescent current](https://www.monolithicpower.com/en/documentview/productdocument/index/version/2/document_type/Datasheet/lang/en/sku/MP9486/)

## Front-panel cable pinout

The 10-position JST GH harness runs from J704 on the main PCB to J801 on the front panel. Wire pin 1 to pin 1 through pin 10 to pin 10. Identify pin 1 on each housing before checking continuity. Connector mounting pads 11 and 12 are outside the cable.

| Pin | Signal | Main board | Front panel |
|---------|--------------------|-------------------------------|----------------------------------------|
| 1 | +3V3_P | U304, GPIO38 enable | Switched supply to U701 and display |
| 2 | GND | Logic ground | Supply and button return |
| 3 | SPI_SCK | GPIO9 output | U701.11 and J703.13 |
| 4 | SPI_MOSI | GPIO10 output | U701.14 and J703.14 |
| 5 | EPD_CS | GPIO11 output | Display select, J703.12 |
| 6 | EPD_DC | GPIO12 output | Data or command, J703.11 |
| 7 | EPD_RST | GPIO13 output | Display reset, J703.10 |
| 8 | EPD_BUSY | GPIO14 input | Busy feedback from J703.9 |
| 9 | LED_LATCH | GPIO21 output | U701.12 latches outputs on a rising edge |
| 10 | BTN_RAW | R702 to GPIO5 | SW701 closes to pin 2 on press |

### LED and display control

U701 is a 74HC595 with OE tied low. Its outputs are undefined until the first write. Outputs Q7, Q6, Q5 and Q4 drive D705, D706, D707 and D708 through individual 1 kΩ resistors. To update the bar, deselect the display and SD card, shift the intended byte and pulse LED_LATCH before any other SPI transfer. The latch holds the displayed pattern during unrelated SPI traffic while powered.

A single tap produces LS_STATUS. For ON or OFF, press for 50–500 ms, release, then start a 2 s hold within 2 s. The Rev. 36 service defines the timing. The application assigns the status pattern and screen content.

### Assembly and bring-up

Check harness continuity, pin 1 supply, pin 10 button and pin 8 BUSY. Measure VGH at C713.1 and VGL at C711.1 during a full refresh. Verify LED brightness and uniformity through the cover in daylight.

> A retained e-paper image can persist after power removal. Verify present output state from gate feedback, terminal voltage and pack current.
