# LBMS_PCB Rev 38 · changes from Rev 37

> [LBMS_Rev40_Changes.md](LBMS_Rev40_Changes.md) changes the charging rules of P08, key OFF and the CAN rate described here. [LBMS_Rev41_Changes.md](LBMS_Rev41_Changes.md) stops precharge into a shorted output after 20 ms instead of 30 ms.
> [LBMS_Rev39_Changes.md](LBMS_Rev39_Changes.md) replaces the parts supply list and the layout notes on the main switch.

22 December 2026. Bench prototype, not built yet. Read this after the [Rev 37 note](LBMS_Rev37_Changes.md). It replaces what that note says about the precharge resistors, auxiliary charging, parts supply and open points 1 to 3.

## Parts

| Change | Why |
| --- | --- |
| R529, R530: two 15 Ω AC05 in parallel → two 3.9 Ω TE SMW33R9JT in series (C2092914) | Smaller, SMD, in stock. The AC05 (C1364893) has no stock at JLCPCB |
| U201: INA241A3 in VSSOP-8 → SOT-23-8, INA241A3IDDFR (C6051860) | The VSSOP-8 version is sold out. Same chip, same pin order |
| Q111 to Q124 now C2939946, D111 to D124 now C2986059 | Same parts under a JLCPCB number that has stock |
| R303 now C23166, R305 now C247373, R551 now C185315 | Same value, tolerance and size, the old numbers are nearly or fully sold out |

455 schematic entries, 1,380 pin assignments. Two pins changed net: R529.1 and R530.2 now meet at PRECHARGE_MID.

## Precharge resistors

| | Rev 37, AC05 15 Ω | Rev 38, SMW3 3.9 Ω |
| --- | --- | --- |
| Body | 7.5 mm diameter, 18 mm long, leads on 24 mm | 10.5 × 5.5 × 5.0 mm, SMD |
| Path with MOSFET and fuse | 7.57 Ω | 7.87 Ω |
| Peak power per resistor at 58.8 V | 226 W | 218 W |
| Allowed time at that power | about 30 ms | about 32 ms |
| Energy per resistor, 4.7 mF | 4.0 J | 4.0 J |

The allowed times are read from the pulse diagrams: Vishay document 28730 for 11 Ω, regular pulses, and TE document 1773242 for the 3 W size, 1,000 pulses with at most 5 % resistance change. TE marks its diagram as reference only. At this pulse length the small part is as good as the large one.

**Correction to Rev 37.** That note accepted 52 J per resistor at a shorted output and compared it with the 5 s overload rating. The comparison does not hold for a pulse of 250 ms. At full short-circuit power either resistor may only be loaded for about 30 ms. The firmware now ends the pulse in that time.

One resistor open means no precharge at all, the firmware then locks and says so. If the ESP32 hangs with a shorted output in the same moment, only the 524 ms hardware window ends the pulse. The resistors will not survive that. Their housing is flame-retardant, UL94 V-0.

## Precharge sequence

1. The gate supply starts 160 ms before the resistors are connected. Its converters need 48 to 72 ms in the supply study. The voltage across the switch then shows from the first millisecond whether current flows.
2. The firmware adds up the energy in the resistors and stops at 6.5 J per resistor. A shorted output is off after 30 ms at 58.8 V. 4.7 mF needs 4.0 J.
3. The other limits stay: drop at most 4 V and settled, 250 ms without progress, last switch-on at 380 ms, end at 420 ms.
4. A late software tick or a missing sample before the switch closes ends the attempt without locking. The next try works. After that point the latch feedback decides.

Largest load that starts with up to 4.7 mF, resistors ±5 %, gate supply delay up to 150 ms:

| Pack | Load |
| --- | --- |
| 58.8 V | 26 W |
| 50.4 V | 22 W |
| 42 V | 18 W |
| 36 V | 15 W |

6.8 mF still starts at a full pack without load in this simulation, 8 mF is refused. Plan with 4.7 mF, see the [correction in Rev 42](LBMS_Rev42_Changes.md#corrections). Values in [loaded_start.csv](../simulation/supply/loaded_start.csv).

## Auxiliary charging

![Charge current loop](figures/Charge_loop.png)

> With the main switch off, [Rev 43](LBMS_Rev43_Changes.md#p08-with-the-main-switch-off) starts the aircraft first and closes P08 after it.

The charger minus and the output share BATT−. The charge current therefore passes the main MOSFETs on its way back to the charger. With the main switch off it uses their body diodes.

- The firmware switches the main switch on as soon as more than 2 A of charge current flows. All start conditions of the key sequence apply. The output is already at pack voltage at that point, so there is no inrush.
- If the main switch does not come on within 5 s, charging stops and tries again after 60 s. Below 2 A charging may continue through the diodes, that is at most 1.6 W.
- The main switch stays on after the charger is unplugged. Only the key switches it off. The aircraft may be leaving the dock at that moment.
- Key OFF during charging also opens the charge switch. It stays open until the charger was unplugged or the output is switched on again.

**The propulsion is live on the dock.** With the main switch off, the output is live during charging as well, but only the charger can feed it. With the main switch on, the full pack current is available. The flight controller has to keep the motors disarmed while docked.

## Layout

- R529 and R530 sit side by side in the place of the old R529. The place of the old R530 is free.
- The two resistors are joined by 2 mm of copper. The branch to the old R530, 25 to 30 mm of track each way, is gone.
- U201 moved by 0.9 mm. Both sense lines now run side by side from the pins.
- The copper of the four power nets differs only around the two resistors, by less than 1 % per layer and outside the load current path. The Rev 36 current and thermal results still apply.
- 1,180 vias of 0.30 mm, two more than before.

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning as in Rev 37 |
| verify.py | pass |
| Changed parts against pack and lid model | 0 collisions, 2.0 mm to the nearest housing part. The other parts did not move since the full test in Rev 37 |
| Firmware host tests | 47 pass lines |
| Firmware image in QEMU | start, alarm, OFF, automatic start during charging, OFF during charging, new charger |

## Parts supply

Read at JLCPCB on 22 December 2026, nothing ordered. Full list with prices: [Parts_availability_2026-12-22.csv](../manufacturing/Parts_availability_2026-12-22.csv). For five sets:

| Action | Parts |
| --- | --- |
| Pre-order now | D520/D522 PTVS2-066C-H, CN1 to CN4 SM07B-GHS-TB, J35 Samtec ET60S (not in the JLCPCB library) |
| Buy into the parts library now | U101 LTC6813 (98 left), U509 LTC6993 (69 left), RS201 to RS206 shunts (136 left, 30 needed) |
| Watch | MP9486GN-Z, F201, R529/R530, TLV810EA29, ACT45B, SN74LVC2G02 |

## Open points

1. The flight controller has to turn CAN frame 0x0B5 into a landing, and keep the motors disarmed while docked.
2. Vias have a 0.15 mm annular ring on 2 oz copper. Confirm with the fabricator.
3. J35 pins sit in solid copper on up to six layers. Plan preheating.
4. Single points that switch the output off in flight: F301, SW301, the 5 V converter U301 and the regulator U508. Not changed.
5. Measure the first precharge pulse and the resistor temperature on the bench, start with 1 mF.
