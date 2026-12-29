# Design decisions

Decisions of the project owner. Reviewers should not list these points as open again unless there is new information.

## 29 December 2026, routing of the board

| Point | Decision | Result |
| --- | --- | --- |
| **Odd track routing**, for example PACK− at TP103 | Check the whole board and clean it up | [Rev 47](LBMS_Rev47_Changes.md), 69 places. Same circuit, same parts |
| **Junctions of tracks** | Straight trunk with square branches, otherwise a symmetric Y | [Rev 48](LBMS_Rev48_Changes.md), 89 of 140 junctions. Same circuit, same parts |
| **Inner corners of junctions** | Round them, no hard 90° corner | [Rev 49](LBMS_Rev49_Changes.md#rounded-junctions) |
| **Small pads in a track** | The track runs past the pad with a short branch to it | R526 and LED502 in [Rev 49](LBMS_Rev49_Changes.md#tracks) |
| **GND on inner layer 1** between BATT− and PACK−, held by one via | Do not fill it there | [Rev 49](LBMS_Rev49_Changes.md#gnd-on-inner-layer-1) |

## 29 December 2026, after the review of the Rev 45 firmware

| Point | Decision | Result |
| --- | --- | --- |
| **When P08 may connect** | Only while the main switch is on and conducts. The way with the main switch off is removed | Firmware [Rev 46](LBMS_Rev46_Changes.md#one-rule-for-p08) |
| **Key OFF while the plug bounces** | Key OFF always blocks | [Key OFF always blocks](LBMS_Rev46_Changes.md#key-off-always-blocks) |
| **Revision and watchdog status** | In the log on the card and in the header of the monitor image | [Smaller points](LBMS_Rev46_Changes.md#smaller-points) |
| **Forgotten pack**, last scan or a single failed scan | Stays as it is | [Left as it is](LBMS_Rev46_Changes.md#left-as-it-is) |
| **Further reviews on paper** | None before the first board was measured. A new finding counts if it changes the board or endangers the first power-up | Firmware frozen at Rev 46 |

## 28 December 2026, after the review of the Rev 44 firmware

| Point | Decision | Result |
| --- | --- | --- |
| **P08 trusts SW_STATE** | Connect only after the measured voltage, warn if both disagree | Firmware [Rev 45](LBMS_Rev45_Changes.md#p08-follows-the-measured-voltage), made stricter in Rev 46 |
| **P08 always open while locked** | No, if the main switch is measured to carry. The generator has to come back in flight | Same section |
| **Forgotten pack**, condition ends at the last moment | End the attempt, count 30 full minutes again, no counting without a valid current reference | [Rev 45](LBMS_Rev45_Changes.md#what-the-review-found) |
| **Unplugging after a restart** | 300 ms of valid readings in a row | Same table |
| **Generator after a trip in flight** | Keep it until RT101 reaches 90 °C, in place of 5 s | [Generator after a trip](LBMS_Rev45_Changes.md#generator-after-a-trip) |
| **Reading up to 5 ms old** when the main switch closes | Accepted, only the text was wrong | [Smaller points](LBMS_Rev45_Changes.md#smaller-points) |

## 28 December 2026, after the review of the Rev 43 firmware

| Point | Decision | Result |
| --- | --- | --- |
| **Start by itself** after a controller restart on the dock | Stay off until the charger was unplugged, key always works | Firmware [Rev 44](LBMS_Rev44_Changes.md#restart-of-the-controller) |
| **P08 while locked** | No new connection. A generator that was connected before an overcurrent trip in flight stays while the output stands | [Lock](LBMS_Rev44_Changes.md#lock) |
| **Low source at a full pack** | Always compare the voltages | [Source voltage](LBMS_Rev44_Changes.md#source-voltage) |
| **Old reading** when the main switch closes | Measure again directly before | Newest ADC reading, 5 ms old at most |
| **Forgotten pack** on the ground | Switch off after 30 minutes at low load, as other smart batteries do | Below 3.10 V per cell and 2 A, see [Forgotten pack](LBMS_Rev44_Changes.md#forgotten-pack) |

## 28 December 2026, after the review of Rev 42

| Point | Decision | Result |
| --- | --- | --- |
| **Order on the dock** with the aircraft off | Main switch first, then P08. The aircraft switches on before charge current flows | Firmware [Rev 43](LBMS_Rev43_Changes.md#p08-with-the-main-switch-off) |
| **51 V source** accepted with the main switch off | Correct the reading | Voltage across the main switch is subtracted. The source is measured during precharge, a wrong one leaves the main switch off |
| **Monitor image** not recognisable | Show it | Header MONITOR BUILD on the display |
| **Board** | No change | Rev 42 files stay valid for the order. Since 29 December [Rev 49](LBMS_Rev49_Changes.md) replaces them |

## 27 December 2026, after the review of Rev 41

| Point from the review | Decision | Result |
| --- | --- | --- |
| **R208**, 75 V type with up to 114 V across it | Replace | 200 V type in the same package, see [Rev 42](LBMS_Rev42_Changes.md#r208-voltage-divider-at-p08) |
| **Source below the pack voltage** at P08 | Keep it off | Voltage comparison in the firmware |
| **F201 data** out of date | Correct the numbers | P08 runs at 20 A until the first board is measured |
| **6.8 mF** at the output not certain | Correct the note | 4.7 mF is the limit to plan with |
| **Partial short** of about 1 Ω during precharge | Stays as it is | The energy limit ends the pulse, the main switch stays off |
| **Paste opening** of F201 | Stays as it is | No change |

## 27 December 2026, after the review of Rev 40

| Point from the review | Decision | Result |
| --- | --- | --- |
| **USB-C J401**, 0.20 mm rings on 2 oz copper | Not a problem. The connector has been manufactured with this footprint before | Footprint and connector stay |
| **Q201/Q202**, 100 V | Look for a 150 V replacement | 135 V part in Rev 41. The 150 V part gets too hot at 30 A, see [Rev 41](LBMS_Rev41_Changes.md#charge-mosfets) |
| **35 A limit** sees the net pack current only | No action for now | Comment in the code corrected. The source on P08 limits its own current |
| **Precharge** into a short while the controller hangs | Not critical, stays as it is | No hardware change. The firmware detects a plain short after 20 ms |
| **Key OFF** at 80 A if P08 is not seen open | Not critical | One extra check in the firmware |
| **No main fuse** | The MOSFET cutoff is sufficient | Hardware overcurrent trip at ±254 A |
| **USB ground** can bridge the low-side switch | BMS and flight controller are not expected to be connected to the same laptop | No change |

## Earlier decisions that still apply

| Point | Decision |
| --- | --- |
| Voltage and temperature | Never open the main switch in flight. The BMS raises an alarm and the flight controller lands. On the ground a [forgotten pack](LBMS_Rev44_Changes.md#forgotten-pack) is switched off |
| Overcurrent | The hardware trip at ±254 A is the fuse. A real fuse would be too large |
| Charging | Over the main MOSFETs, where the charger ends the charge itself, or over P08. The main switch may be on while P08 charges |
| Avionics | Run from the pack, 15 W during the start |
| CAN | 1 Mbit/s |
