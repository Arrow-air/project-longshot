# Operating behavior note

## What happens when I press the button?

SW701 is a momentary input to the ESP32. Pressing it pulls BTN_WAKE low. The board can detect the press while the display is off. Only an application that interprets the event and explicitly requests a start can turn that press into a precharge sequence.

> The release includes the electrical design, a tested C sequencer and a passive gate monitor. It includes no integrated application that maps a short press, long press or double press to ON, status or OFF. No press duration is specified.

### From the lid to the power terminals

| Event | Electrical response | Decision or evidence still needed |
|----------------------|--------------------------------------|----------------------------------------|
| Press or release | SW701 changes the logic level on ESP32 GPIO5. | Wake source, debounce, gesture and operating policy. |
| Accept a start | GPIO18 enables supply to two gate converters. | Fresh cell sum, valid samples, permission and a new request. |
| Begin precharge | GPIO7 opens a timed logic window. U506 can drive Q506 once power is available. | A falling switch voltage must show genuine progress. |
| Request main ON | GPIO6 clocks U513 inside the active window. U501 stores the command. | Confirm GPIO3, then compare gate and power measurements. |
| Remain ON | U501 holds gate power and commands U507 after the MCU releases its start outputs. | Healthy supplies, gate drive and a conducting external circuit. |
| Request OFF or trip | GPIO45 or a comparator raises TRIP_RAW. U515 resets the latch. | Verify actual gate discharge, current decay and terminal voltage. |

### How to read this note

Pages 2–3 cover power and human inputs. Pages 4–6 follow the start sequence and a reproducible timing example. Pages 7–8 trace main conduction, shutdown and failure cases. Pages 9–11 cover charging, supervision and bench observations.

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

SW701 connects BTN_RAW on J801 pin 10 to GND on pin 2. The cable routes the same pins to J704. On the main board R701 pulls the line up to +3V3 through 100 kΩ. R702 feeds GPIO5 through 1 kΩ and C702 filters BTN_WAKE to GND. The panel also has a C702, a separate 10 µF supply capacitor.

| User action | Signal at the controller | Consequence in this release |
|----------------------|------------------------------------|------------------------------------------|
| Button released | High while +3V3 is valid. | Idle input. Does not itself clear or arm the power latch. |
| First contact | C702 discharges through R702. Ideal time constant about 0.10 ms. | A configured low-level wake input can wake the ESP32. |
| Button held | GPIO5 remains low. | Duration is available to software. No separate long-press circuit exists. |
| Release | C702 recharges via 101 kΩ. Ideal time constant about 10.1 ms. | No direct OFF path. A supervisor that drops its start request during RAMP will abort. |
| Press while running | Same low level. | Status display or shutdown needs explicit application handling. |
| SW301 in storage | Button closes a passive contact. | With the MCU unpowered, pressing cannot energize Q301. |

### What the operator can see

GPIO38 enables +3V3_P on J704 pin 1. Pins 3 and 4 carry the shared SPI clock and MOSI. Pins 5 through 8 carry display select, data/command, reset and busy on GPIO11 through GPIO14. The e-paper target is 2.13 inches, 250 × 122 pixels. A retained image can outlast the event or power state that produced it.

U701 shifts SPI data on clock edges. A rising LED_LATCH edge on pin 9, GPIO21, transfers the stored byte to the outputs. Bits 7 through 4 drive D705 through D708 via 1 kΩ resistors. Other SPI traffic can change the shift register. Load the intended byte immediately before the latch edge. No LED code table is implemented here.

### Separate controls

SW401 resets the ESP32. SW402 selects its boot mode. Neither substitutes for SW701. A charger can also create a wake signal on GPIO4 if configured. CAN reception requires both transceiver rails. A sleeping implementation must define which wake sources remain powered and how a wake event is acknowledged.

## Starting the gate supplies

The supervisor calls longshot_precharge_tick with calibrated ADC readings, an independent 14-cell voltage sum, a validity flag, permission and a maintained request. The control object must persist between calls. Each tick reads the latch on ESP32 GPIO3.

### Boot and start qualification

If Q is high at boot, the sequencer enters RUN even with invalid ADC data. This avoids starting another precharge cycle on a commanded-on pack. With Q low it enters IDLE. It must observe request low before accepting a new high with valid and permit true. An invalid attempted start consumes the ready flag.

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

### What confirms engagement?

| Observation | Interpretation |
|--------------------------------|--------------------------------------------------------------------|
| Q high on ESP32 GPIO3 | The latch commands ON. It can remain high through loss of the driver rail. |
| LED503 or U507 pin 5 high | The common drive node has voltage. Individual gate resistors and devices are downstream. |
| GATE_FB on U101 GPIO3 | One filtered estimate of G501 after R510. U101 and the ESP32 use different GPIO3 pins. |
| Switch drop and current | Compare both under a defined external condition. A charged capacitor alone can also produce a low drop. |

> RUN holds all three sequencer outputs low. Releasing the button, dropping the start request or losing a valid sample in RUN does not command OFF.

## Shutdown, trips and restart behavior

The explicit software OFF path is GPIO45 through D205 to TRIP_RAW. R218 biases the input low. A separate supervisor must generate the OFF signal. The precharge sequencer never writes GPIO45.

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
| OFF or trip while in RUN | A subsequent low latch reading locks the sequencer. Clearing the original fault does not generate another SET. |
| SET and reset overlap | Both NOR outputs can be low. The digital truth table flags this condition. Edge order and recovery require bench observation. |

> OFF is a command. BATT+ remains connected through the shunts. A body diode, a failed switch, stored charge or external wiring can preserve a current path. There is no independent main fuse or timed 150 A cutoff.

## Charging, cell monitoring and telemetry

Charger detection, permission to charge and a complete return path are three separate conditions. A charger can be present at J35 with the main latch low.

### Charger path

P08 brings CHG_IN to R208 and R209, a nominal 21:1 divider. C203 filters the input and D201 clamps it to the logic rails. TP202 and GPIO4 observe CHG_DET_ESP. The nominal divider gives 2.80 V at 58.8 V relative to board ground. Floating charger references and return conditions affect this measurement.

GPIO46 drives U202 via R206. R207 pulls the command down when undriven. The photovoltaic output drives Q201 and Q202, a common-source pair. With both enhanced, the positive path runs from CHG_IN through Q202, Q201 and F201 into BATT+_S, then through the shunts to BATT+. P05 shares BATT− with the main connector return.

The control line for the charge pair is independent of U501. With the main gates low the intrinsic diodes of the main N-channel bank can still conduct from PACK− to BATT− in the charge direction. A main-latch trip alone cannot guarantee charge interruption. Verify charger sequencing, return voltage and current with the actual interface. F201 covers only the charge branch.

### What the controller can measure

| Channel | Path and operating meaning |
|---------------------------|-------------------------------------------------------------------------|
| Pack current | Six 0.30 mΩ shunts give 50 µΩ ideally. U201 has 50 V/V gain. With 3V3_SAFE at 3.30 V, I_SENSE is about 1.65 V plus 2.5 mV/A, positive for discharge. Expect 1.85 V at +80 A and 1.575 V at −30 A. |
| Current readout | TP201 exposes I_SENSE. R554 feeds ESP32 GPIO8. R175 and C175 filter the separate U101 GPIO8 input. Q203 and Q204 gate the sense inputs. |
| Cells and NTCs | U101 reads 14 differences. C15–C18 share C14. Four external NTC channels use VREF2, 10 kΩ pull-ups and 1 µF filters on GPIO1, 2, 6 and 7 of U101. |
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
| Is charging active? | Compare TP202, GPIO46, the Q201/Q202 common gate relative to source and direction of current at TP201. |

### Evidence in the repository

The projects export to LBMS_PCB_Rev34.pdf and LBMS_FP_Schematic.pdf. Use docs/Test_points.csv for dedicated pads and analysis/reset_gate/pads.csv for component pins. Bench_log.csv in that directory is an empty recording form. The release includes no measured switching traces.

The controlling sources are firmware/precharge.h, pc_esp32.h and gate_monitor.h. The timing figure comes from simulation/supply/fwtest.c and example.csv. The archived base patch predates the interlock. Its command examples do not define current behavior.

### Component references

[Analog Devices · LTC6993 series, trigger modes and pulse width](https://www.analog.com/media/en/technical-documentation/data-sheets/LTC6993-6993-1-6993-2-6993-3-6993-4.pdf)

[Texas Instruments · SN74LVC1G97 configurable gate](https://www.ti.com/lit/ds/symlink/sn74lvc1g97.pdf)

[Texas Instruments · SN74LVC1G74 flip-flop](https://www.ti.com/product/SN74LVC1G74)

[Texas Instruments · TLV810E supervisor](https://www.ti.com/product/TLV810E)
