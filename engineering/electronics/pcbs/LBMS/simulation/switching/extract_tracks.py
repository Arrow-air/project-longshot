from pathlib import Path
import json,pcbnew as p
here=Path(__file__).resolve().parent
b=p.LoadBoard(str(here.parent.parent/'kicad/LBMS_PCB.kicad_pcb'))
def xy(v):return [round(v.x/1e6,5),round(v.y/1e6,5)]
nets=set(['/BMS_SWITCH/SWITCHED_GATE_V','Net-(U507-A)','Net-(Q503-C)']+['Net-(Q5%02d-G)'%i for i in [1,4,5,7,8,9,10]])
r=dict(tracks=[],pads=[])
for i in b.GetTracks():
 n=i.GetNetname()
 if n not in nets:continue
 via=i.GetClass()=='PCB_VIA'
 r['tracks'].append([n,'via' if via else b.GetLayerName(i.GetLayer()),xy(i.GetStart()),xy(i.GetEnd()),0 if via else round(i.GetLength()/1e6,6),i.GetWidth(b.GetLayerID('F.Cu'))/1e6 if via else i.GetWidth()/1e6])
for f in b.GetFootprints():
 for pad in f.Pads():
  if pad.GetNetname() in nets:r['pads'].append([pad.GetNetname(),f.GetReference()+'.'+pad.GetNumber(),b.GetLayerName(f.GetLayer()),xy(pad.GetPosition()),[round(t/1e6,5)for t in (pad.GetBoundingBox().GetX(),pad.GetBoundingBox().GetY(),pad.GetBoundingBox().GetRight(),pad.GetBoundingBox().GetBottom())]])
(here/'tracks.json').write_text(json.dumps(r))
