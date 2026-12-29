# Front panel and interconnects

> Rev 49 main board, Rev 46 firmware. The front panel FP154-D4 is unchanged since Rev 36. Changes on the main board side: R406 and R407 in SCK and MOSI ([Rev 40](LBMS_Rev40_Changes.md#circuit)), pull-ups on the microSD bus ([Rev 37](LBMS_Rev37_Changes.md#circuit)) and the panel firmware ([firmware](../firmware/README.md)).

## Front panel and board connections

FP154-D4 carries the 1.54-inch display, SW701 and four yellow-green LEDs on the front. The LED register, display bias circuit and both connectors sit on the rear. The ESP32-S3 on the main PCB controls the panel.

![FP154-D4, 48.00 × 52.58 mm. The glass bonds to the upper front face. J703 and J801 sit on the rear.](figures/Panel_views.png)

### Power, data and feedback

![J704 and J801 use matching pin numbers. Teal arrows show the main board outputs. Orange arrows show return signals.](figures/Panel_link.png)

Harness A connects J704 to J801. R406 and R407 damp SCK and MOSI at the source, next to the ESP32. The path between plug exits measures 48.90–49.07 mm before adding termination and service slack. The Waveshare 1.54-inch V2 flex folds around the left edge into J703, a Hirose FH12A-24S-0.5SH(55). J703 pin 8 selects four-wire SPI. L701, Q701 and D702–D704 form the bias circuit.

GPIO38 enables U304 to power the panel. SW701 connects pin 10 to ground independently of the switched rail. The main board supplies the button pull-up, so it can sense a press with the display off while +3V3 is present. SW301 in STORAGE removes that supply.

> Check the flex in J703 before bonding the glass. With the controls below the display in rear view, contact 1 is at the top. The exposed contacts face away from the PCB.

## Front-panel cable pinout

The 10-position JST GH harness runs from J704 on the main PCB to J801 on the front panel. Wire pin 1 to pin 1 through pin 10 to pin 10. Identify pin 1 on each housing before checking continuity. Connector mounting pads 11 and 12 are outside the cable.

| Pin | Signal | Main board | Front panel |
|---------|--------------------|-------------------------------|----------------------------------------|
| 1 | +3V3_P | U304, GPIO38 enable | Switched supply to U701 and display |
| 2 | GND | Logic ground | Supply and button return |
| 3 | SPI_SCK | GPIO9 output through R406, 33 Ω | U701.11 and J703.13 |
| 4 | SPI_MOSI | GPIO10 output through R407, 33 Ω | U701.14 and J703.14 |
| 5 | EPD_CS | GPIO11 output | Display select, J703.12 |
| 6 | EPD_DC | GPIO12 output | Data or command, J703.11 |
| 7 | EPD_RST | GPIO13 output | Display reset, J703.10 |
| 8 | EPD_BUSY | GPIO14 input | Busy feedback from J703.9 |
| 9 | LED_LATCH | GPIO21 output | U701.12 latches outputs on a rising edge |
| 10 | BTN_RAW | R702 to GPIO5 | SW701 closes to pin 2 on press |

### LED and display control

U701 is a 74HC595 with OE tied low. Its outputs are undefined until the first write. Outputs Q7, Q6, Q5 and Q4 drive D705, D706, D707 and D708 through individual 1 kΩ resistors. To update the bar, deselect the display and SD card, shift the intended byte and pulse LED_LATCH before any other SPI transfer. The latch holds the displayed pattern during unrelated SPI traffic while powered.

A single tap produces LS_STATUS. For ON or OFF, press for 50–500 ms, release, then start a 2 s hold within 2 s. The press that wakes the board from deep sleep does not count. The Rev 46 firmware defines the timing, the status pattern and the screen content. The screen shows warnings such as SWITCH FAULT and OFF IN 5 MIN. The monitor image shows MONITOR BUILD and REV 46 WDT 3/3 in the header.

### Assembly and bring-up

Check harness continuity, pin 1 supply, pin 10 button and pin 8 BUSY. Measure VGH at C713.1 and VGL at C711.1 during a full refresh. Verify LED brightness and uniformity through the cover in daylight.

> A retained e-paper image can persist after power removal. Verify present output state from gate feedback, terminal voltage and pack current.


## Power sequencing and first article

### Assembly changes

| Reference | Fitted part | Engineering basis |
|----------|------------------|------------------------------------|
| J703 | Hirose FH12A, C506794 | Top contacts and a 0.50 mm pitch. Check fit with the exposed fingers facing away from the board. |
| D705–D708 | Everlight C2986030 | Yellow-green 0603, 2 V nominal. Each channel retains its 1 kΩ resistor. |
| L701 | Sunlord C38117 | 10 µH wirewound. The V2 panel schematic on page 8 labels L1 as 10 µH / 1 A. |

At 3.3 V and an assumed forward voltage of 2.0 V, the ideal LED current is 1.3 mA per channel. The actual register output voltage and the LED curve set the operating point. Measure the drop across each resistor for the current and compare visible brightness through the closed cover.

### Power transitions

| State | Panel service and application responsibilities |
|------------|----------------------------------------------------|
| Cold boot | Park the outputs low and disable internal pulls on BUSY and MISO. The GPIO5 button remains available while +3V3 is present. |
| Wake | Enable GPIO38. After a 5 ms settling delay, deselect both SPI devices, clock eight zero bits and pulse GPIO21. The display stays in reset until its driver takes over. |
| Status update | Shift the complete LED byte with both chip selects high. Q7 drives D705. Keep the latch low during display and SD transfers. |
| Sleep | Wait for the refresh and panel sleep sequence, flush the card, stop CAN and release the bus. Clear the LEDs, park all driven signals low, then disable GPIO38. |
| Rejected request | A busy panel or an outstanding rail user keeps the supply on. A GPIO failure requires explicit recovery. |

### Mechanical checks before bonding

Measure the flex tip, exposed copper and contact order. Hirose specifies 12.50 ± 0.07 mm width and at least 3.50 mm exposure. The panel drawing permits 12.40–12.60 mm and 3.40–3.60 mm respectively. Record insertion depth and inspect contact witness marks with the latch closed.

> The ESP-IDF component has passed host tests. Confirm the rail rise time, startup flash, key wake and off-state leakage on the assembled board.
