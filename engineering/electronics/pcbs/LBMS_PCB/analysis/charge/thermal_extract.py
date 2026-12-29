"""Copper, vias and pad positions for thermal.py. Run with KiCad 10 pcbnew:
   python3 thermal_extract.py ../../kicad/LBMS_PCB.kicad_pcb geometry.json"""
import json, sys, pcbnew
b=pcbnew.LoadBoard(sys.argv[1]); S=1e6; bb=b.GetBoardEdgesBoundingBox()
x0,y0,x1,y1=[v/S for v in (bb.GetLeft(),bb.GetTop(),bb.GetRight(),bb.GetBottom())]
L=[pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.In3_Cu,pcbnew.In4_Cu,pcbnew.B_Cu]
def pts(c): return [(round(c.CPoint(i).x/S-x0,3),round(c.CPoint(i).y/S-y0,3)) for i in range(c.PointCount())]
def poly(ps): return [[pts(ps.Outline(k)),[pts(ps.Hole(k,h)) for h in range(ps.HoleCount(k))]] for k in range(ps.OutlineCount())]
pads=[p for fp in b.GetFootprints() for p in fp.Pads()]
lay=[]
for l in L:
    o=[(z.GetNetCode(),p) for z in b.Zones() if z.IsOnLayer(l) and not z.GetIsRuleArea() and z.GetNetCode()>0 for p in poly(z.GetFilledPolysList(l))]
    for t in [t for t in b.GetTracks() if t.Type()==pcbnew.PCB_VIA_T or t.IsOnLayer(l)]+[p for p in pads if p.IsOnLayer(l) and p.GetNetCode()>0]:
        ps=pcbnew.SHAPE_POLY_SET(); t.TransformShapeToPolygon(ps,l,0,10000,pcbnew.ERROR_INSIDE); o+=[(t.GetNetCode(),p) for p in poly(ps)]
    lay.append(o)
xy=lambda q:(q.GetPosition().x/S-x0,q.GetPosition().y/S-y0)
via=[(*xy(t),t.GetDrillValue()/S,t.GetNetCode()) for t in b.GetTracks() if t.Type()==pcbnew.PCB_VIA_T]
via+=[(*xy(p),min(p.GetDrillSize().x,p.GetDrillSize().y)/S,p.GetNetCode()) for p in pads if p.GetAttribute()==pcbnew.PAD_ATTRIB_PTH]
box=lambda p:[v/S-o for v,o in ((p.GetLeft(),x0),(p.GetTop(),y0),(p.GetRight(),x0),(p.GetBottom(),y0))]
want=['Q201','Q202','F201','RT102','PAD1','PAD2']+['RS20%d'%i for i in range(1,7)]+['Q501','Q504','Q505','Q507','Q508','Q509','Q510']
pos={r:dict(back=b.FindFootprintByReference(r).IsFlipped(),pads=[[p.GetNumber(),*box(p.GetBoundingBox())] for p in b.FindFootprintByReference(r).Pads() if p.GetNetCode()>0]) for r in want}
e=pcbnew.SHAPE_POLY_SET(); b.GetBoardPolygonOutlines(e,True)
json.dump(dict(w=x1-x0,h=y1-y0,lay=lay,via=via,pos=pos,edge=poly(e)),open(sys.argv[2],'w'))
