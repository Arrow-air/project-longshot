# Rev. 36 control application

The peripheral power service shares this component. See [FP154-D4 power and SPI sequencing](Panel_power.md) for early GPIO initialization, LED updates and shutdown ownership.

The active path is SW701 → ESP32 GPIO5 → button_app.h → pc_step or controlled reset → longshot_button/longshot_button.c. It owns GPIO18, GPIO7, GPIO6 and GPIO45. Start the service once after the Longshot PCB pin initialization. Keep the older pc_esp32.h adapter, direct pin commands, alternate supervisors and demo scripts disabled while it runs.

## Charging interfaces

The Tattu charger uses the main terminals. ESP32 GPIO4 (CHG_DET_ESP) senses only the auxiliary P08 voltage. GPIO46 (CHG_EN) controls the P08 disconnect via U202 and Q201/Q202. Neither signal indicates or controls Tattu charging. Pack current is the net current through the common shunts.

The button service does not own GPIO46 or implement automatic charge termination. The target application must manage the auxiliary source enable independently of the main latch. A local OFF or main trip cannot establish that either source has stopped supplying current.

### Current readout and power management

Net charging is negative. Use the measured zero at TP201 and a nominal scale of 2.5 mV/A. The 60–80 A Tattu target corresponds to 1.500–1.450 V at a 1.650 V zero. Check both GPIO8 channels against a calibrated reference, verify the full comparator interval and monitor the actual gate drive. The Tattu source must stop current on loss of gate drive or a charge fault.

IDLE is a sequencer state. It does not configure ESP32 deep sleep. Sleep requires a separate application policy for rail control, wake sources, first-press timing and data freshness. Verify that wake latency preserves the 50 ms minimum tap. For the estimated current budget see the [control reference](../docs/LBMS_Rev36_Control_Reference.pdf#page=14).

## User interface

- Wait for a released key stable for 25 ms after initialization. The first held level at boot never issues a command.
- A debounced 50–500 ms tap releases a status event. Start a second press within 2,000 ms of release. Hold it for at least 2,000 ms. Both upper bounds are inclusive. The events use the first sampled edge of each stable level and the first tick meeting the hold threshold.
- From IDLE with Q low, the gesture requests the normal precharge sequence. The application maintains the request through CONFIRM, independent of button release. A tap alone, two quick taps or a long press alone cannot toggle power. Denied starts require a fresh sequence.
- From RUN with Q high, the same gesture deliberately resets the main switch without requiring the aircraft state, CAN or valid analog data. This can cut flight power. OFF has no direct effect on the separate charger command. The held key cannot repeat. A new gesture is ignored during precharge or reset.
- OFF clears SET, precharge and gate-power requests before asserting GPIO45 for a nominal 20 ms. Feedback must remain low for at least 20 ms after the pulse, within 100 ms of the command. Confirmed normal OFF returns to IDLE. No automatic retry occurs. A pre-existing LOCKED condition survives a local OFF. Unexpected loss of Q in RUN locks the core.
- A gap above 10 ms or a sampled Q transition discards a pending gesture. A gap during startup or OFF confirmation locks the controller. A GPIO write error attempts to clear all requests and locks the service. Neither software timers nor GPIO readback prove physical disconnection. Never rely on the button as a safety disconnect.
- Status events are exposed to the optional publish callback. Display rendering, pin wake configuration and sleep management belong to the target application. A key held through deep-sleep reset requires release and a fresh gesture.

## ESP-IDF connection

Add firmware/longshot_button to EXTRA_COMPONENT_DIRS before the ESP-IDF project declaration and require longshot_button in the main component. Keep the adjacent firmware headers with the component. Use the ESP32-S3 Longshot PCB target. GPIO3 and GPIO5 must already be digital inputs. Initialize GPIO6, GPIO7, GPIO18 and GPIO45 as outputs low through the board startup path. Review boot strapping and measure power-up levels before enabling the power stage.

Call longshot_button_start(read_snapshot, publish) once and check its return code. The optional publish function may be NULL. The service uses a 2 ms periodic esp_timer task callback. Both callbacks must be nonblocking. Provide one atomic snapshot from the acquisition task. Copy outputs to a queue without waiting if another task consumes them. Never retain the callback's output pointer.

```c
#include "longshot_button.h"
#include "board_inputs.h"

// In the board acquisition task, copy a complete ltc_data_t locally.
// adc is a struct ls_adc_frame with oldest sample time in microseconds.
struct ls_sample frame = LS_BOARD_INPUTS(now_us, adc, data,
                                         acquisition_bound_us, max_age_us);
```

The example shows the conversion at acquisition time. If the frame passes through a queue, reject it at consumption when its oldest ADC reading exceeds 5 ms, the cell age exceeds the configured bound, progress stops or the permit expires. Prefer to copy the raw snapshot and run LS_BOARD_INPUTS inside read_snapshot with the current time. No sample means leaving the zero-initialized result untouched. Never wait for the LTC acquisition mutex or initiate an ADC conversion from the timer task.

Supply the calibrated GPIO1 switch-drop and GPIO2 gate-input pin readings in mV. The input bridge sums the first 14 fresh muted cell readings. The target must qualify permit independently from switch position, measurement validity, cell limits, operating state and other applicable checks. A start defaults to denied. No fixed true permission, arbitrary LTC age or substitute ADC data is supplied. The entry point is implemented and host tested. The external VESC Express checkout, acquisition service and an ESP-IDF flash image are outside this archive.

## MOSFET temperatures

The bridge passes a fresh AUX scan to mosfet_ntc.h. Read temperatures.main and temperatures.charge in the output callback. Check status before using board_c. LOW_RAIL and HIGH_RAIL are possible sensor faults. No temperature limit controls a gate. GPIO4 and GPIO5 here belong to U101. The same numbers on U401 are auxiliary P08 detection and SW701. Keep the LTC auxiliary pull-downs released and its secondary communications port idle.

## Host regression

Run sh check.sh. test_button_app.c compiles the service callback against mock GPIO and time. It checks the input bridge, both switch directions, denied requests, timing limits, reset feedback, held and bouncing keys, stale samples, lost latch, wraparound and a full ON → OFF → ON cycle. Hardware acceptance must measure raw and debounced button timing, actual GPIO45 duration, cross-reset behavior, latch response, gate voltages and load current.

## Earlier core and diagnostic modules

The following descriptions document the standalone modules. The Rev. 36 service calls the core directly. Its deliberate OFF path replaces the external OFF handler previously required by the standalone adapter.


The base patch from Rev 21 is archived for reference. It targets vedderb/vesc_express c085911. It does not contain this sequencer. Its 45 Ah example, NTC settings and descriptions of PERIPH_EN and direct SET are historical. The 9P cells correspond to 58.5 Ah typical under the cell specification. Establish usable capacity by measurement before changing the estimator.

Run `sh check.sh` with a C11 compiler for the 19 control cases and ESP32 mock. The mock verifies the API mapping only. No target build, hardware-in-the-loop measurements or flight tests were performed. Do not include the mock directory in the ESP build.

### Standalone adapter only

Use only the Longshot BMS PCB variant, after hw_init. Include pc_esp32.h from a single supervisor with a zero-initialized, persistent struct pc. Keep GPIO45 low at startup. The sequencer never writes GPIO45. Configure GPIO3 as SW_STATE input and GPIO18/7/6 as outputs, initially low. The existing firmware sets these pins. The application must own explicit OFF requests separately. No background task, automatic enable command or GPIO take-over is installed by these headers.

Call longshot_precharge_tick once per fresh sample at 1–5 ms intervals. Pass calibrated ADC pin millivolts from GPIO1 then GPIO2, the independent LTC6813 sum in millivolts, a sample validity flag, supervisory permission and a level command. Both dividers use a nominal factor of 33. Include ADC range, offset, divider calibration, open-wire diagnostics, cell limits and data age in upstream validation. ADC1 pin voltage near 50 mV at the target requires bench calibration. Do not use stale data or treat a clipped value as zero.

Startup requires a low request followed by a new high level. The supervisor must keep this request high during precharge. Existing latch feedback at boot takes precedence and suppresses a new sequence. The request starts gate power, followed by a settling and plausibility check. The initial switch voltage must be at least 80% of the pack. An intermediate reading between 15% and 75% is required. This deliberately rejects residual charge and extremely fast transitions until separately evaluated. The final limit is 3% for at least 10 ms and at least three readings. New SET is blocked after 380 ms and all precharge commands stop by the first tick at or after 420 ms. A late task cannot provide a precise timeout. U509 limits a continuously high request independently.

A latched fault requires explicit inspection and reinitialization by the supervisor. There is no automatic retry. LOCKED suppresses new SET commands and does not guarantee open MOSFETs. Loss of permission or sensor failure after latching does not pulse OFF. A controller failure that asserts GPIO45 can still reset the latch. A second fault after valid voltage progression may defeat single-channel ADC plausibility. The latch feedback reports the commanded state, not actual power continuity. No control here enforces the maximum duration of the 150 A peak or provides full cell protection.

## Rev. 26 · reset campaign

test_restart.c adds host coverage at each of 501 reboot offsets during a representative synthetic sequence, with previously initialized outputs, assumed accurate GPIO3 readback and an already high start request. It also explores 16 combinations of validity, request, permission and measured voltage after reboot. RUN is only the digital latch state. An asserted feedback input with full measured switch voltage still reports RUN. A driver outage leaving GPIO3 high cannot be resolved by this sequencer. No changes were made to the active controller headers. Hardware power-up pin transients and ambiguous voltage domains require separate testing.

## Rev. 27 · Passive Q501 feedback

gate_monitor.h is an independent C11 observer. It leaves the archived patch and control outputs unchanged. ESP32 integration and testing are pending. The patch uses NTC channels 1, 2, 6 and 7. LTC6813 GPIO3 is the third RDAUXA value in volts. ESP32 GPIO3 is the digital latch signal. Keep them separate.

With a running LTC driver and a valid independent latch observation, use a local snapshot.

```c
ltc_data_t data;
ltc_get_data(&data);
int64_t now = esp_timer_get_time();
struct gate_reading telemetry = LONGSHOT_GATE_SNAPSHOT(
    data, now, acquisition_bound_us, max_age_us, latch_high, stable_since_us);
```

Keep data local. t_last_ok_us records completion of a successful conversion cycle. acquisition_bound_us must cover the longest interval from acquisition start to that timestamp, including scheduling delays. max_age_us is the maximum permitted time from acquisition start. Determine both on the target. Invalidate diagnostics when acquisition duration or latch state is unknown. Reset stable_since_us when observation starts and at every observed latch change. Use one monotonic clock.

The earliest possible measurement must be at least 20 ms after the last observed edge. Errors return NaN with GATE_NO_SAMPLE or GATE_SETTLING. Provisional display bands are ≤1 V and 10–13 V. A valid band inconsistent with the latch returns GATE_DISAGREES. Intermediate or higher readings return GATE_OUT_OF_BAND. A short to ground can mimic a real low. Short interruptions may be missed. These reports provide no automatic enable, shutdown or restart inhibition.
