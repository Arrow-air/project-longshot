"""Stress of Q202 while P08 closes. Estimate, not measured.
python3 p08_inrush.py   (NumPy) writes p08_inrush.csv.

U202 (VOM1271T) turns the pair on with a few microamperes, so Q202 works as a current source for one to two
milliseconds. A source with an output capacitor feeds the output capacitor of the aircraft through it.
Assumptions:
  gate      19 uA at 12.7 mA LED current, falling to 0 at 8.4 V. VOM1271T data sheet: 15 uA typ. at 10 mA, 30 uA at 20 mA.
  MOSFET    IPT020N13NM6 as data sheet of the sister type IPTG020N13NM6: threshold 3.0 V, plateau 4.5 V at 71 A,
            Ciss 11 nF, Crss 28 pF at 68 V. Square law, both gates in parallel, Q201 as a diode of 0.8 V.
  limit     safe operating area for 1 ms at 25 C case, read off diagram 3 of that sheet: 220 A at 7 V, 0.65 A at 135 V.
  source    20 A current limit with an output capacitor of 0.1, 1 or 3 mF, 12 mOhm in the path.
  output    4.7 mF and 15 W, pack 20 mOhm.
The factor compares the hottest millisecond with the limit at its power-weighted voltage. Above 1 is outside."""
import csv, pathlib
import numpy as np
def soa(v): return 220*(7/max(v,7))**1.97
def run(source,link,pack,cs,main,cl=4.7e-3,k=71/1.5**2,vth=3.,r=12e-3,rp=20e-3,ig0=19e-6,dt=2e-7,T=15e-3):
    vs,vl,vg=source,link,0.; n=int(T/dt); w=int(1e-3/dt); I=np.zeros(n); U=np.zeros(n)
    for j in range(n):
        drop=vs-vl-.8; i=0.; u=max(drop,0)
        if vg>vth and drop>0:
            sat=k*(vg-vth)**2; ron=1/(2*k*(vg-vth)); lin=drop/(r+ron)
            i,u=(lin,lin*ron) if lin<=sat else (sat,drop-sat*r)
        dvs=((20. if vs<source else min(20.,i))-i)/cs
        dvl=0. if main else (i-(15/vl if vl>18 else 0)-max(0,(vl-pack-.7)/rp))/cl
        crss=28e-12+1.5e-9/(1+u/3)**2
        vg=max(0,vg+dt*(ig0*max(0,1-(vg/8.4)**8)+crss*(dvs-dvl if i>0 else 0))/(22e-9+crss))
        vs=min(source,vs+dvs*dt); vl=pack+i*rp if main else vl+dvl*dt
        I[j],U[j]=i,u
    P=I*U; c=np.cumsum(P)*dt; e=c[w:]-c[:-w]; a=int(e.argmax()); s=slice(a,a+w)
    v=float((P[s]*U[s]).sum()/max(P[s].sum(),1e-9))
    return I.max(),P.sum()*dt,e[a]*1e3,v,v*soa(v)
if __name__=='__main__':
    cases=[('before Rev 43: main switch off, output empty',58.8,0,56,False),('before Rev 43: main switch off, output empty',58.8,0,44,False),
           ('main switch off, 4 V below the pack',58.8,38,42,False),('main switch off, 4 V below the pack',58.8,46,50,False),
           ('main switch on',58.8,42,42,True),('main switch on',58.8,50,50,True),('main switch on',58.8,56,56,True)]
    out=[]
    for name,src,link,pack,main in cases:
        for cs in (.1e-3,1e-3,3e-3):
            i,e,p,v,lim=run(src,link,pack,cs,main)
            out.append([name,pack,link,src,cs*1e3,round(i),round(e,2),round(p),round(v,1),round(lim),round(p/lim,2)])
    f=pathlib.Path(__file__).with_name('p08_inrush.csv')
    with open(f,'w',newline='') as h:
        w=csv.writer(h); w.writerow('case,pack_V,output_V,source_V,source_mF,peak_A,energy_J,hottest_ms_W,at_V,limit_1ms_W,factor'.split(',')); w.writerows(out)
    print(open(f).read())
