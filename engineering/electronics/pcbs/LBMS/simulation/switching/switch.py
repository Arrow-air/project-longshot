"""Branch-resolved ngspice sensitivity study. Run in a writable copy."""
from engine import *
from routes import paths
import itertools
from contextlib import contextmanager
route,trunk=paths()
qs=[r[0] for r in route]
@contextmanager
def work():
 old=os.getcwd()
 with tempfile.TemporaryDirectory() as d:
  os.chdir(d)
  try:yield
  finally:os.chdir(old)
def copper(j,terminal,prefix,scale=1):
 a=np.load(base.parent.parent/'analysis/rev26/base'/f'ports{j}.npz')
 refs=a['names'];G=a['Yp']/scale
 lines=[]
 for i,r in enumerate(refs):
  if r[0]!='Q':lines.append(f'R{prefix}x{i} {prefix}{r} {terminal} {0.2 if j==0 else .03}m')
  for k in range(i):
   if -G[i,k]>1e-10:lines.append(f'R{prefix}c{i}_{k} {prefix}{r} {prefix}{refs[k]} {-1/G[i,k]:.9g}m')
 return '\n'.join(lines)
s0=(base.parent/'reference23/rev23.cir').read_text()
def circuit(kind='short',load=80,rg=470,cap=1,driver=4,supply=11.6,delay=1,lg=.55,lp=.30,le=.2,rpk=20,lt=5,ld=3,ls=1,li=1.5,ctvs=1,dt=6,bv=165,late=0,scatter=0,vt=3,knee=76,rev=25):
 assert kind in ['short','off']
 s=s0[:s0.index('* ---- main FETs:')]
 s=s.replace('rev 23 augmented model nominal','rev 25 sensitivity study').replace('All main FETs lumped (m=7). Values from the schematic; IC behaviour from datasheet numbers.','Seven independent devices. Model assumptions in README.md.')
 s=s.replace('RPK=20m',f'RPK={rpk}m').replace('LPK=0.3u',f'LPK={lp}u').replace('LEXT=0.2u',f'LEXT={le}u').replace('ILOAD=80',f'ILOAD={load}')
 s=s.replace('{58.8/ILOAD}',f'{{58.8/ILOAD-RPK-0.8m}}').replace('0.08m','0.0207m').replace('Rcu2 bs outp 0.05m','Rcu2 bs outp 0.087m')
 s=s.replace('PULSE(0 1 10u','PULSE(0 1 2u' if kind=='short' else 'PULSE(0 1 200u')
 s=s.replace('tv 5n',f'tv {lt}n').replace('t2 5n',f't2 {min(lt,12)}n').replace('BV=76 ',f'BV={knee} ')
 s+=f"""* driver reference and mounting inductances, not extracted
Lbus bm b1 {ld}n
Lsrc s1a 0 {ls}n
Vbank b1 dd 0
{copper(0,'dd','d')}
{copper(1,'s1a','s')}
* shared gate trunk, LED load
Rtr drv drx {trunk*.000985}
Ltr drx fan {trunk*lg}n
R541 drv led503 1800
D503led led503 0 dgled
.model dgled D(Is=1e-18 N=2 Rs=4)
.model dgg D(Is=1p Rs=0.14 BV=15.2 IBV=1m Cjo=0)
"""
 save='i(Lpk) i(Vbank) v(qd) v(drv) i(Ltr) v(sp) v(sn) i(Ltv) i(L2) i(V516) i(V521) v(bp) v(bm) v(isf)'
 for i,(q,r,a,av,b,bb) in enumerate(route):
  skew=(1 if late==q else 0) if not scatter else [1,-.8,.4,-.25,.1,.75,-1][i]
  # High charge and low Vth are correlated deliberately to screen unequal turn-off.
  coef=cap*(1+.10*skew);Vth=vt-.30*skew
  model=mdl(f'mod{q}',vt=Vth,cap=coef,bv=bv,rd=1-.06*skew)
  s+=f"""* Q{q} with independent local source, gate resistor, TVS and 10k
Ld{q} dQ{q} dx{q} {li*(1+.15*skew)}n
Vs{q} dx{q} d{q} 0
M{q} d{q} g{q} s{q} mod{q}
{model}
Ls{q} s{q} sQ{q} {li*(1+.10*skew)}n
Rg{q} fan gr{q} {rg*(1+.01*skew)+(a-trunk+b)*.000985}
Lg{q} gr{q} g{q} {max(1,lg*(a-trunk+b)+(av+bb-2)*.7)}n
Rp{q} g{q} sQ{q} 10k
Dga{q} g{q} gc{q} dgg
Dgb{q} sQ{q} gc{q} dgg
Cg{q} g{q} sQ{q} {ctvs}n
"""
  save+=f' i(Vs{q}) v(d{q},s{q}) v(g{q},s{q}) i(Lg{q})'
 s+=s0[s0.index('* ---- current measurement'):s0.index('* ---- Q503')]
 if kind=='off':s=s.replace('Bcmp cmp 0 V = (V(isf) > 2.285 || V(isf) < 1.015) ? 3.3 : 0','Vcmp cmp 0 PULSE(0 3.3 2u 1n 1n 200u 400u)')
 s+=f"""* Q503 + U507 assumed delay and limited drive
Rl1 qd l1 1k
Cl1 l1 0 {0.67*delay}n
Bl led 0 V = (V(l1) > 1.0) ? 3.3 : 0
Rl2 led l2 1k
Cl2 l2 0 {0.115*delay}n
Bdrv 0 drv I = max(min((((V(l2) > 1.65) ? {supply} : 0) - V(drv))/{driver}, 0.6), -0.6)
Cdrv drv 0 100p
Rdrv drv 0 1e6
.options method=gear reltol=0.001 abstol=1e-6 vntol=1e-4 itl4=250
.tran {dt}n 42u 0 {dt}n
.end"""
 return s,save
def test(name,save_trace=False,**kw):
 net,cols=circuit(**kw)
 z=simulate(net,cols);t,ip,ib,lat,vo,igate,sp,sn,i520,i522,i516,i521,bp,bm,isf=z[:15]
 us=t*1e6-2
 assert t[-1]>41.999e-6 and lat[0]>2 and lat[-1]<.5 and abs(ib[-1])<2,(name,t[-1],lat[0],lat[-1],ib[-1])
 idx=us>=0
 def energy(p):return np.sum(np.diff(t[idx])*(p[idx][:-1]+p[idx][1:]))*500
 def when(p):return us[np.nonzero(idx&p)[0][0]]
 def last(p):return us[np.nonzero(idx&p)[0][-1]]
 hdr='us Ipack_A Ibank_A latch_V drv_V Igate_A VinP_V VinN_V I520_A I522_A I516_A I521_A Vpack_V Vbattminus_V filter_V'
 rows=[]
 for q,(i,v,g,ig) in zip(qs,z[15:].reshape(7,4,-1)):
  hdr+=f' Id{q}_A Vds{q}_V Vgs{q}_V Ig{q}_A'
  rows.append(dict(case=name,ref='Q'+str(q),pre_A=i[0],peak_A=max(i),Vds_V=max(v),Vgs_min_V=min(g),Vgs_max_V=max(g),peak_W=max(i*v),net_mJ=energy(i*v),positive_mJ=energy(np.maximum(i*v,0)),last5A_us=last(i>=5),Rg_uJ=energy(ig*ig*kw.get('rg',470))*1000))
 def top(key):return max(r[key]for r in rows)
 def low(key):return min(r[key]for r in rows)
 summ=dict(case=name,pre_A=ip[0],latch_us=when(lat<1.65),driver_us=when(vo<5),last10A_us=last(ib>10),pack_A=max(ip),bank_A=max(ib),fet_A=top('peak_A'),Vds_V=top('Vds_V'),Vgs_min_V=low('Vgs_min_V'),Vgs_max_V=top('Vgs_max_V'),Vcm_V=max((sp+sn)/2),gate_A=max(abs(igate)),bank_mJ=sum(r['net_mJ']for r in rows),max_mJ=top('net_mJ'),min_mJ=low('net_mJ'),hottest=max(rows,key=lambda r:r['net_mJ'])['ref'],spread_us=top('last5A_us')-low('last5A_us'),I520_A=max(i520),I522_A=max(i522),I516_A=max(i516))
 print(name,*[round(float(summ[k]),3) for k in ('pre_A','latch_us','last10A_us','pack_A','fet_A','Vds_V','Vcm_V','bank_mJ','max_mJ','spread_us')],flush=True)
 if save_trace:
  (base/(name+'.cir')).write_text(net+'\n')
  z[0]=us
  np.savetxt(base/(name+'.csv'),z[:,::2].T,delimiter=',',header=hdr.replace(' ',','),comments='',fmt='%.7g')
 return summ,rows
