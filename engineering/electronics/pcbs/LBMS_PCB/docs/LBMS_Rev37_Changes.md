# LBMS_PCB Rev 37 · changes from Rev 36

> [LBMS_Rev38_Changes.md](LBMS_Rev38_Changes.md) replaces the parts on the precharge resistors, auxiliary charging, parts supply and open points 1 to 3.

22 December 2026. Bench prototype, not built yet. This note replaces the statements on precharge, auxiliary charging, alarm and firmware in the Rev 36 documents in this folder. Everything else there still applies.

## Circuit

| Change | Why |
| --- | --- |
| R529, R530: 33 Ω → 15 Ω (Vishay AC05, 5 W) | The avionics run from the pack and draw up to 15 W during precharge. 16.5 Ω locked out from about 2 W |
| JP1 moved behind fuse F0 | The link from sense wire C0 to PACK− was unfused |
| D523 SMBJ64CA between CHG_IN and BATT− | The charge input had no surge protection. Standoff 64 V, clamps at 103 V. Correction of 27 December 2026: the charge MOSFETs were 100 V types, not 150 V as this note said. Since [Rev 41](LBMS_Rev41_Changes.md) they are 135 V types |
| R209: 10 kΩ → 11 kΩ | A charger now wakes the ESP32 at 47.5 V instead of 52 V. 58.8 V gives 3.07 V at GPIO4 |
| C543 100 nF at ISNS_ADC (GPIO8) | The ADC input had no capacitor |
| R721, R722, R723 10 kΩ at SD_CS, MOSI, MISO | The microSD bus had no pull-ups |

455 schematic entries, 1,380 pin assignments. Three of the 1,370 earlier assignments changed (CN1.1, F0.1, JP1.1), ten are new.

## Layout

Capacitors moved to the pin they belong to. Distance from pad to pad:

| Part | Pin | Rev 36 | Rev 37 |
| --- | --- | --- | --- |
| C402 100 nF | ESP32 3V3 | 27.9 mm | 0.5 mm |
| C401 22 µF | ESP32 3V3 | 25.2 mm | 3.7 mm |
| C311 10 µF | U302 output | 13.4 mm | 2.7 mm |
| C310 1 µF | U302 input | 15.6 mm | 2.5 mm |
| C103 1 µF | LTC6813 VREG | 20.3 mm | 1.5 mm |
| C105 1 µF | LTC6813 VREF2 | 9.5 mm | 0.3 mm |
| C205 100 nF | U203 supply | 9.9 mm | 3.1 mm |
| C612 4.7 µF | U604 logic supply | 10.5 mm | 4.6 mm |
| C703 100 nF | microSD supply | 13.0 mm | 4.0 mm |
| C203 100 nF | GPIO4 | 61.1 mm | 2.3 mm |
| C528 100 nF | GPIO1 | 46.2 mm | 2.6 mm |
| C529 100 nF | GPIO2 | 40.9 mm | 4.1 mm |
| C543 100 nF | GPIO8 | none | 3.1 mm |

- New +3V3 area on In2 under the ESP32 and its regulator.
- Precharge path up to 0.6 mm wide. About 20 mm of 0.25 to 0.3 mm remain where it passes other parts, the longest piece is under 6 mm.
- The copper of the four pack nets is the same as in Rev 36 except for 1 mm² of PACK− on F.Cu. The Rev 36 current and thermal results still apply.
- D523 sits next to J35 on the component side. The fit test against the pack model finds no collision.
- Outline, holes and connectors are unchanged. The pack STEP in front_panel/CAD still shows the Rev 36 board.

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning |
| verify.py | pass |
| Thin copper | no piece under 0.09 mm on any layer |
| Fit test, 1,528 board solids against pack and lid | 0 collisions |

The one warning is "copper sliver, In2.Cu". KiCad reports it without a position. A geometric search over all six layers finds no such piece, so it looks like a rounding effect in the checker. Correction: it was a real filler of 0.01 mm² at a via, removed in [Rev 47](LBMS_Rev47_Changes.md).

BATT− keeps 1 mm to other tracks and pads. Copper pours are not part of that rule, the gap from BATT− to a neighbouring pour is 0.25 mm. That is now written in the design rules file.

## Precharge with a running load

The switch closes when the remaining drop is at most 4 V and has settled. Largest load that starts with up to 4.7 mF, resistors ±5 %, gate supply delay up to 150 ms:

| Pack | Load |
| --- | --- |
| 58.8 V | 26 W |
| 50.4 V | 22 W |
| 42 V | 18.5 W |
| 36 V | 15.5 W |

At 8 mF the margin is gone with a slow gate supply. Keep the load capacitance at 4.7 mF or less, see the [correction in Rev 42](LBMS_Rev42_Changes.md#corrections). Details in [the firmware notes](../firmware/README.md) and [loaded_start.csv](../simulation/supply/loaded_start.csv).

## Firmware

First version that covers the whole board: key, precharge, alarm on CAN, auxiliary charge port, display, LED bar, microSD log, sleep. The alarm only reports, the BMS never opens the main switch because of voltage or temperature. See [firmware](../firmware/README.md).

## Open points

1. **Auxiliary charging with the main switch off.** The charger current returns through the body diodes of the seven main MOSFETs, about 0.8 W per ampere, 24 W at 30 A. The Rev 36 board model gives about 5 K per watt in still air (38 K at 80 A and roughly 7.5 W), so 24 W would mean about 120 K. An estimated 10 to 15 A is sustainable. The firmware stops charging at 90 °C on RT101. For 30 A the main switch has to be on. The key sequence works while charging.
2. R529 and R530 have no LCSC number yet. They are standard Vishay parts, order them separately.
3. D520 and D522 (C6630092): stock at JLCPCB not confirmed.
4. Vias have a 0.15 mm annular ring on 2 oz copper. Confirm with the fabricator.
5. J35 pins sit in solid copper on up to six layers. Plan preheating.
6. Single points that switch the output off in flight: F301, SW301, the 5 V converter U301 and the regulator U508. Any of them ends the latch supply. Not changed in this revision.
7. The flight controller has to turn CAN frame 0x0B5 into a landing.
