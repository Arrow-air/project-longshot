"""One-at-a-time audit of archived Rev. 23 .cir assumptions. Does not change KiCad."""
from study import *
def split(s):
 return s.replace("M1 dm g ks SPFET m=7",'\n'.join(f'M{j} dm g ks SPFET' for j in range(1,8)))
def simulate_old(s,label):
 z=simulate(s,'i(Lpk) i(Vsense) v(dm,ks) v(g,ks) v(qd)')
 t,ip,im,v,g,lat=z
 assert t[-1]>84.99e-6 and lat[-1]<.5
 idx=t>=10e-6
 w=v*im
 mJ=np.sum(np.diff(t[idx])*(w[idx][:-1]+w[idx][1:]))*500
 d=dict(case=label,pack_A=np.max(ip),Vds_V=np.max(v),energy_mJ=mJ,until10A_us=t[im>10][-1]*1e6-10)
 print(label,*[round(float(x),3) for x in list(d.values())[1:]],flush=True)
 return d
if __name__=='__main__':
 with work():
  a=[]
  for tag in ('nom','long'):
   s=s0
   if tag=='long':s=s.replace('Ltv bp tv 5n','Ltv bp tv 20n').replace('Lstray bm dr 3n','Lstray bm dr 12n').replace('L2 bm t2 5n','L2 bm t2 12n')
   a.append(simulate_old(s,tag+'_archive'))
   t=split(s);a.append(simulate_old(t,tag+'_split'))
   t=t[:t.index('.model SPFET')]+mdl('SPFET')+'\n'+t[t.index('* gate network'):]
   a.append(simulate_old(t,tag+'_split_fit'))
   for r in [100,220,330,470]:
    a.append(simulate_old(s.replace('470/7',str(r)+'/7'),tag+'_archive_'+str(r)))
    a.append(simulate_old(t.replace('470/7',str(r)+'/7'),tag+'_split_fit_'+str(r)))
  write('archive_audit',a)
