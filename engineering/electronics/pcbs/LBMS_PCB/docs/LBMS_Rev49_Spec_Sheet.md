# Specification sheet

> Rev 49 board, Rev 46 firmware. History of each change: [Rev37](LBMS_Rev37_Changes.md) · [Rev38](LBMS_Rev38_Changes.md) · [Rev39](LBMS_Rev39_Changes.md) · [Rev40](LBMS_Rev40_Changes.md) · [Rev41](LBMS_Rev41_Changes.md) · [Rev42](LBMS_Rev42_Changes.md) · [Rev43](LBMS_Rev43_Changes.md) · [Rev44](LBMS_Rev44_Changes.md) · [Rev45](LBMS_Rev45_Changes.md) · [Rev46](LBMS_Rev46_Changes.md) · [Rev47](LBMS_Rev47_Changes.md) · [Rev48](LBMS_Rev48_Changes.md) · [Rev49](LBMS_Rev49_Changes.md).

## Longshot 14S9P battery management system

The Longshot 14S9P BMS integrates cell monitoring, passive balancing, bidirectional current sensing and voltage-qualified precharge. It supports Tattu charging through the main terminals and a separately switched auxiliary input.

![Main board viewed from the cover side. Rev 49, KiCad 10 render.](figures/LBMS_PCB_Rev49_bottom.png)

| Parameter | Value | Design |
|------------------------|---------------------------|------------------------------------------------|
| Pack configuration | 14S9P · 126 cells | 14 groups of 9 BAK 65E cells. |
| Nominal capacity | 58.5 Ah | 9 × 6.5 Ah in parallel. |
| Full charge voltage | 58.8 V | 14 × 4.20 V in series. |
| Discharge target | 70–80 A | Normal flight load. |
| Peak current target | 150 A | Short climbs. Thermal model uses a 3 s pulse. |
| Tattu charging | 60–80 A target | J35 main contacts. Full gate drive required. The charger terminates current. |
| Auxiliary input | 30 A target · 20 A until measured | P08 · CHG_IN. Q201/Q202 IPT020N13NM6, 135 V, cutoff via CHG_EN. F201 · 40 A. D523 SMBJ64CA surge clamp. Opens at RT102 85 °C. |
| Main switch | Seven parallel N-MOSFETs | SP015N03BGHTO bank in the negative return. A hardware latch holds the ON command. SMF13CA gate clamps, 470 Ω per gate. |
| Precharge | 7.87 Ω path · 7.5 A initial at 58.8 V | Q506 and fuse F501 feed two 3.9 Ω SMW3 resistors in series. Output capacitance up to 4.7 mF, running load up to 15 W at 36 V. |
| Current sensing | 50 µΩ · 2.5 mV/A | INA241A3, SOT-23-8. TP201 reads 1.650 V at zero and 1.450 V at 80 A net charge. The ESP32 measures against half of 3V3_SAFE on LTC6813 GPIO9, so supply drift cancels. |
| Overcurrent trip | ±254 A nominal | U203 window thresholds at 1.015 V and 2.285 V on I_SENSE. |

> U203 resets the main latch on overcurrent. Body diodes can still carry charge current. The main circuit has no separate fuse. The BMS never opens the main switch because of voltage or temperature, it only reports. Validate the Tattu target and the P08 current on the assembled pack.

## Interfaces and implementation

| Subsystem | Specification |
|----------------------------|------------------------------------------------------------------------|
| Control and sensing | U401 ESP32-S3-WROOM-1-N16R8 and U101 LTC6813-1. SPI on GPIO39–42. Four external cell NTCs plus RT101 and RT102 on LTC GPIO4 and GPIO5. |
| Balancing | Fourteen switched 33 Ω, 1 W resistor branches. Ideal 127 mA per resistor at 4.2 V. C0 and C14 reach the pack through 2.2 Ω fused resistors R15/F15 and R16/F16. |
| Supplies | LM5164 +5V, separate +3V3 and 3V3_SAFE LDOs, switched +3V3_P and +5V_CAN. Two MP9486 branches supply 12V_GATE_V. |
| Main PCB | 200 × 115 mm outline envelope, 1.6 mm nominal, six copper layers. Target 70 / 61 / 61 / 61 / 61 / 70 µm. |
| Front panel | FP154-D4 · 48.00 × 52.58 mm · 2 layers. Four LEDs, momentary switch and 1.54-inch monochrome e-paper, 200 × 200 pixels. |
| Data | ADM3053 CAN interface at 1 Mbit/s, USB-C and microSD. Alarms and warnings in CAN frame 0x0B5. |

### Battery drain with no external load

At 50.4 V, the estimated electronics draw is 0.55 mA in deep sleep and 3.89 mA in awake IDLE. The firmware wakes every 60 s for 3 s to listen on CAN, which averages 0.92 mA, about 1.1 % of capacity in 30 days. In STORAGE, allow 6.1 µA typical for U101 plus board leakage. See [Operating Behavior](LBMS_Rev49_Operating_Behavior.md) for monthly drain and assumptions. None of this was measured yet.

A pack left switched on does not drain to zero. The output goes off after 30 minutes with a cell below 3.10 V, less than 2 A and P08 open. See [Rev 44](LBMS_Rev44_Changes.md#forgotten-pack).

### Main power and panel connectors

J35 is a Samtec ET60S-D06-0-00-D06-L-V1-S. P09–P12 (BATT+_S) and P01–P05 (BATT−) serve the aircraft and Tattu charger. P08 (CHG_IN) uses P05 as the common return. P06 and P07 carry BCAN_L and BCAN_H. PAD1 is PACK−. PAD2 is BATT+. NT201 joins PACK− to logic ground.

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

For ON or OFF, tap for 50–500 ms, release, then start a 2 s hold within 2 s. The press that wakes the board from deep sleep does not count. Local OFF works independently of the flight controller. It is refused while 5 A or more flow in either direction. After a trip or a failed start the first gesture only clears the lock. A single tap emits a status event.

Precharge: the gate supply starts 160 ms before Q506 connects the resistors. 20 ms later, 90 % or more of the pack voltage across the switch counts as a short and ends the attempt. The energy limit is 6.5 J per resistor. The drop across the switch must pass through 15–75 % of pack voltage. SET needs at most 4 V across the switch, settled within 0.5 V over 20 ms, from readings no older than 10 ms. Without progress for 250 ms the attempt ends. New SET requires RAMP age below 380 ms. The active sequence stops on the first tick at or beyond 420 ms from RAMP entry. U509 provides a separate nominal 524 ms window.

P08 connects only while the main switch conducts: latch on, gate voltage present and at most 4 V across the switch. A source more than 3 V below the pack stays off. On the dock the aircraft switches on first and P08 closes about 0.3 s later. Key OFF keeps P08 and the automatic start off until the charger was unplugged for 0.3 s. See [Rev 46](LBMS_Rev46_Changes.md#one-rule-for-p08).
