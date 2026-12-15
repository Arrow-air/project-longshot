"""Factory pad centres, global KiCad coordinates. No new test pads."""
import pcbnew,csv
from pathlib import Path
base=Path(__file__).resolve().parent
board=pcbnew.LoadBoard(str(base.parents[1]/'kicad/LBMS_PCB.kicad_pcb'))
refs='U514.1 U514.2 U514.3 U515.1 U515.2 U515.3 U515.4 U515.5 U515.6 U510.4 U501.1 D203.2 D204.2 D205.2 U501.3 U501.5 R555.1 R555.2 R556.1 R556.2 C542.1 C542.2 U101.41 C528.1 NT201.1 NT201.2 TP301.1 U301.3 C311.1 C531.1 R218.1 D205.1 R505.2 U501.6 R513.1 R403.1 U401.11 Q303.1 R546.1 R516.1 R516.2 C539.1 C539.2 U507.5 Q501.1 Q501.2 Q507.1 Q507.2 Q510.1 Q510.2'.split()
with open(base/'pads.csv','w',newline='')as f:
 w=csv.writer(f);w.writerow(['ref.pin','net','side','x_mm','y_mm'])
 for id in refs:
  ref,pin=id.split('.')
  a=board.FindFootprintByReference(ref)
  pad=next(p for p in a.Pads()if p.GetNumber()==pin)
  xy=pad.GetPosition()
  w.writerow([id,pad.GetNetname(),board.GetLayerName(a.GetLayer()),xy.x/1e6,xy.y/1e6])
