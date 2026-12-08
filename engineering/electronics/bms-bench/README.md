# Longshot BMS – Bench Test Setup

This bench runs the Longshot BMS firmware (VESC Express on an ESP32-S3, our own target) on a real LTC6813 before SL_PCB gets its own BMS circuit. It runs first on a resistor ladder from a bench supply, then on the real 14S pack through the SL_PCB balance connector.

The signal chain is ESP32-S3 DevKitC N16R8 → DC2792B (LTC6820, isoSPI master) → DC2350B (LTC6813) → resistor ladder or pack. The isoSPI link is transformer-isolated, so on this bench the ESP32 and the PC on its USB port are not tied to pack negative. Neither ADI board is modified.

The first bench run was on 2026-12-03; see [RESULTS.md](RESULTS.md).

| Folder / file | Contents |
|---|---|
| `README.md` | This guide: parts, flashing, wiring, checks, troubleshooting |
| `RESULTS.md` | What was measured on the bench, and the firmware fix it led to |
| `wiring/` | Wiring drawings used below |
| `bom/bench-bom.csv` | Parts list for the bench |
| `firmware/` | Patch for VESC Express, prebuilt images, source, firmware documentation |

| Proven on this bench | Not proven here (needs the SL_PCB board) |
|---|---|
| LTC6813 driver, wake-up and timing over isoSPI | Direct SPI between ESP32 and LTC6813 |
| Cell voltages, die temperature, self test | Pack current (no shunt on the bench) |
| NTC inputs and fault handling | Charger detection and the charge switch |
| Balancing FET switching and channel order | Isolated CAN and its sleep behaviour |
| Open sense wire and lost-link faults | Sleep current of the final hardware |
| CAN frames to a VESC motor controller, VESC Tool, Lisp script | Balancing heat on the final layout |

## Parts and tools

Order numbers and notes are in [`bom/bench-bom.csv`](bom/bench-bom.csv).

**Bought for the bench**

- ADI DC2350B (LTC6813) with its isoSPI patch cable
- ADI DC2792B (LTC6820 isoSPI adapter)
- ESP32-S3-DevKitC-1 with ESP32-S3-WROOM-1-N16R8 module
- Adafruit 5708 CAN Pal (TJA1051T/3), header soldered
- Female/female jumper wires
- Small breadboard and about 10 male–female jumpers, for the 3.3 V and GND rails
- 4 × NTC Vishay NTCLE100E3103JB0 (10 kΩ, B 3977)
- 14 × 100 Ω 2 W resistors (Yageo RSF200JB-73-100R)
- Molex 43025-1600 housing + 43030-0007 terminals, and a crimper

**From the lab**

- Bench supply, current-limited, ideally 50–60 V (30 V is enough for the link tests)
- Multimeter
- VESC motor controller with its own supply, and a USB cable for it
- 2 × USB-C cables, PC with VESC Tool (current release) and Python with esptool (`pip install esptool`)
- Hook-up wire (about 22 AWG) for the ladder and the pack harness

**Files**

- `firmware/prebuilt/n16r8/`: firmware image
- `firmware/source/longshot_bms.lisp`: BMS script

## Step 1: Flash the ESP32-S3 and connect VESC Tool

Flash the prebuilt image from `firmware/prebuilt/n16r8/` before wiring anything; the board needs nothing else connected for this step.

1. Check the metal can on the module reads **ESP32-S3-WROOM-1-N16R8**. An N8R8 module needs `firmware/prebuilt/n8r8/` instead; an image for the wrong flash size does not boot.
2. Find the two USB-C ports. One goes through a USB-UART chip (labelled UART or COM), the other is the S3's native USB (labelled USB, GPIO19/20). Flashing works on either; VESC Tool only talks over the native one.
3. Erase the demo firmware, then flash. Pick one of the three ways below.

   **In the browser, with nothing installed** (used on the first bench run). Open [Espressif's esptool-js flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge, connect at 460800 baud, erase the flash, then add these four files with their addresses and press Program. The erase takes about 90 s on 16 MB flash. Close the tab afterwards, because it keeps the port open and VESC Tool can't connect.

   | Address | File in `firmware/prebuilt/n16r8/` |
   |---|---|
   | 0x0 | `bootloader/bootloader.bin` |
   | 0x8000 | `partition_table/partition-table.bin` |
   | 0xf000 | `ota_data_initial.bin` |
   | 0x20000 | `vesc_express.bin` |

   **With esptool**, from inside `firmware/prebuilt/n16r8/`:

   ```bash
   python -m esptool --chip esp32s3 erase-flash
   python -m esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash "@flash_args"
   ```

   These are esptool 5 spellings (`pip install -U esptool`). Keep the quotes around `"@flash_args"`: without them PowerShell, VS Code's default terminal on Windows, reads it as a variable. If esptool does not connect, hold BOOT, tap RESET, release BOOT and run it again. With both USB ports plugged in, add `--port COM5` (or `/dev/ttyACM0`) to pick the board.

   **From VS Code with PlatformIO.** Open a PlatformIO terminal (Ctrl+Shift+P → "PlatformIO: Open PlatformIO Core CLI"), `cd` into `firmware/prebuilt/n16r8/` and run the same flash through PlatformIO's own esptool package. No project or platformio.ini is needed, and the first run installs the package if it is missing. A plain PowerShell window doesn't know `pio`; there, use `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"` in its place.

   ```bash
   pio pkg exec -p platformio/tool-esptool -- esptool --chip esp32s3 erase-flash
   pio pkg exec -p platformio/tool-esptool -- esptool --chip esp32s3 -b 460800 --before default-reset --after hard-reset write-flash "@flash_args"
   ```

   PlatformIO's Upload button does not apply: it builds and uploads a PlatformIO project, and VESC Express is a plain ESP-IDF project pinned to IDF 5.5.4. To build from source in VS Code, use Espressif's ESP-IDF extension instead.

4. Plug into the **native** USB port, open VESC Tool and connect. The firmware page should show hardware **Longshot BMS**, firmware 7.00.
5. Do not update the firmware from VESC Tool's own firmware list: it has no Longshot target.

**Updating a board that is already flashed:** write only `vesc_express.bin` at 0x20000 and do not erase. This keeps the Lisp script and the settings. In the browser flasher, add just that one file; with esptool, run `python -m esptool --chip esp32s3 -b 460800 write-flash 0x20000 vesc_express.bin` from the image folder. VESC Tool's custom-file upload on the firmware page works too. [`firmware/prebuilt/FLASH.txt`](firmware/prebuilt/FLASH.txt) has the short version.

The image is built from VESC Express commit `c085911` (17 Sep 2026) with ESP-IDF 5.5.4. Upstream has since moved to ESP-IDF 6.1.1 and the patch no longer applies to its main branch. To build from source, check out `c085911` and use ESP-IDF 5.5.4, as [`firmware/README.md`](firmware/README.md) describes.

## Step 2: Wire ESP32 → DC2792B → DC2350B

The ESP32 drives the DC2792B's MAIN LTC6820 over SPI at 3.3 V, and the DC2792B talks isoSPI to the DC2350B. Wire with the bench supply off and nothing on the DC2350B's J1.

![Bench overview: PC, ESP32-S3, DC2792B, DC2350B with NTCs and ladder or pack, CAN Pal to VESC](wiring/overview.png)

Only the isoSPI cable crosses into the pack side; the ESP32, the PC and the CAN branch stay on the logic side.

| Signal | ESP32-S3 | DC2792B connector, pin | On the DC2792B |
|---|---|---|---|
| CS, MAIN port | GPIO10 | J4 pin 3 (D10) | CS1, MAIN LTC6820 (LED D1) |
| MOSI | GPIO11 | J4 pin 4 (D11) | MOSI of both LTC6820s |
| MISO | GPIO13 | J4 pin 5 (D12) | MISO of both, 2 kΩ pull-up R3 |
| SCK | GPIO12 | J4 pin 6 (D13) | SCK of both LTC6820s |
| CS, AUX port | 3.3 V rail | J4 pin 2 (D9) | CS2, AUX LTC6820 (LED D2); held high, so unused |
| Supply | 3V3, via the 3.3 V rail | J6 pin 5 (5V) | +5V net: VCC, VCCS, EN, POL, PHA, MSTR of both LTC6820s |
| Ground | G | J6 pin 6 or 7 (GND) | Board ground |
| isoSPI | — | J2 (MAIN) | DuraClik cable to DC2350B J4 |

![Logic-side wiring: ESP32-S3 header J1 to DC2792B J4 and J6, CAN Pal and VESC](wiring/logic-wiring.png)

Signal wires run pin to pin. The 3.3 V goes to three places (the DC2792B's 5V pin, D9 and the CAN Pal), more than the ESP32's two 3V3 pins, so it comes from a rail, for example a breadboard power strip. GND can come from a rail too, or straight from the ESP32's G pins.

J4 is the 10-pin shield header (D8–D13, GND, AREF, SDA, SCL) and J6 the 8-pin power header (NC, IOREF, RESET, 3.3V, 5V, GND, GND, VIN), both numbered from pin 1 as in the [DC2792B schematic](https://wcm-cce.cldnet.analog.com/media/en/technical-documentation/eval-board-schematic/dc2792b-schematic.pdf). The other pins on them stay open: J6 pin 4 (3.3V) isn't connected on the board, J6 pin 2 (IOREF) only powers the ID EEPROM, and J4 pin 7 (GND) is that EEPROM's ground, not board ground. J1 (14-pin QuikEval, 2.0 mm), J3 (AUX isoSPI), J5 and J7 aren't used.

1. **Check the pins.** With the DC2792B unpowered, D10, D11, D12 and D13 should beep through to the MAIN LTC6820's CSB, MOSI, MISO and SCK (pins 5, 2, 3 and 4).
2. **Power it alone first.** Connect only 3.3 V to the 5V pin and GND. Test point E1 (+5V) should read 3.3 V, and D12 should sit at 3.3 V through the on-board pull-up. Nothing may exceed 3.3 V, because the ESP32-S3 inputs are not 5 V tolerant.
3. **Connect the SPI lines.** Keep the jumpers short, under about 15 cm. No external pull-up is needed.
4. **Connect isoSPI:** DC2792B J2 (MAIN) to DC2350B **J4 (isoSPI A)** with the DuraClik patch cable from the DC2350B box. J5 (isoSPI B) on the DC2350B and J3 (AUX) on the DC2792B stay empty.

POL and PHA are tied high on the board, which is SPI mode 3, the mode the firmware uses, so nothing needs setting. LED D1 lights while CS1 is low and blinks with every measurement cycle; D2 stays dark while D9 is held high.

## Step 3: Resistor ladder and NTCs

Fourteen 100 Ω resistors in series stand in for the 14 cells, so the first power-up runs from a current-limited bench supply instead of the pack.

![DC2350B wiring: ladder on J1 pins 1–15 with 16–19 bridged, NTCs on J3, isoSPI on J4](wiring/dc2350b-wiring.png)

Supply plus goes to the top of the ladder at pin 15 and minus to pin 1; each junction in between lands on the next J1 pin.

**DC2350B J1 (screw terminal, 19 positions)**

| J1 pin | Connects to |
|---|---|
| 1 | Supply negative = C0 (bottom of the ladder) |
| 2 to 15 | The junction above resistor 1 to 14 = C1 to C14 |
| 16 to 19 | Bridged to pin 15. The LTC6813 is fed from pin 19, so without the bridge it stays unpowered |

1. Build the ladder: 14 × 100 Ω in series, each junction to the next J1 pin.
2. Set the bench supply to 50 V with a 100 mA current limit, output off. Each "cell" then gets about 3.57 V, the ladder draws 36 mA and each resistor dissipates 0.13 W.
3. A 30 V supply is enough for the link tests (about 2.1 V per cell, above the DC2350B's 16 V minimum). The firmware then refuses balancing, because it never discharges a cell below 3.0 V.
4. The resistors are 5 % parts, so the ladder voltages differ by up to about ±0.18 V. Compare each reading with the meter across that resistor, not with the average.

**NTCs on DC2350B J3**

| J3 pin | LTC6813 input | Firmware temperature |
|---|---|---|
| 20 | GPIO1 | 1 |
| 19 | GPIO2 | 2 |
| 15 | GPIO6 | 3 |
| 14 | GPIO7 | 4 |
| 1 to 10 | Ground | — |

Each NTC goes from its pin to ground. The schematic draws each input opposite a ground pin (1–20, 2–19, 6–15, 7–14), so an NTC fits across those pairs; confirm with a meter. Fit all four: an open input reads −50 °C, which the script treats as a sensor fault and blocks balancing.

## Step 4: Set up and upload the Lisp script

The BMS logic is `firmware/source/longshot_bms.lisp`. Edit its settings block and upload it from VESC Tool; it then starts on every boot.

**Edit the top of the script**

| Setting | Shipped value | Bench value | Why |
|---|---|---|---|
| `cell-num` | 14 | 14 | |
| `batt-ah` | 45.0 | 58.5 (14S9P) or 19.5 (14S3P) | 9 or 3 × 6.5 Ah BAK 65E; only affects SoC |
| `v-empty` | 3.1 | 2.8 | BAK 65E cutoff used in the capacity tests |
| `sleep-enabled` | true | false | Otherwise the BMS sleeps a few seconds after boot whenever no USB or Bluetooth is connected |
| `open-wire-interval` | 30.0 | 10.0 | Faster open-wire test; back to 30 afterwards |
| `vesc-ids` | `'()` | `'()` for now | Filled in at step 6 |

**Upload**

1. Power the dev kit over the native USB port and connect VESC Tool.
2. VESC Dev Tools → Lisp → open the edited file → **Upload**. Upload stores the script in flash, so it runs after every reset.
3. The console under the editor shows the script's messages. Until the LTC6813 answers, it prints `LTC6813 not responding, retrying` once a second; that is expected while the bench supply is off.

**BMS settings in VESC Tool** (device configuration page, then Write)

- Balance mode: **Disabled** for the ladder. The 5 % resistors leave a spread far above the 15 mV start threshold, so automatic balancing would run all the time. Step 5 drives single channels by hand instead.
- CAN baud rate: the firmware ships at 500 kbit/s, the VESC default. Change both sides together if you want 1 Mbit/s, the SL_PCB target.
- Controller ID: pick a fixed number that no VESC on the bus uses.

## Step 5: Checks on the ladder

Turn on the bench supply. Within a second the retry message stops and the DC2792B's MAIN activity LED blinks about ten times a second. Then work through the table, typing the commands into the REPL line under the Lisp console. Figures assume a 50 V supply.

| # | Check | Do | Pass when |
|---|---|---|---|
| 1 | Link | `(bms-ltc-stats)` a few times | Returns `(cycles pec-errors streak)`: cycles rise by about 8–10 per second, both error counts stay 0 |
| 2 | Cell voltages | `(bms-get-vcells)`, or the BMS page | 14 values around 3.57 V; each within 5 mV of the meter across its resistor |
| 3 | Stack sum | `(bms-get-vsum)` | Within about 0.2 V of the supply voltage |
| 4 | Self test | `(bms-self-test)` | Returns `t` |
| 5 | Die temperature | `(bms-get-temp-ic)` | Room temperature plus a few degrees |
| 6 | NTCs | `(bms-get-temps)` and `(bms-get-vgpio)` | Temperatures within 2 °C of a reference; GPIO1, 2, 6, 7 at 0.50–0.60 V (25–20 °C); last value (REF2) near 3.0 V |
| 7 | NTC fault | Pull one NTC, then refit it | That reading goes to −50 °C and `(status-string)` shows `fault (ntc)`; it clears once refitted |
| 8 | Balancing channel order | `(on-bal-ovr 0 2)`, then `(on-bal-ovr 0 0)`; repeat for cells 0–13. Needs no active fault, so fit the NTCs first | `(bms-get-bal 0)` returns 1; `(bms-get-vcells-bal)` shows that cell sagging to about 1 V while `(bms-get-vcells)` stays at 3.57 V |
| 9 | Balancing watchdog | Force one cell on, then hold the dev kit's RESET button | The meter across that cell's resistor goes back from about 1 V to the normal cell voltage within about 2 s (LTC6813 watchdog) |
| 10 | Open sense wire | Loosen one tap at J1, e.g. pin 6 (C5); not pin 1 or 15–19 | Within about 11 s `(bms-open-wire)` returns `(5)` and the status shows `fault (open-wire)`; it clears once retightened |
| 11 | Lost link | Unplug the isoSPI cable, then replug | `fault (comm)` within about 3 s and `(bms-get-vcells)` returns nil; clears a few seconds after replugging |

The sag in check 8 is the ladder, not a fault: one balance channel draws about 127 mA through its 33 Ω resistor, and the ladder only supplies 36 mA. The firmware measures with balancing paused, so the normal readings stay correct. The same sag keeps the cell's green balance LED dark: it sits across the 33 Ω resistor and needs about 2 V, so the LEDs only light on the real pack (step 7). Run check 1 again after the others: the PEC error count should still be 0.

## Step 6: CAN to a VESC motor controller

The CAN Pal links the ESP32 to the motor controller's CAN port. Once the bitrates match, the VESC shows the BMS like any other CAN device.

| CAN Pal | Connects to |
|---|---|
| Vcc | Dev kit 3V3 (an onboard charge pump makes the transceiver's 5 V) |
| GND | Dev kit GND; the GND on its CAN terminal block to the VESC's CAN ground |
| TX | GPIO16 |
| RX | GPIO17 |
| SLNT | Open |
| H / L | VESC CANH / CANL |

1. Termination: set the CAN Pal's termination switch on (120 Ω). With everything unpowered, CANH to CANL should measure about 60 Ω; 120 Ω means the VESC side has none, so add 120 Ω there.
2. Set the same baud rate on both devices and give each a unique controller ID.
3. Connect VESC Tool to the motor controller and scan the CAN bus: the BMS appears under its ID, and the BMS page shows the 14 cells.
4. Add the VESC's ID to `vesc-ids` in the script and upload again. The BMS then stays awake while the VESC is on the bus, and can read current from it when the current source is set to VESC (enable CAN status message 4 on the VESC).

On this bench the CAN ground ties the ESP32 to the VESC's supply negative; the isoSPI link keeps both apart from the ladder or pack. The motor firmware can also limit current from BMS data. Leave that off on the bench and decide it deliberately before flight.

## Step 7: Move to the real pack

Once every ladder check passes, a Micro-Fit harness replaces the ladder: SL_PCB balance connector (Molex 43045-1612) to DC2350B J1, with the sense-line fuses on SL_PCB protecting every tap.

**Build and check the harness before it touches the DC2350B**

1. Crimp 15 wires into a 43025-1600 housing with 43030-0007 terminals, using the C0–C14 pin assignment from the current SL_PCB KiCad files. Label each wire C0 to C14 at the free end.
2. Plug the harness into SL_PCB with the free ends apart. Measure every wire against C0: the readings must rise in steps of one cell voltage, up to the pack voltage on C14. A step out of order or a negative step means a swapped wire. Fix it before going on, since reversed inputs can damage the LTC6813.
3. Unplug the harness from SL_PCB. Remove the ladder and screw the wires into J1 pins 1–15 (C0 on pin 1); keep pins 16–19 bridged to pin 15.
4. Plug the Micro-Fit into SL_PCB in one move. To disconnect, always unplug the Micro-Fit first.

**Checks with the pack**

- Repeat checks 1–7 and 10 from step 5. Cell voltages now match the meter at each tap pair within 5 mV.
- Balancing: set balance mode to **Always** and force five cells on with `on-bal-ovr`. The board draws about 2.7 W in total (0.53 W per channel at 4.2 V). Watch `(bms-get-temp-ic)` and the DC2350B with an IR thermometer, and stay with it for the first runs.
- Harness drop: with one cell forced on, `(bms-get-vcells)` minus `(bms-get-vcells-bal)` for that cell is the voltage lost in its two harness wires, connector and SL_PCB fuses at about 127 mA.
- Automatic balancing only starts above a 15 mV spread, so a well-matched pack may show none. With no current sensor or charge input on the bench, the modes that wait for charging stay idle; use Always or force-balance here.

## Troubleshooting

Most first-run problems are a chip select on the wrong pin or an unpowered LTC6813; the MAIN activity LED tells the two apart.

| Symptom | Likely cause | Fix |
|---|---|---|
| esptool can't connect | Board not in download mode | Hold BOOT, tap RESET, release BOOT; try the other USB port |
| Boot loop after flashing | Image for the wrong flash size | Use the folder matching the module (n16r8 or n8r8); a serial monitor on the UART port at 115200 baud shows the boot messages |
| VESC Tool finds nothing | Connected to the UART port, or the browser flasher still holds the port | Use the native USB port; close the esptool-js tab |
| "LTC6813 not responding", MAIN LED dark | CS on the wrong pin, D9 (AUX CS) not tied high, or 3.3 V not on the DC2792B's 5V pin | Repeat the continuity checks of step 2; tie AUX CS to 3V3 |
| "LTC6813 not responding", MAIN LED blinks | Cable in DC2350B J5, supply below 16 V or off, J1 pins 16–19 not bridged | Use J4 (isoSPI A); check the supply and the bridge |
| "LTC6813 not responding" only after a power cycle, with NTCs on GPIO1/2 | Firmware built before 2026-12-03 (see [RESULTS.md](RESULTS.md)) | Update to the current `vesc_express.bin` at 0x20000 |
| PEC error count climbs | Long jumpers, SPI clock | Shorten wires; try `LTC_SPI_CLOCK_HZ` 1000000 in `hw_longshot_bms.h` (ADI runs this adapter at 1 MHz) and rebuild |
| One temperature reads −50 °C / 150 °C | NTC open / shorted | Refit the NTC; check it reads about 10 kΩ at 25 °C |
| `fault (open-wire)` with all wires fitted | Loose J1 screw, poor crimp | Retighten; the pin in `(bms-open-wire)` names the wire |
| Forced balancing does nothing, balance LED dark | An active fault (often a missing NTC), or the cell below 3.0 V | `(status-string)`; fit all four NTCs; raise the supply to 50 V |
| BMS drops off the bus after a few seconds | Sleep enabled and no USB connection | Set `sleep-enabled` to false, or add the VESC's ID to `vesc-ids` |
| VESC doesn't see the BMS | Baud mismatch, duplicate ID, TX/RX swapped, no termination | Match baud and IDs; TX to GPIO16, RX to GPIO17; about 60 Ω between CANH and CANL |
| VESC Tool connects but shows no cell voltages | Lisp script not uploaded, or stuck retrying because the LTC6813 doesn't answer | Step 4; then read the Lisp console and try `(bms-init)` and `(bms-get-vcells)` in the REPL |

## What to record for the SL_PCB design

These measurements feed straight into the SL_PCB BMS design; add them to [RESULTS.md](RESULTS.md) as you go.

| Measurement | How | Feeds into |
|---|---|---|
| PEC errors over 10 minutes | `(bms-ltc-stats)` before and after | Firmware timing; SPI clock for the final board |
| Cell voltage error per channel | Each reading minus the meter, ladder and pack | Accuracy target (±5 mV) and the cell-input filter |
| NTC readings against a reference | `(bms-get-temps)` next to a thermometer | NTC math; the VS_PCB NTC type is still open |
| Harness drop per cell | `(bms-get-vcells)` minus `(bms-get-vcells-bal)` with that cell forced on | Sense-line fuse and wire resistance budget |
| Temperatures with five channels on | `(bms-get-temp-ic)` and an IR thermometer after 30 minutes | Balancing resistor placement on SL_PCB |
| Anything that needed a firmware change | Note the change and why | `hw_longshot_bms.h` for the SL_PCB target |

Sleep current is not meaningful on this bench: the dev kit's LED, USB-UART chip and regulator dominate. It gets measured on the first SL_PCB board.

## References

- [DC2350B](https://www.analog.com/en/resources/evaluation-hardware-and-software/evaluation-boards-kits/dc2350b.html) (LTC6813-1 demo board) and the [LTC6813-1 datasheet](https://www.analog.com/en/products/ltc6813-1.html)
- [DC2792B](https://www.analog.com/en/resources/evaluation-hardware-and-software/evaluation-boards-kits/dc2792b.html) (LTC6820 isoSPI adapter), its [schematic](https://wcm-cce.cldnet.analog.com/media/en/technical-documentation/eval-board-schematic/dc2792b-schematic.pdf) and the [LTC6820 datasheet](https://www.analog.com/en/products/ltc6820.html)
- [VESC Express](https://github.com/vedderb/vesc_express), base commit `c085911`
- [esptool-js browser flasher](https://espressif.github.io/esptool-js/)
- Cells: BAK 65E, see [issue #26](https://github.com/Arrow-air/project-longshot/issues/26)
