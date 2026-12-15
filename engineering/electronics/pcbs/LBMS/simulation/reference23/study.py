"""14S9P transient screening. Python 3, numpy, shared libngspice. Run in a scratch copy."""
from pathlib import Path
import numpy as np,ctypes as c,csv,os,tempfile
base=Path(__file__).resolve().parent
ng=c.CDLL('libngspice.so.0')
errors=[]
@c.CFUNCTYPE(c.c_int,c.c_char_p,c.c_int,c.c_void_p)
def log(s,i,d):
 if any(a in s.lower() for a in [b'error',b'abort',b'failed',b'timestep too small']):errors.append(s.decode())
 return 0
ng.ngSpice_Init(log,None,None,None,None,None,None)
def run(s):
 if ng.ngSpice_Command(s.encode()):raise RuntimeError(s)
def case(rev,name,r=20,lp=.3,le=.2,lt=5,bv=76,rs=.005,cf=2.2,rg=470,drv=1,load=80,ls=3,limit=165,dt=5,l2=5,dual=True,offset=0):
 new=rev==23
 if not new:bv=75;rs=.25;cf=10;rg=100;dual=False
 source=(base/'archive22/efuse.cir').read_text()
 def sub(a,b):
  nonlocal source
  assert a in source,a
  source=source.replace(a,str(b))
 sub('rev 22 sensitivity estimate',f'rev {rev} augmented model {name}')
 sub('RPK=20m',f'RPK={r}m');sub('LPK=0.3u',f'LPK={lp}u');sub('LEXT=0.2u',f'LEXT={le}u');sub('ILOAD=80',f'ILOAD={load}')
 sub('assumed 20 mOhm, 0.3 uH','see parameters, sweep values are assumptions')
 sub('Rcu3 bm bmd 0.03m',f'Lstray bm dr {ls}n\nRcu3 dr bmd 0.03m')
 sub('M1 bmd g ks','Vsense bmd dm 0\nM1 dm g ks')
 sub('Rb=2m BV=165',f'Rb=2m BV={limit}')
 sub('100/7',f'{rg}/7')
 sub('100 Ohm and 10 k',f'{rg} Ohm and 10 k')
 sub('* pack-side TVS D520 SMDJ64A (3 kW, breakdown about 75 V; 0.25 Ohm assumed for microsecond pulses)','* D520 positive surge equivalent only. Ltv includes mounting and local bus loop.')
 sub('Dtv 0 bp DTV',f'Ltv bp tv {lt}n\nDtv 0 tv DTV')
 sub('Rs=0.25 BV=75 IBV=1m Cjo=2n',f'Rs={rs} BV={bv} IBV={10 if new else 1}m Cjo={1.3 if new else 2}n')
 if dual:
  sub('Dtv 0 tv DTV',f'Dtv 0 tv DTV\n* D522 local bidirectional TVS across external drain and source planes, positive pulse only\nL2 bm t2 {l2}n\nD2 0 t2 DTV2\n.model DTV2 D(Is=1n N=1.5 Rs={rs} BV={bv+offset} IBV=10m Cjo=1.3n)')
 else:sub('Dtv 0 tv DTV','Dtv 0 tv DTV\nL2 t2 0 1n\nRdummy t2 0 100')
 sub('D516 bm bs DSCH','V516 bm b516 0\nD516 b516 bs DSCH')
 sub('D521 bm bs DSCH','V521 bm b521 0\nD521 b521 bs DSCH')
 sub('INA240A2 (50 V/V, 400 kHz)','INA241A3 (50 V/V, 1.1 MHz)' if new else 'INA240A2 (50 V/V, 400 kHz)')
 sub('Bina ina0 0 V = 1.65 + 50*V(bp2,bs)','''* 6x10 ohm in parallel on each side, assumed 0.6 ohm per conducting sense switch
Rpos bp2 sp 2.266667
Rneg bs sn 2.266667
C201 sp sn 100n
Bina ina0 0 V = 1.65 + 50*V(sp,sn)''')
 sub('Cina ina1 0 398p',f'Cina ina1 0 {145 if new else 398}p')
 sub('C204 isf 0 10n',f'C204 isf 0 {cf}n')
 sub('Cl1 l1 0 0.67n',f'Cl1 l1 0 {0.67*drv}n');sub('Cl2 l2 0 0.5n',f'Cl2 l2 0 {0.5*drv}n')
 sub('PULSE(0 1 200u','PULSE(0 1 10u')
 sub('.save all @m1[id] @d516[id]','.save all')
 sub('.tran 20n 300u 0 20n',f'.tran {dt}n 85u 0 {dt}n')
 if name=='nominal':(base/f'rev{rev}.cir').write_text(source)
 Path('case.cir').write_text(source);errors.clear();run('source case.cir');run('run')
 run('set wr_singlescale');run('wrdata tmp.dat i(Lpk) v(dm,ks) v(sp) v(sn) v(g,ks) v(qd) v(isf) i(Ltv) v(tv) i(Vsense) i(V516) i(V521) v(bp) v(bm) i(Lext) i(L2) v(t2) v(bs)')
 a=np.loadtxt('tmp.dat');run('destroy all');run('remcirc')
 t,ip,vd,vp,vn,vg,q,vi,it,vt,im,i1,i2,bp,bm,il,i2t,v2t,bs=a.T
 if errors or t[-1]<84.99e-6 or q[0]<2 or q[-1]>.5:raise ValueError((errors,name,rev,t[-1],q[0],q[-1]))
 if name=='nominal':
  sel=(t>=9e-6)&(t<48e-6)
  trace=a[sel].copy();trace[:,0]=trace[:,0]*1e6-10
  np.savetxt(base/f'rev{rev}_trace.csv',trace[::2],delimiter=',',fmt='%.8g',header='us,Ipack_A,Vds_V,VinP_V,VinN_V,Vgs_V,Q_V,VItrip_V,Itvs_A,Vtvs_V,Ifet_A,I516_A,I521_A,Vpack_V,Vminus_V,Iext_A,I522_A,V522_V,Vbs_V',comments='')
 def mj(p):
  sel=t>=10e-6
  return np.sum(np.diff(t[sel])*(p[sel][1:]+p[sel][:-1])*.5)*1e3
 result=[rev,name,r,lp,le,lt,bv,rs,cf,rg,drv,load,ls,limit,dt,ip[0],max(ip),max(im),max(vd),max(vp),min(vp),max(bp),max(vt),max(it),mj(np.maximum(it*vt,0)),mj(vd*im),max(i1),max(i2),mj(i1*(bm-bs)),t[q<=1.65][0]*1e6-10,max(vg),min(vg),.5*lp*max(ip)**2/1000,l2 if dual else 0,bv+offset if dual else 0,max(i2t),max(v2t),mj(np.maximum(i2t*v2t,0)),max(vd*im),mj(i2*(bm-bs)),max(vn),max(bm)]
 print(rev,name,*np.round([max(ip),max(vd),max(vp),max(vt),max(it),result[24],result[25],max(i1),result[29]],2),flush=True)
 return [round(float(x),6) if isinstance(x,(float,np.floating)) else x for x in result]
def study():
 tests=[('nominal',{}),('lowL',dict(r=12,lp=.1,le=.1)),('highL',dict(r=12,lp=.6,le=.5)),('coldR',dict(r=50)),('load150',dict(load=150)),('delay',dict(drv=2)),('shortLoop',dict(lt=2,ls=1,l2=2)),('longLoop',dict(lt=20,ls=12,l2=12)),('highKnee',dict(bv=86,rs=.009)),('lowKnee',dict(bv=72,rs=.004)),('lowBV',dict(limit=150)),('highBV',dict(limit=180)),('combined',dict(r=12,lp=.1,le=.1,lt=20,ls=12,l2=12,bv=86,rs=.009,drv=2,load=150)),('refine',dict(dt=2))]
 with open(base/'results.csv','w') as f:
  w=csv.writer(f)
  w.writerow('rev case Rpack_mohm Lpack_uH Lext_uH Ltvs_nH TVS_BV_V TVS_Rs_ohm C204_nF Rgate_ohm delayFactor loadNom_A Ldrain_nH VDMOS_BV_V dt_ns Ipre_A IpackPeak_A IfetPeak_A VdsPeak_V VinPlusPeak_V VinPlusMin_V VpackPeak_V VtvsPeak_V ItvsPeak_A Etvs_mJ EfetBank_mJ I516Peak_A I521Peak_A E516_mJ trip_us VgsPeak_V VgsMin_V ELpackPeak_mJ L522_nH BV522_V I522_A V522_V E522_mJ PfetBank_W E521_mJ VinMinusPeak_V VminusPeak_V'.split())
  for n,a in tests:
   for rev in (22,23):w.writerow(case(rev,n,**a));f.flush()
  for v in [100,220,330,680]:
   w.writerow(case(23,'gate'+str(v),rg=v))
  for v in [5,10,20,30]:
   w.writerow(case(23,'L522_'+str(v),l2=v))
  for v in [-4,4]:w.writerow(case(23,'offset'+str(v),offset=v))
  w.writerow(case(23,'only520',dual=False))
  w.writerow(case(23,'only520fast',dual=False,rg=100))
  w.writerow(case(23,'minLoopLowR',r=12,lp=.1,le=.1,ls=3,lt=5,l2=5,load=150))
  for v in [1,4.7,10]:w.writerow(case(23,'filter'+str(v),cf=v))
if __name__=='__main__':
 with tempfile.TemporaryDirectory() as d:
  old=os.getcwd();os.chdir(d)
  try:study()
  finally:os.chdir(old)
