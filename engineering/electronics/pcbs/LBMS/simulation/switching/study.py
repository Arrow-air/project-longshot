"""Generate case summary, individual device data and selected traces. See README."""
from switch import *
import json
def write(name,rows):
 with open(base/(name+'.csv'),'w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader()
  for row in rows:w.writerow({k:round(float(v),7) if isinstance(v,(float,np.floating)) else v for k,v in row.items()})
def cases():
 d={'nominal':{},'off80':dict(kind='off'),'off150':dict(kind='off',load=150),'off150_late':dict(kind='off',load=150,late=509),'late':dict(late=509),'oldQg':dict(cap=122/148),'refine':dict(dt=2),'refine_late':dict(late=509,dt=2),'start150':dict(load=150)}
 long=dict(lt=20,ld=12,ls=4,li=3.0,knee=84)
 low=dict(rpk=12,lp=.1,le=.1,load=150)
 for r in [100,150,220,270,330,470,680]:
  for key,kw in [('R',{}),('lateR',dict(late=509)),('longR',dict(**long,late=509)),('lowR',dict(**low,late=509))]:
   d[key+str(r)]=dict(rg=r,**kw)
 d.update({'combined':dict(**long,**low,delay=2,late=509),'spread':dict(scatter=1),'highGateL':dict(lg=1.1),'lowGateL':dict(lg=.2),'slow':dict(delay=2),'fast':dict(delay=.25),'highC':dict(ctvs=3),'lowC':dict(ctvs=.1),'lowV':dict(supply=10.4),'highV':dict(supply=12.4),'midV':dict(vt=3.5),'weak':dict(driver=8),'strong':dict(driver=2)})
 for q in qs:
  if q!=509:d['late'+str(q)]=dict(late=q)
 return d
if __name__=='__main__':
 sums=[];out=[];cs=cases()
 (base/'cases.json').write_text(json.dumps(cs,indent=2))
 with work():
  for cap in [1,122/148]:
   print('Qg',cap,calibrate(mdl(cap=cap)),flush=True)
  for n,a in cs.items():
   s,rows=test(n,n in ('nominal','off150','late','combined'),**a)
   sums.append(s);out+=rows
   write('summary',sums);write('branches',out)
