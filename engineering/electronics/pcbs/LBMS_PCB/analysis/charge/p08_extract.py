"""Filled copper of the P08 path, read with KiCad 10 pcbnew. Lengths in mm. Input of p08_path.py."""
import pcbnew as k, json, hashlib
from pathlib import Path
here=Path(__file__).resolve().parent
import sys
pcb=Path(sys.argv[1])
b=k.LoadBoard(str(pcb))
layers=['F.Cu','In1.Cu','In2.Cu','In3.Cu','In4.Cu','B.Cu']
lid=[b.GetLayerID(l) for l in layers]
nets={n:dict(fill=[[] for _ in lid],pads=[],vias=[]) for n in ('Net-(Q201-D)','CHG_IN','Net-(U202-C2)','BATT+_S')}
def xy(pt):return [pt.x/1e6,pt.y/1e6]
def chain(a):return [xy(a.CPoint(i)) for i in range(a.PointCount())]
def polys(ps):return [[chain(ps.Outline(i))]+[chain(ps.Hole(i,j))for j in range(ps.HoleCount(i))] for i in range(ps.OutlineCount())]
def polygon(item,l):
 ps=k.SHAPE_POLY_SET()
 item.TransformShapeToPolygon(ps,l,0,5000,k.ERROR_INSIDE)
 return polys(ps)
for z in b.Zones():
 n=z.GetNetname()
 if n not in nets or z.GetIsRuleArea():continue
 for j,l in enumerate(lid):
  if z.IsOnLayer(l):nets[n]['fill'][j].extend(polys(z.GetFilledPolysList(l)))
for f in b.GetFootprints():
 for pad in f.Pads():
  n=pad.GetNetname()
  if n not in nets:continue
  ls=[j for j,l in enumerate(lid) if pad.IsOnLayer(l)]
  shape=polygon(pad,lid[ls[0]])
  for j in ls:nets[n]['fill'][j].extend(shape)
  nets[n]['pads'].append([f.GetReference(),pad.GetNumber(),*xy(pad.GetPosition()),pad.GetDrillSizeX()/1e6,ls,shape])
gates=[]
for t in b.GetTracks():
 n=t.GetNetname()
 via=t.GetClass()=='PCB_VIA'
 if n in nets:
  if via:
   nets[n]['vias'].append([*xy(t.GetPosition()),t.GetDrillValue()/1e6,t.GetWidth(lid[0])/1e6])
  else:nets[n]['fill'][lid.index(t.GetLayer())].extend(polygon(t,t.GetLayer()))
 if n=='G501' or 'Q50' in n or 'Q510' in n or 'GATE' in n or 'R510' in n:
  gates.append([n,'via' if via else b.GetLayerName(t.GetLayer()),*xy(t.GetStart()),*xy(t.GetEnd()),0 if via else t.GetLength()/1e6])
out=dict(sha256=hashlib.sha256(pcb.read_bytes()).hexdigest(),layers=layers,nets=nets)
(here/(sys.argv[2]+'.json')).write_text(json.dumps(out,separators=(',',':')))
for n,m in nets.items():print(n,len(m['pads']),len(m['vias']),[len(x) for x in m['fill']])
