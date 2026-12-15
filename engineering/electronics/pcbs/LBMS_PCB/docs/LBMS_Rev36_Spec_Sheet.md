# Specification sheet

## Longshot 14S9P battery management system

The Longshot 14S9P BMS integrates cell monitoring, passive balancing, bidirectional current sensing and voltage-qualified precharge. It supports Tattu charging through the main terminals and a separately switched auxiliary input.

![Main board viewed from the cover side. Rev. 34 mechanical reference.](figures/Board.png)

| Parameter | Value | Design |
|------------------------|---------------------------|------------------------------------------------|
| Pack configuration | 14S9P · 126 cells | 14 groups of 9 BAK 65E cells. |
| Nominal capacity | 58.5 Ah | 9 × 6.5 Ah in parallel. |
| Full charge voltage | 58.8 V | 14 × 4.20 V in series. |
| Discharge target | 70–80 A | Normal flight load. |
| Peak current target | 150 A | Short climbs. Thermal model uses a 3 s pulse. |
| Tattu charging | 60–80 A target | J35 main contacts. Full gate drive required. The charger terminates current. |
| Auxiliary input | 30 A target | P08 · CHG_IN. Q201/Q202 cutoff via CHG_EN. F201 · 40 A. |
| Main switch | Seven parallel N-MOSFETs | SP015N03BGHTO bank in the negative return. A hardware latch holds the ON command. |
| Precharge | 16.5 Ω · 3.56 A initial at 58.8 V | Q506 and fuse F501 feed two 33 Ω resistors in parallel. |
| Current sensing | 50 µΩ · 2.5 mV/A | INA241A3. TP201 reads 1.650 V at zero and 1.450 V at 80 A net charge. |
| Overcurrent trip | ±254 A nominal | U203 window thresholds at 1.015 V and 2.285 V on I_SENSE. |

> U203 resets the main latch on overcurrent. Body diodes can still carry charge current. The main circuit has no separate fuse. Validate the Tattu target on the assembled pack.

## Interfaces and implementation

| Subsystem | Specification |
|----------------------------|------------------------------------------------------------------------|
| Control and sensing | U401 ESP32-S3-WROOM-1-N16R8 and U101 LTC6813-1. SPI on GPIO39–42. Four external cell NTCs plus RT101 and RT102 on LTC GPIO4 and GPIO5. |
| Balancing | Fourteen switched 33 Ω, 1 W resistor branches. Ideal 127 mA per resistor at 4.2 V. |
| Supplies | LM5164 +5V, separate +3V3 and 3V3_SAFE LDOs, switched +3V3_P and +5V_CAN. Two MP9486 branches supply 12V_GATE_V. |
| Main PCB | 200 × 115 mm outline envelope, 1.6 mm nominal, six copper layers. Target 70 / 61 / 61 / 61 / 61 / 70 µm. |
| Front panel | FP154-D4 · 48.00 × 52.58 mm · 2 layers. Four LEDs, momentary switch and 1.54-inch monochrome e-paper, 200 × 200 pixels. |
| Data | ADM3053 CAN interface, USB-C and microSD. |

### Battery drain with no external load

At 50.4 V, the estimated electronics draw is 0.52 mA in deep sleep and 3.87 mA in awake IDLE. In STORAGE, allow 6.1 µA typical for U101 plus board leakage. See Operating Behavior, page 9, for monthly drain and assumptions. Deep sleep requires firmware integration.

### Main power and panel connectors

J35 is a Samtec ET60S-D06-0-00-D06-X-V1-S. P09–P12 (BATT+_S) and P01–P05 (BATT−) serve the aircraft and Tattu charger. P08 (CHG_IN) uses P05 as the common return. P06 and P07 carry BCAN_L and BCAN_H. PAD1 is PACK−. PAD2 is BATT+. NT201 joins PACK− to logic ground.

J704 to J801 uses pins 1–10 in this order. +3V3_P, GND, SCK, MOSI, EPD_CS, EPD_DC, EPD_RST, EPD_BUSY, LED_LATCH and BTN_RAW. Pin 10 is active low. Pin 1 supplies the panel.

### Cell harness by connector pin number

| Header | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|----------------|------------|------------|------------|------------|----------|--------------|------------|
| CN1 | C0 | C2 | C4 | C6 | NC | T1_S | GND |
| CN2 | C1 | C3 | C5 | C7 | NC | T2_S | GND |
| CN3 | C9 | C11 | C13 | NC | NC | T3_S | GND |
| CN4 | C8 | C10 | C12 | C14 | NC | T4_S | GND |

C0–C14 identify stack taps in increasing potential, routed through F0–F14. C0 is the bottom reference. NC positions have no assigned signal. The table follows schematic pin numbers.

### Control timing

For ON or OFF, tap for 50–500 ms, release, then start a 2 s hold within 2 s. Local OFF works independently of the flight controller and can cut propulsion. A single tap emits a status event. Sample interval is 1–5 ms. Switch drop must pass through 15–75% of pack voltage, then remain ≤3% for ≥10 ms across at least three samples. New SET requires RAMP age below 380 ms. The active sequence stops on the first tick at or beyond 420 ms from RAMP entry. U509 provides a separate nominal 524 ms window.
