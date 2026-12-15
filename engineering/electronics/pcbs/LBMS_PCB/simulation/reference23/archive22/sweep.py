"""Reproduce the 14S9P sensitivity study with Python 3, numpy and libngspice.so.0."""
import ctypes as c, numpy as np, csv,os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
ng=c.CDLL('libngspice.so.0')
@c.CFUNCTYPE(c.c_int,c.c_char_p,c.c_int,c.c_void_p)
def log(s,i,d):
 if any(a in s.lower() for a in [b'error',b'abort',b'failed']):print(s)
 return 0
ng.ngSpice_Init(log,None,None,None,None,None,None)
run=lambda s:ng.ngSpice_Command(s.encode())
with open('results.csv','w') as f:
 w=csv.writer(f);w.writerow('Rpack_mOhm Lpack_uH Lext_uH Ipre_A Ipack_peak_A Vbus_pack_peak_V Vshunt_CM_peak_V Vswitch_peak_V latch_delay_from_fault_us Ipack_peak_time_us VDS_peak_V TVS_Rs_ohm FET_BV_V'.split())
 for r,rs,bv in [(r,.25,165) for r in (12,20,35,50,90)]+[(20,.06,165),(20,.12,165),(20,.25,180),(20,.40,180)]:
  for lp,le in [(.3,.2),(.1,.1),(.6,.5)]:
   Path('case.cir').write_text(Path('efuse.cir').read_text().replace('Rs=0.25 BV=75',f'Rs={rs} BV=75').replace('Rb=2m BV=165',f'Rb=2m BV={bv}').replace('RPK=20m',f'RPK={r}m').replace('LPK=0.3u',f'LPK={lp}u').replace('LEXT=0.2u',f'LEXT={le}u'))
   run('source case.cir');Path('case.cir').unlink();run('run')
   run('set wr_singlescale');run('wrdata tmp.dat i(Lpk) v(bm) v(g) v(isf) v(qd) i(Lext) v(bs) v(bp) v(isense) @m1[id] v(bmd,ks)')
   t,ip,bm,vg,vf,q,il,bs,bp,vs,im,vd=np.loadtxt('tmp.dat').T
   assert t[-1]>299e-6 and q[0]>2 and q[-1]<.5
   sel=(t>200e-6)&(t<250e-6)
   a=[r,lp,le,ip[t<=200e-6][-1],max(ip),max(bp),max(bs),max(bm),t[q<1.65][0]*1e6-200,t[np.argmax(ip)]*1e6-200,max(vd),rs,bv]
   print(a[:3],np.round(a[3:],2),flush=True);w.writerow([round(float(x),4) for x in a])
   if (r,lp,le,rs,bv)==(20,.3,.2,.25,165):
    np.savetxt('example.csv',np.c_[t,ip,bm,vg,vf,q,il,bs,bp,vs,im,vd][sel][::4],delimiter=',',header='seconds,Ipack_A,Vbm,Vgate,Vfilter,Vlatch,Iext_A,Vbs,Vbp,Vsense,Ibank_A,Vds',comments='')
   Path('tmp.dat').unlink();run('destroy all');run('remcirc')
