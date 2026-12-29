"""Copper resistance of the whole P08 path: F201 to Q201, Q201 to Q202, Q202 to the P08 contact.
From the external review of Rev 41, adapted. Uses the mesh of ../mesh.py.
   python3 p08_path.py   (NumPy, SciPy, Pillow)
p08_rev42.json holds the copper. For a changed board make it again with KiCad's Python:
   python3 p08_extract.py ../../kicad/LBMS_PCB.kicad_pcb p08_rev42
Copper at 20 C, multiply by 1.236 for 80 C. No device resistance.
"""
from pathlib import Path
import os,json,numpy as np,csv,sys
os.environ.update(BMS_VERSION='rev42')
here=Path(__file__).resolve().parent
src=(here.parent/'mesh.py').read_text()
assert '(189,251,107,223)' in src
src=src.replace('x0,x1,y0,y1=[(189,251,107,223),(194,301,134,224),(99,195,142,207),(149,205,107,145)][i]','x0,x1,y0,y1=[(174,195,125,139),(182,197,111,138),(179,203,137,172),(149,205,107,145)][i]')
src=src.replace('if ref in fets+shunts:',"if ref in fets+shunts+['Q202','Q201','F201']:")
d={'__file__':str(here.parent/'mesh.py'),'__name__':'mesh'}
exec(compile(src,'mesh.py','exec'),d)
geom=d['geom']=json.loads((here/'p08_rev42.json').read_text())
nets=d['nets']=list(geom['nets'])
with open(here/'p08_path.csv','w') as f:
 w=csv.writer(f)
 w.writerow(['net','terminal_1','terminal_2','pitch_mm','plating_um','R_uOhm_20C','loss_mW_20A','loss_mW_30A','max_segment_A_at_20A'])
 for h,plate in [(.15,.020),(.10,.020),(.075,.020),(.10,.018),(.10,.015)]:
  for n in nets[:3]:
   q=d['mesh'](n,h,plating=plate)
   assert len(q['names'])==2
   r=1/q['Yp'][0,0]
   barrel=q['a']
   cur=20*r*barrel[:,2]*(q['v'][barrel[:,0].astype(int),0]-q['v'][barrel[:,1].astype(int),0])
   w.writerow([n,*q['names'],h,plate*1000,*map(lambda x:round(float(x),4),[1000*r,400*r,900*r,abs(cur).max()])]);f.flush()
   del q
