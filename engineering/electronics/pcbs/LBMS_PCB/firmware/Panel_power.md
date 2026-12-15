# FP154-D4 peripheral power service

The ESP-IDF component in longshot_button includes longshot_panel.c and longshot_panel.h. A single power-manager task owns the peripheral rail. The 2 ms button timer continues to publish LS_STATUS and power events without blocking on the display. The source project contains the control component and host tests. The product application supplies the bus lock, SD and CAN shutdown, display driver, state-of-charge mapping and wake policy.

## Ownership and startup

Call longshot_panel_init() at cold startup before any SPI, CAN or card driver uses +3V3_P. The call expects the rail to be idle. It configures the GPIO outputs low before it disables U304 and removes internal pulls from GPIO14 and GPIO47. R315 provides a pull-down on PERIPH_EN. Do not have a second initialization routine energize the rail independently.

From the parked state, call longshot_panel_wake(). The service asserts GPIO38, waits 5 ms, raises both chip selects, shifts eight zero bits MSB first, then pulses LED_LATCH. The 5 ms settling delay is a starting value for the bench. Measure the rise at J801.1 over the intended load range. The service leaves GPIO13 low. The display task must complete the controller reset and initialization before refreshing the panel.

OE is tied to ground and SRCLR is high. A transient indication is possible before the first latch event. Clearing the shift stage alone would leave the output latch unchanged. The service clocks and latches a complete byte. Keep all external pull-ups on the switched domain and check behavior during reset, before firmware can own the pins. Hardware blanking would require an OE circuit.

| GPIO | Signal | While powered down | During LED write |
| --- | --- | --- | --- |
| 38 | PERIPH_EN | Low | High |
| 9, 10 | SCK, MOSI | Low | Eight rising edges, MSB first |
| 21 | LED_LATCH | Low | One rising edge after bit 8 |
| 11, 48 | EPD_CS, SD_CS | Low | Both high before first clock |
| 12, 13 | EPD_DC, EPD_RST | Low | Held by display driver after wake |
| 14, 47 | EPD_BUSY, SPI_MISO | Inputs without pulls | Inputs without pulls |

## LED writes and bus handoff

The implementation clocks the register in GPIO mode. Serialize every request with the bus owner. Complete queued transfers and detach any SPI peripheral routing before returning the bus pins to GPIO mode. Restore the SPI configuration before giving the bus back. Hold LED_LATCH low during all display and card transfers. Do not call the panel API from an ISR, an ESP timer callback or concurrent tasks.

| Mask | Shifted byte | Output | Channel |
| --- | --- | --- | --- |
| 0x01 | 0x80 | Q7 | D705 and R703 |
| 0x02 | 0x40 | Q6 | D706 and R704 |
| 0x04 | 0x20 | Q5 | D707 and R705 |
| 0x08 | 0x10 | Q4 | D708 and R706 |

Combine the low four mask bits to light multiple LEDs. longshot_panel_leds(0x00) blanks the bar. The service rejects larger masks. For LS_STATUS, enqueue a status request from the button callback. The power owner wakes the domain if parked, writes the desired mask and arranges a screen update as needed.

## Sleep and failure handling

GPIO38 also powers the microSD socket and the logic side of U604. The application must keep the rail on while any user needs it. Wait for refresh completion, send panel sleep commands as required, flush and unmount the card and stop CAN. Disable the separate CAN supply and park its I/O according to the transceiver requirements. Finish and release all SPI traffic before requesting shutdown. If BUSY remains asserted, log a timeout and keep power available for diagnosis.

Pass an ls_panel_idle snapshot with the four independent acknowledgements to longshot_panel_sleep(). The caller holds the lock across the entire call. BUSY is also sampled at entry and after the blanking write. On acceptance the service clears the LED byte, drives the serial, latch and panel control lines low and deasserts GPIO38 last. Verify that sleep pin retention and any bootloader actions preserve these levels on the actual ESP32-S3. SW701 uses the main logic rail independently.

Check every return code. A refused shutdown leaves the domain energized. On a GPIO failure the service enters LS_PANEL_FAULT, attempts to stop serial activity and inhibits normal writes. Verify rail state and investigate the fault before explicitly calling longshot_panel_recover() with fresh acknowledgements. A successful recovery returns the service to LS_PANEL_PARKED. The service does not touch the main output latch or the charging controls.

Run sh firmware/check.sh from the archive root for host tests. test_panel.c exercises the actual component source against mocked GPIO and delays. Target build, driver handoff, deep-sleep retention, leakage and optical behavior require the integrated application and a physical board.
