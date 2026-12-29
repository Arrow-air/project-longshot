# LBMS_PCB Rev 39 · changes from Rev 38

> [LBMS_Rev40_Changes.md](LBMS_Rev40_Changes.md) replaces the parts supply list. Layout notes here still apply.

22 December 2026. Bench prototype, not built yet. Read this after the [Rev 38 note](LBMS_Rev38_Changes.md). Circuit and firmware are unchanged, all 1,380 pin assignments are the same.

## Main switch layout

The gate resistors and clamps sat between the busbar and the source pads of the MOSFETs. Together with the diagonal gate track they closed off most of the source copper on both outer layers. On In3 the common gate line cut the PACK− copper from side to side.

| | Rev 38 | Rev 39 |
| --- | --- | --- |
| Gate parts of Q504, Q505, Q507 to Q510 | in front of the source pads | upright in the gap between two MOSFETs, right below the gate pin |
| Gate clamps D504, D505, D508 to D511, D514, D519 | SMBJ13CA, SMB | SMF13CA, SOD-123FL (C19077508) |
| Common gate line SWITCHED_GATE_V on In3 | across the PACK− copper | in the empty 3 mm gap between BATT− and PACK− |
| Gate links of Q504 and Q505 on In3 | two tracks across the current | removed |

The SMF13CA has the same 13 V stand-off, 14.4 to 15.9 V breakdown and 21.5 V clamp voltage. It takes 9.3 A instead of 27.9 A in a 10/1000 µs pulse. Each gate is driven through 470 Ω.

D504 of Q501 moved in the same way. Its gate line now runs on B.Cu below the TVS area, where no MOSFET source is fed.

Copper mesh of both boards, 0.25 mm grid, 150 A, x from 205 to 244 mm:

| | Rev 38 | Rev 39 |
| --- | --- | --- |
| PACK− copper from the busbar bolts to all sources | 27.5 µΩ | 22.2 µΩ |
| Current towards the sources on B.Cu | 10 A | 26 A |
| Current towards the sources on In3 | 2 A | 15 A |
| Highest current density on B.Cu in front of the sources | 39 A/mm² | 21 A/mm² |
| PACK− copper loss | 0.67 W | 0.55 W |

The total drop at 150 A changes little, 111.1 to 110.2 mV, because the MOSFETs, shunts and contacts dominate it. All values: [dc_compare_rev38_rev39.csv](../analysis/rev39/dc_compare_rev38_rev39.csv). Calculated, not measured.

## Track widths

- The precharge path Net-(F501-Pad2) is 0.6 mm wide from the fuse to R530. Before, it narrowed to 0.25 or 0.3 mm in four places. It carries about 7.5 A during precharge.
- For this R102 moved 0.25 mm, three vias moved by up to 0.2 mm, and the PACK− link of LED503 went from B.Cu to In3.
- A dead GND track next to it is gone, as is a second short one on the top side.
- CAN_RX, CAN_TX, ISNS_P, the LED503 line, the U203 threshold line, both 12 V gate supply branches and the VBAT_SW link on In3 now keep one width. Thin sense taps from a wide track stay as they are.
- 44 corners that were still sharp are rounded.

## Cell connectors

CN1 to CN4 are now XUNPU WAFER-GH1.25-7PWB (C3029382). The drawing shows the land pattern of the JST SM07B-GHS-TB, so the footprint did not change. The header is 4.35 mm high, the JST one 4.25 mm. The housing cover is 1.8 mm from the closest connector in the 3D model. Plug one JST GH housing into a sample before the harness is made.

## Checks

| Check | Result |
| --- | --- |
| ERC, all severities | 0 |
| DRC with refill and schematic parity | 0 errors, 0 open connections, 0 parity, 1 warning as in Rev 38 |
| verify.py | pass |
| Track audit of the whole board | no width change without a branch, no dead tracks outside a pour of the same net, no sharp corners |
| Changed parts against pack and lid model | 0 collisions. All moved parts are no taller than the ones they replace. The cover is 1.8 mm from CN1 and CN4, the pack 3.0 mm from D509 |

The firmware was not touched. Its Rev 38 test results still apply.

## Parts supply

Read at JLCPCB on 22 December 2026, for five sets. Full list: [Parts_availability_2026-12-22.csv](../manufacturing/Parts_availability_2026-12-22.csv).

| State | Parts |
| --- | --- |
| Ordered through JLCPCB global sourcing, 10 pcs each | J35 (expected 8 January), D520/D522 PTVS2-066C-H and U509 LTC6993 (expected 11 January) |
| In the parts cart, not paid | 5 × U101 LTC6813, 30 × RS201 to RS206 |
| Not needed any more | the pre-order of JST SM07B-GHS-TB |
| Left over | 10 × INA241A3QDGKRQ1, VSSOP-8. U201 stays the SOT-23-8 version, 3,260 free at JLCPCB |
| Watch | MP9486GN-Z, F201, R529/R530, TLV810EA29, ACT45B, SN74LVC2G02 |

## Open points

As in the [Rev 38 note](LBMS_Rev38_Changes.md#open-points). The Rev 36 thermal scenarios were not rerun.
