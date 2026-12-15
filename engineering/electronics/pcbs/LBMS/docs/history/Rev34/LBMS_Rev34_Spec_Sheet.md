# Specification sheet

## Longshot 14S9P battery management system

Revision 34 integrates cell monitoring, passive balancing, current measurement, a switched negative return and a separate charge input. This sheet describes the engineering prototype and the conditions used for analysis.

![KiCad rendering of the main PCB, component side facing the cover. The STEP assembly defines the mechanical envelope.](figures/Board.png)

| Parameter | Value | Basis |
|------------------------|-----------------------------|----------------------------------------------|
| Pack configuration | 14S9P · 126 cells | Fourteen monitored series groups. Proposed BAK 65E cells. |
| Capacity example | 58.5 Ah | Nine cells at 6.5 Ah each. Usable capacity awaits test. |
| Full voltage example | 58.8 V | Fourteen groups at 4.20 V. Cell limits require independent confirmation. |
| Discharge target | 70–80 A | Project duty requirement. Cooling and connector qualification pending. |
| Brief peak target | 150 A | 3 s is a modeled case. No 150 A timer or qualified pulse rating. |
| Charge target | 30 A | Separate high-side switch pair and 40 A branch fuse F201. |
| Main switch | Seven parallel N-MOSFETs | SP015N03BGHTO, low side. Latched control with separate reset. |
| Precharge | 2 × 33 Ω in parallel | Q506 and branch fuse F501. 16.5 Ω nominal, approximately 3.56 A initially at 58.8 V. |
| Current channel | 50 µΩ · 2.5 mV/A | Six shunts, INA241A3. Nominal 1.65 V at zero. Comparator trip near ±254 A. |

> Use these values for design review. No independent main fuse is fitted. The main switch leaves the positive path connected. Load operation and flight qualification remain open.

## Interfaces and implementation

| Subsystem | Specification |
|----------------------------|------------------------------------------------------------------------|
| Control and sensing | U401 ESP32-S3-WROOM-1-N16R8 and U101 LTC6813-1. SPI on GPIO39–42. Four external thermistor channels. |
| Balancing | Fourteen switched 33 Ω, 1 W resistor branches. Ideal 127 mA per resistor at 4.2 V. Simultaneous duty and temperatures unverified. |
| Supplies | LM5164 +5V, separate +3V3 and 3V3_SAFE LDOs, switched +3V3_P and +5V_CAN. Two MP9486 branches supply 12V_GATE_V. |
| Main PCB | 200 × 115 mm outline envelope, 1.6 mm nominal, six copper layers. Target 70 / 61 / 61 / 61 / 61 / 70 µm. Confirm stack at order. |
| Front panel | Separate 66 × 26 mm, two-layer PCB. Momentary button, four green LEDs and 2.13-inch e-paper interface. |
| Data | ADM3053 CAN interface, USB-C and microSD. Application protocol, logging and UI policy require target integration. |

### Main power and panel connectors

J35 is a Samtec ET60S-D06-0-00-D06-X-V1-S. Groups P01–P05 carry BATT−, P06 BCAN_L, P07 BCAN_H, P08 CHG_IN and P09–P12 BATT+_S. P05 shares the charge return. PAD1 is PACK− and PAD2 is BATT+. NT201 connects PACK− to logic ground.

J704 to J801 uses pins 1–10 in this order. +3V3_P, GND, SCK, MOSI, EPD_CS, EPD_DC, EPD_RST, EPD_BUSY, LED_LATCH and BTN_RAW. Pin 10 is active low. Check connector indexing against the drawings before making a harness.

### Cell harness by connector pin number

| Header | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|----------------|------------|------------|------------|------------|----------|--------------|------------|
| CN1 | C0 | C2 | C4 | C6 | NC | T1_S | GND |
| CN2 | C1 | C3 | C5 | C7 | NC | T2_S | GND |
| CN3 | C9 | C11 | C13 | NC | NC | T3_S | GND |
| CN4 | C8 | C10 | C12 | C14 | NC | T4_S | GND |

C0–C14 identify stack taps in increasing potential, routed through F0–F14. C0 is the bottom reference. NC positions have no assigned signal. Check JP1 and JP2 in the schematic. The table gives pin numbers, independent of mating view.

### Control timing

Start requires a fresh request. The core expects a 1–5 ms sample interval, intermediate progress, then ≤3% residual drop for ≥10 ms. New SET requires RAMP age below 380 ms. The active sequence stops on the first tick at or beyond 420 ms from RAMP entry. U509 provides a separate nominal 524 ms window. See the operating note for exceptions.
