"""Charge-consistency test for the archived VDMOS multiplicity. Sister test to audit.py."""
from study import *
def gate(model,top):
 f=1 if top=='one' else 7
 line='M1 d g 0 main'
 if top=='parallel':line='\n'.join('M%d d g 0 main'%i for i in range(1,8))
 if top=='multiplicity':line+=' m=7'
 net=f"""Gate charge with constant 10 mA and 20 A per nominal transistor
V1 bus 0 75
I1 0 d {20*f}
Dcl d bus fast
.model fast D(Is=10m N=.25 Rs=.25m)
Igg 0 feed PULSE(0 {10*f}m .1u 1n 1n 50u 100u)
Rfeed feed 0 1k
Bgate 0 g I=V(feed)/1000*min(1,max(0,(11-V(g))/.5))
Roff g 0 100meg
{line}
{model}
.options method=gear reltol=.0003 itl4=300
.save all
.tran 3n 26u 0 3n
.end"""
 t,d,g=simulate(net,'v(d) v(g)')
 Q=(t*1e6-.1005)*10*f
 s=[Q[np.where(p)[0][0]]for p in (d<74.25,d<.75,g>=10)]
 return dict(connection=top,Q10_nC=s[-1],drain99to1_nC=s[1]-s[0],Q10_per_device_nC=s[-1]/f)
if __name__=='__main__':
 with work():
  a=[]
  for key,m in [('old',next(i for i in s0.splitlines()if i.startswith('.model SPFET')).replace('SPFET','main')),('fit',mdl()),('small',mdl(cap=122/148))]:
   for name in ['one','multiplicity','parallel']:
    print(key,name,flush=True);a.append(dict(model=key,**gate(m,name)))
  write('charge_check',a)
