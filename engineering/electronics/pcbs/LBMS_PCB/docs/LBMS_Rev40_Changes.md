# LBMS_PCB Rev 40 · changes from Rev 39

> [LBMS_Rev41_Changes.md](LBMS_Rev41_Changes.md) changes the MOSFETs of the charge switch, the RT102 limit (85 °C instead of 100 °C), the key check without a confirmed open port and the parts supply. [LBMS_Rev42_Changes.md](LBMS_Rev42_Changes.md) keeps sources more than 3 V below the pack off P08.


22 December 2026. Bench prototype, not built yet. Read this after the [Rev 39 note](LBMS_Rev39_Changes.md). The points come from a comparison with the small board LBMS_TP_PCB A17 and were checked against the data sheets and the Rev 39 sources. The flight rule is unchanged: the BMS never opens the main switch because of voltage or temperature.

## Key OFF under load

| Pack current, either direction | Key OFF |
| --- | --- |
| below 5 A | switches off |
| 5 A and more | refused, P08 closes again |
| no valid reading for 1 s | switches off |

A generator on P08 can hide the load, so the firmware opens P08 first and waits for two new cell scans. That takes 0.2 to 0.3 s. Avionics alone draw about 0.3 A and do not block the key. An aircraft that glides with stopped motors is not protected by this rule.

After a trip or a failed start the controller is locked. The first tap-and-hold now clears the lock and does nothing else. The second one starts with all checks. Before, only a restart of the controller cleared it.

## Generator on P08

Rev 39 opened P08 for 100 ms every 10 s when no current flowed into the pack. In flight the pack usually delivers current, so a generator would have been cut off again and again.

- With the main switch on, the firmware looks once, 10 s after the last charge current. If the source is still there, P08 stays closed until charge current flowed again or the main switch was off.
- While the pack delivers 2 A or more, cell voltage, cell temperature and sensor faults do not open P08. Below 2 A they apply as before. The temperature window is checked for a start and while more than 0.5 A flows into the pack.
- RT102 above 100 °C and lost cell data open P08 always.
- More than 35 A into the pack for 1 s opens P08 for a minute. Charging over the main terminals is not affected.

If the generator is unplugged after that one look, the P08 contact stays at pack voltage until the main switch was off.

## Other firmware changes

| Point | Rev 39 | Rev 40 |
| --- | --- | --- |
| Stalled task | nothing | restart after 5 s, main switch stays on, reset reason in the log |
| CAN rate | 500 kbit/s | 1 Mbit/s |
| Charge temperature | 0 to 45 °C | 3 to 42 °C |
| Charge end | 4.21 V | 4.21 V, not changed |
| First power-up | normal image only | second image with every power output low |

The 500 kbit/s setting was a mistake in the earlier revisions, 1 Mbit/s is the specified rate. Details: [firmware](../firmware/README.md).

## Circuit

| Change | Reason |
| --- | --- |
| R15 + F15 and R16 + F16 replace the solder bridges JP1 and JP2, 2.2 Ω and 0.5 A each | The bridges tied the sense wires C0 and C14 straight to the pack copper. With a loose busbar the pack current would have run through a sense wire |
| R195, R196, C176: half of 3V3_SAFE to LTC6813 GPIO9 | The current amplifier uses the same reference. 1 % drift of 3V3_SAFE looked like 6.6 A before, now it cancels out |
| R193, 100 Ω between IPB and IMB of the LTC6813 | The data sheet asks for it when the second isoSPI port is not used |
| R194, 10 kΩ from LTC_CSB to +3V3 | The LTC6813 stays deselected while the ESP32 starts |
| R406 and R407, 33 Ω in SCK and MOSI | Damping at the source for the line to the front panel and the card |
| C612 to C614, C624, C625: 100 nF and 10 nF at pins 6, 8, 12 and 19 of the CAN transceiver | The data sheet asks for them. The 4.7 µF and 10 µF parts did not replace the small ones. C616 with 10 µF stays at pin 8 |
| C314 from 10 nF to 1 µF | Bridges contact bounce of the storage switch SW301 |

466 schematic entries, 1,402 pin assignments. Only the nets in this table changed against Rev 39.

## Layout

- R15, F15, R16 and F16 sit at the outer ends of the board on the lid side, next to the old bridges.
- The small CAN capacitors sit directly at the pins. C612 and C614 no longer need vias through the board. R607 moved 0.9 mm for C625.
- The reference divider sits next to the LTC6813. Its supply runs from the 3V3_SAFE via at the current amplifier on In2, next to I_SENSE.
- R406 and R407 sit in line between the ESP32 and J704. The pin names of J704 moved 0.8 mm.
- C192 moved 0.5 mm and one GND via went with it, to let the new reference out of pin 47.

**Not adopted:** a general 0.5 mm distance between pack voltage and logic. The smallest distance today is 0.2 mm, at the pads of U201, U101 and between tracks. IPC-2221 asks for 0.13 mm at 51 to 100 V on coated outer layers and 0.1 mm on inner layers. Coat the assembled board around U201 and U101 instead.

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning as in Rev 39 |
| verify.py | pass |
| Track audit of the changed areas | no width change without a branch, no dead tracks outside a pour of the same net |
| New parts against pack and lid model | 0 collisions. R15 and R16 are 2.2 mm high and 3.3 mm away from the cover, F15 and F16 4.5 mm. Everything new on the pack side is flatter than or as flat as its neighbours |
| Firmware host tests | 53 pass lines, 114 script checks |
| Firmware image in QEMU | start, OFF refused at 40 A with and without a generator, landing alarm, OFF at 0.3 A, automatic start while charging, restart after a stalled task ([log](../firmware/emulator/run.txt)) |

The emulator uses a model of the board. Nothing here has run on hardware.

## Parts supply

No new part needs a pre-order. The scarcest is CMB02070X2208JB200 with 784 pcs, two per board. [Parts_availability_2026-12-22.csv](../manufacturing/Parts_availability_2026-12-22.csv) holds stock, price and quantity for five boards.

| State | Parts |
| --- | --- |
| Ordered through JLCPCB global sourcing, 10 pcs each | J35 (expected 8 January), D520/D522 PTVS2-066C-H and U509 LTC6993 (expected 11 January) |
| In two JLCPCB carts, not paid | U101 LTC6813 and the shunts RS201 to RS206, for this board and the A17 together. The carts hold 150 shunts, 136 were free |
| Watch | MP9486GN-Z, F201, R529/R530, TLV810EA29, ACT45B, SN74LVC2G02 |

## Open points

Those of the [Rev 38 note](LBMS_Rev38_Changes.md#open-points), and:

1. Test key OFF on the bench at 4.9 A and 5.1 A, and with a source on P08.
2. Run a generator for more than a minute with the main switch on. P08 must open once at most.
3. Provoke a stalled task on hardware. The emulator could only show the software version of the watchdog.
4. Set the current offset at 0 A again, the zero point works differently now.
5. All CAN nodes have to run at 1 Mbit/s.
