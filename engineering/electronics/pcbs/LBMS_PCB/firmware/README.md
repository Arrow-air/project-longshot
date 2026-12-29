# Rev 46 firmware

For the boards Rev 42 and Rev 47 to Rev 49, which have the same circuit.

Everything the board needs on top of [VESC Express](https://github.com/vedderb/vesc_express), commit c085911, built with ESP-IDF v5.5.4.

| What | Where |
| --- | --- |
| Complete change for the VESC Express tree | [vesc_express-rev46.patch](vesc_express-rev46.patch) |
| Built image, target "Longshot BMS PCB" | [image](image), ve.bin. ve_monitor.bin keeps every power output low |
| BMS script, uploaded with VESC Tool | [longshot_bms.lisp](longshot_bms.lisp) |
| Sources with host tests | this folder |
| Board model for QEMU | [emulator](emulator) |

**Status.** 114 script checks, the LTC6813 driver test and all host tests pass ([results](host-tests.txt)). The target compiles and links. In QEMU the image starts, precharges a 4.7 mF output with a 15 W load, refuses key OFF at 40 A with and without a generator behind it, raises a landing alarm without touching the main switch, switches off by key at 0.3 A, switches the output on by itself for a charger on an empty output and closes P08 after it, stays off after a restart with the charger still attached, keeps P08 open and warns when the gate driver is dead, and restarts after a stalled task with the main switch still on ([log](emulator/run.txt)). The stalled task was run with the software timer of ESP-IDF, because QEMU does not deliver the interrupt of the hardware watchdog. Nothing here has run on hardware. SPI, ADC, CAN, card and display were replaced by the board model in that run.

## Flight rule

The BMS never opens the main switch in flight because of voltage or temperature. It raises an alarm and the flight controller lands. The main switch opens in four cases only: the hardware overcurrent trip (±254 A, the fuse of this pack), the key sequence, loss of the latch supply, and on the ground for a forgotten pack.

## Forgotten pack

The firmware switches the output off after 30 minutes in which all of this was true without a break:

- at least one cell below 3.10 V
- pack current below 2 A in both directions
- P08 open
- main switch on, cell data and the current reference valid

The display shows OFF IN 5 MIN for the last five minutes and alarm bit 13 is set. The switch-off then waits for two more scans, about 0.2 s. The conditions have to hold until the reset itself: one scan with 2 A, a recovered cell, missing data or a closed P08 ends the attempt at once and the 30 minutes start again.

A flight cannot meet these conditions. "Land now" is active from the same voltage on, and a flying aircraft draws far more than 2 A. The voltage is part of the rule because a dead current sensor reads zero in flight too. An aircraft that stands with a half full pack therefore stays on until a cell has come down to 3.10 V. Only two faults at once could switch an aircraft off in flight, a current sensor that reads zero and a cell reading below 3.10 V, for 30 minutes and with "land now" set all the time. The limits are `LS_REST_CELL`, `LS_REST_A` and `LS_REST_MS` in [supervisor.h](supervisor.h).

After an emergency landing the avionics, radio and beacon included, go off after half an hour as well. They would have emptied the pack otherwise.

## Key

| Gesture | Main switch off | Main switch on |
| --- | --- | --- |
| Tap | state of charge | state of charge |
| Tap, then hold 2 s | start | off, unless the pack carries 5 A or more |

- **OFF under load is refused.** 5 A counts in both directions: a flying aircraft must not lose its supply by a mistake, and a bulk charger must not push its current through the body diodes. Avionics alone draw about 0.3 A.
- A generator on P08 can hide the load. The firmware therefore opens P08 first and waits for two new LTC6813 scans, 0.2 to 0.3 s. After a refusal P08 closes again.
- If P08 is not seen open within 1 s, the last valid reading counts: 5 A or more still refuses. A source can hide a load but not fake one.
- Without a valid current (no scan, sensor or reference out of range) the key decides after 1 s. The pack can always be switched off with a broken sensor.
- **Lock.** After a trip or a failed start the controller is locked. The first gesture clears the lock and nothing else. The second one starts with all checks. If a charger is attached, P08 and the automatic start stay off until it was unplugged or the output was started by key. The lock survives deep sleep and a restart of the controller, but not a loss of its supply (SW301).

## Alarm

| Condition | Warning | Land now |
| --- | --- | --- |
| Lowest cell | < 3.30 V for 3 s | < 3.10 V for 1 s |
| Highest cell | | > 4.25 V for 1 s |
| Cell temperature | > 60 °C or < −10 °C for 3 s | > 70 °C for 1 s |
| Main switch, RT101 | > 90 °C for 3 s | > 105 °C for 1 s |
| Pack current | > 150 A for 3 s | |
| Cell spread below 20 A | > 150 mV for 3 s | |
| Temperature sensor open or shorted | 3 s | |
| No valid cell data | 1 s | |
| Main switch does not carry although the latch is on | 0.5 s | |
| Output dropped without a command | | at once |

**SWITCH FAULT.** SW_STATE is the output of the latch, not of the MOSFETs. With a dead gate driver or gate supply the latch is on and the main switch stays open. The firmware sees that in two ways: more than 4 V across the main switch, or less than 6 V at the gate of Q501 (GATE_FB). It is a warning only, because a broken divider looks the same and the aircraft flies on.

"Land now" stays set until the main switch is off. The limits are in `ls_default_limits` in [supervisor.h](supervisor.h). They are starting values, not measured ones.

**CAN frame 0x0B5**, 11-bit identifier, 8 bytes, every 200 ms in every state:

| Byte | Content |
| --- | --- |
| 0 | 0 ok, 1 warning, 2 land now |
| 1, 2 | alarm bits, little endian, order as in `enum ls_alarm_bit`. Bit 13: the output goes off within 5 minutes, see [Forgotten pack](#forgotten-pack). Bit 14: switch fault |
| 3, 4 | lowest cell in mV, little endian |
| 5 | hottest cell sensor in °C + 40, 255 unknown |
| 6 | state of charge in %, 255 unknown |
| 7 | bit 7 main switch on, bit 6 auxiliary charge switch on, bits 5..0 counter |

The flight controller has to act on it: byte 0 = 2 means land. A missing frame for more than one second means the BMS is lost. That side is not part of this package.

## Precharge

R529 and R530 are 3.9 Ω in series. A running load leaves a steady drop across them (15 W: 2.0 V at 58.8 V, 3.0 V at 42 V). The main switch closes when the drop is at most 4 V and moved by no more than 0.5 V within 20 ms.

| Pack | Largest load that starts, up to 4.7 mF, resistors ±5 % |
| --- | --- |
| 58.8 V | 26 W |
| 50.4 V | 22 W |
| 42 V | 18 W |
| 36 V | 15 W |

Values from [loaded_start.csv](../simulation/supply/loaded_start.csv).

- The gate supply runs for 160 ms before the resistors are connected. From then on the drop across the switch is a direct measure of the resistor current.
- 20 ms after the start of the ramp less than 90 % of the pack voltage must be left across the switch (`PC_SHORT_AT`, `PC_SHORT_PCT`). 4.7 mF stands at 58 % then, 10 mF at 78 %, a shorted output at 100 %. A short is off after 20 ms and one resistor has taken 4.4 J at 58.8 V, 6.3 J if that tick comes 10 ms late.
- The ramp also ends at 6.5 J per resistor (`PC_ENERGY`). 4.7 mF takes 4.0 J. After either stop the controller is locked.
- An output that still holds charge from the last run, a late tick or a missing sample ends the attempt without locking. Try again after a second.

## Auxiliary charge port

- **One rule: P08 connects only while the main switch really conducts.** The latch is on, the gate of Q501 has voltage and at most 4 V stand across the switch. With the main switch off nothing connects, not even onto an output that looks charged. A connection that exists does not depend on the measurements, a broken divider must not cut a generator in flight. After an interruption or a restart in flight the generator does not come back with a broken measurement, SWITCH FAULT shows that.
- **On the dock** the firmware starts the output first: precharge, measurement of the source, main switch, then P08 about 0.4 s later. All start conditions apply, one attempt per second. The newest ADC readings decide directly before the main switch closes. They are normally up to 2 ms old, 5 ms at most. A dead or too low source ends the attempt before the main switch, without a lock, and is not tried again until it was unplugged or the output was started by key. The same after three attempts in which the source could not be judged. If the output still holds charge from the last run, the firmware waits until it is nearly empty: about 30 s with running avionics, up to 80 s without a load. The reason for the order is in the [Rev 43 note](../docs/LBMS_Rev43_Changes.md#why-p08-must-not-close-onto-an-empty-output).
- **After a restart of the controller** (watchdog, crash, supply, reset) with the main switch off, a source that is already attached is ignored until it was unplugged or the output was started by key. Unplugged means 300 ms of valid readings without a source, one after the other. Pull the plug for half a second. Nobody knows any more whether the output was switched off on purpose. A restart in flight changes nothing, the main switch is on and the generator comes back.
- **While the controller is locked** nothing changes in the rule. A dropout of SW_STATE for a single step locks the controller for the rest of the flight, and the generator still comes back after an interruption, because the main switch conducts.
- **After an overcurrent trip in flight** a generator that was connected before stays connected and supplies the avionics. The motors are off then and the generator pushes its whole current into the pack through the body diodes of the main switch, about 0.8 W per ampere. P08 opens if RT101 at the main switch goes above 90 °C, if the output falls more than 4 V below the pack, if that voltage cannot be read for 0.3 s, or for the usual charge limits (full, too cold, too hot, more than 35 A). It does not close again until the lock was cleared.
- The aircraft therefore switches on as soon as a fitting charger is plugged in. A failed start locks the controller, P08 stays open.
- The port shows pack voltage while its switch is closed. To see whether the source is still there, P08 opens once for 100 ms, 10 s after the last charge current. If the source is still there, it stays closed until charge current flowed again. So the P08 contact can stay live after the generator was unplugged in that state. There is no look while a measurement says that P08 could not connect again.
- While the pack delivers 2 A or more, cell voltage, cell temperature and sensor faults do not open P08. Nothing charges the pack then and the generator is needed. Below that the limits apply. Lost cell data and RT102 above 85 °C open P08 always.
- More than 35 A into the pack for 1 s opens P08 for a minute. Charging over the main terminals is not affected. This limits the charge current of the pack, not the current of the source: 40 A from a generator with 20 A of load reads as 20 A. The generator needs its own current limit, F201 (40 A) is the only protection of the port.
- It closes when a charger is present (> 45 V for 0.3 s), its voltage is at most 3 V below the pack (2.5 V in the check before the main switch closes) and the script allows charging. That holds for a full pack too. A lower source stays off, the pack would feed it. The two dividers have a tolerance of about ±1 V together. Above 58 V the reading may be cut off by the ADC and counts as a lower bound. A generator set below the pack voltage joins as soon as the pack has come down to it. Once the port is closed it carries pack voltage and a source that drops is only noticed at the next look, so the source should block reverse current itself.
- The port voltage is measured against PACK−, the source returns to BATT−. With the main switch off the firmware subtracts the voltage across the main switch. On an empty output the sum exceeds the ADC range, that is why the source is measured with the output up. `bms-get-vchg` returns the raw value against PACK−.
- The script handles full, too cold, too hot and disabled.
- C code opens it on its own at 4.25 V per cell (pack delivers less than 2 A), RT102 > 85 °C, old data, or 3 s without a decision from the script. It retries after 60 s.
- The script allows charging between 3 and 42 °C and ends it at 4.21 V per cell. It starts again below 4.16 V.
- The charge current returns through the main MOSFETs, which are on by the rule above. If the latch goes off without a trip, P08 opens within 0.3 s.
- The firmware does not switch the main switch off again when the charger is unplugged. The key does, or the rule for a [forgotten pack](#forgotten-pack).
- Every key OFF opens P08 and blocks charging and the automatic start, whatever the port reads at that moment. The block ends when the source was gone for 300 ms or the output is started by key.
- The propulsion is live on the dock. The flight controller has to keep the motors disarmed.

## Display, LEDs and log

A tap shows the state of charge on the LED bar for 5 s. The LEDs blink during "land now". The display redraws on a change of state or alarm, otherwise at most every 5 minutes. Set `LS_VIEW_TURNS` once the bonded panel shows which edge is up.

The microSD card gets one CSV file per power cycle with 34 columns: 5 rows per second while power flows, otherwise one every 10 s. The file is written out every 2 s. A card that does not mount is left alone and never formatted.

The last three columns: `boot` is the reset reason of this start (1 power on, 4 panic, 6 task watchdog, 8 deep sleep, 9 brownout), `rev` the firmware revision, `wdt` the services the watchdog has (ls_fast 1, ls_super 2, ls_button 4, all three 7).

## Watchdog

The sampling task, the button service and the supervisor feed the task watchdog. If one of them stands still for 5 s, the chip restarts. The main switch is a latch in hardware and keeps its state. P08 opens during the restart. In the emulator the generator was back 1.3 s after the watchdog fired. `wdt` in the log has to read 7, and the monitor image shows WDT 3/3 on the display. The hardware timer itself has not been seen to fire yet, test it on the bench.

## Settings that changed

| Setting | Rev 38 | Rev 40 |
| --- | --- | --- |
| CAN rate | 500 kbit/s | 1 Mbit/s |
| Charge temperature | 0 to 45 °C | 3 to 42 °C |
| Zero point of the pack current | 1.65 V fixed | measured on LTC6813 GPIO9 in the same scan |

A board that already ran Rev 38 firmware keeps its stored values. Write the defaults once on the settings page in VESC Tool.

## Sleep

Deep sleep follows after the sleep timeout set in VESC Tool, 60 s at the earliest, and never with the main switch on. The press that wakes the board does not count. Release the key, then tap and hold as usual. The board wakes on the key, on a charger above 47.5 V, and every 60 s for 3 s to listen on CAN. CAN itself cannot wake it, because the transceiver is off during sleep.

## Flash

```sh
cd image
python -m esptool --chip esp32s3 write_flash --flash_mode dio --flash_size 16MB --flash_freq 80m \
  0x0 bootloader.bin 0x8000 partition-table.bin 0xf000 ota_data_initial.bin 0x20000 ve.bin
```

For the first power-up write `ve_monitor.bin` in place of `ve.bin`. Display, CAN, log and cell data work, but gate supply, precharge, latch and charge switch stay low whatever the key or the logic wants. The display header reads MONITOR BUILD and REV 46 WDT 3/3.

A module that was used before may hold old settings and an old script in its flash. Run `python -m esptool --chip esp32s3 erase_flash` first, or check both in VESC Tool. After a flash the e-paper keeps its old picture for the first seconds, wait for the first redraw before you read the header.

Then upload `longshot_bms.lisp` in VESC Tool. For the first flash leave J35 unconnected and use a current-limited supply. Without the script the board has no state of charge and does not charge, everything else works.

## Build

```sh
git clone https://github.com/vedderb/vesc_express && cd vesc_express
git checkout c085911
git apply <this folder>/vesc_express-rev46.patch
idf.py -DHW_NAME="Longshot BMS PCB" build
```

The log console is off in both delivered images. Revision and watchdog are in the log on the card and in the display header of the monitor image. The build time in the image is new with every revision. The delivered images report ESP-IDF "v5.5.4-dirty". The local tree carries [idf_qemu.diff](emulator/idf_qemu.diff), which is active only in emulator builds. The ADC calibration is part of the delivered images.

For the monitor image add `-DCMAKE_C_FLAGS=-DLS_POWER=0` and use a build folder of its own. The flag stays in a build folder.

After a change in this folder run `sh check.sh`, then `sh sync_tree.sh <vesc_express>`. The files in `main/hwconf/longshot/app` are copies.

## Before the first flight

- `HW_NTC_R25` and `HW_NTC_BETA` still describe the bench NTC. Set them to the part on the cell harness. The temperature alarms depend on it.
- Calibrate GPIO1, GPIO2 and the current zero point (`bms-set-current-offset`).
- Replace `batt-ah` (58.5 Ah typical) by the measured capacity.
- Connect frame 0x0B5 to the landing action and test it on the ground with a raised limit.
- Measure key timing, latch pulse, gate voltages and the switch drop at SET.
- Check the dock start: `bms-get-vchg` has to show at least 58 V with a 58.8 V source at P08 and an empty output.
- Restart the controller on the dock after key OFF (reset, then a stalled task). The aircraft has to stay off until the charger was unplugged.
- Shorten `LS_REST_MS` for a test, `LS_REST_NOTICE_MS` with it, and check the forgotten pack rule with a supply in place of the cells.
- Keep the gate driver off by a short between pins 1 and 3 of U507 (its LED, the series resistor limits the current) and start by key with a load of about 15 W: SWITCH FAULT has to appear, and P08 has to stay open with a current-limited charger. Bench supply only, no avionics.
- Trip the main switch with a current-limited source at P08 and watch RT101 and the body diodes with a thermal camera at 2, 10 and 20 A.
- Record current and voltage of Q202 while P08 closes, first with a source limited to 1 A.
- Measure Q201 and Q202 at 20 A on P08 with a thermal camera and compare with RT102. The 85 °C limit comes from a board model, see [Rev 42](../docs/LBMS_Rev42_Changes.md#p08-current-and-heat).

## Older modules

gate_monitor.h, pc_esp32.h and their tests are kept from earlier revisions. pc_esp32.h must not run together with this application, both would drive the same pins. [Panel_power.md](Panel_power.md) describes the start of the front panel supply. After that start `ls_app.c` owns the bus and writes the LED byte by SPI, longshot_panel_leds() is no longer used.
