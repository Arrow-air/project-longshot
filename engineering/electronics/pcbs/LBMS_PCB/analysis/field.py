"""Reconstruct local currents/power and two-sided thermal response.
Run with BMS_VERSION=rev23 or rev36 after run_mesh.sh. See README for scope."""
from network import *
from scipy.sparse.linalg import factorized
cache=Path(os.environ.get('BMS_CACHE','cache-'+version))
out=root/version
# Approximate 200 x 115 mm board, nominal 2 mm in-plane thermal cells, 2 half-thickness slabs
y,x=np.mgrid[109:224:2,101:300:2]; ny,nx=x.shape
inside=(y>=148)|((y>=118)&(abs(x-200)<=50+np.maximum(0,y-138)))|((y<118)&(abs(x-200)<=40+y-108))
shape=(2,ny,nx)
def tid(x,y):return np.clip(((y-108)//2).astype(int),0,ny-1),np.clip(((x-100)//2).astype(int),0,nx-1)
def field(hot):
 S=solve(load=150,**(dict(cu=80,fet=3.8,hot=1.7)if hot else {}))
 Q=np.zeros(shape);area=np.zeros(shape);walls=np.zeros_like(x,float)
 local=[];lv=[];sections=[];heatmaps={}
 for j,n in enumerate(nets):
  data=np.load(cache/f'map{j}.npz');mask=data['mask'];X,Y=data['X'],data['Y']
  z=data['v']@S['V'][j];r,c,g=data['r'],data['c'],data['g']/S['scale']
  dV=z[r]-z[c];amps=g*dV;watts=amps*dV/1000;location=data['location'];a=data['a']
  assert abs(watts.sum()-S['Cu'][n])<1e-6
  count1,count2,count3=data['counts'];sz=count1+count2
  # Sheet dissipation on each bond, half at each endpoint.
  mW=np.zeros(mask.size,float)
  for sl,offset in [(slice(0,count1),len(X)),(slice(count1,sz),1)]:
   for delta in [0,offset]:np.add.at(mW,location[sl]+delta,watts[sl]*500)
  mW=mW.reshape(mask.shape)
  for l in range(6):
   l1,l2=np.where(mask[l]);iy,ix=tid(X[l2],Y[l1])
   np.add.at(area[l//3],(iy,ix),.25**2*(1 if l in (0,5) else inner))
   np.add.at(Q[l//3],(iy,ix),mW[l,l1,l2]*.001)
   lv.append(dict(net=n,layer=geom['layers'][l],sheet_W=mW[l].sum()*.001))
  # Maximum section current per via, all barrels. Excludes J35 contacts.
  for u,v in zip(a,amps[sz:]):
   _,_,_,l,xc,yc,dr,via=u
   sections.append(dict(net=n,x=xc,y=yc,drill=dr,type='via' if via else 'PTH',from_layer=geom['layers'][int(l)],A_F_to_B=v))
  iy,ix=tid(a[:,4],a[:,5])
  for l in [0,1]:np.add.at(Q[l],(iy,ix),watts[sz:]*.5)
  for xc,yc,dia,*_ in geom['nets'][n]['vias']:
   walls[tid(np.array(xc),np.array(yc))]+=np.pi*dia*.020
  for ref,num,xc,yc,dia,*_ in geom['nets'][n]['pads']:
   if dia:walls[tid(np.array(xc),np.array(yc))]+=np.pi*dia*.020
  lv.append(dict(net=n,layer='barrels',sheet_W=watts[sz:].sum()))
  if j==1:
   nodes=data['v']@S['V'][j]
   np.savez_compressed(out/('local_hot.npz' if hot else 'local.npz'),X=X,Y=Y,mask=mask,mW=mW,xy=a[:,4:6],amps=amps[sz:])
 # Put semiconductor heat on drain footprint, shunt heat on its component footprint.
 def apply(l,sel,p):
  sel=sel&inside
  assert sel.sum()
  Q[l,sel]+=p/sel.sum()
 for n in nets:
  for ref,num,xc,yc,dia,ls,sh in geom['nets'][n]['pads']:
   if ref in fets and num=='9':apply(ls[0]//3,(abs(x-xc)<=5)&(abs(y-yc)<=4.25),S['P'][ref])
   if ref in shunts and num=='1':apply(ls[0]//3,(abs(x-xc)<=3.35)&(abs(y-143)<=5),S['P'][ref])
   if ref=='J35':
    for l in [0,1]:apply(l,(abs(x-xc)<=1.)&(abs(y-yc)<=1.),S['P'][num.split('_')[0]]*.5/16)
   if ref.startswith('PAD') and dia>3:
    for l in [0,1]:apply(l,np.hypot(x-xc,y-yc)<=4,S['P']['B'+str(xc)]*.25)
 P=S['W']-.5*sum(p for r,p in S['P'].items()if r[0] in 'PB')
 # Move tiny amounts at rounded corners to closest active cell
 from scipy.ndimage import distance_transform_edt
 iy,ix=distance_transform_edt(~inside,return_distances=False,return_indices=True)
 for l in (0,1):
  np.add.at(Q[l],(iy[~inside],ix[~inside]),Q[l,~inside])
  Q[l,~inside]=0
 assert abs(Q.sum()-P)<1e-5
 if not hot:write('barrels150',sections);write('layers150',lv)
 return area,Q,walls
def thermal():
 area,q0,walls=field(False);_,q1,_=field(True)
 # effective thickness mm from cell coverage of 3 Cu planes per side
 tc=area*.070/4;tf=.603 if version in ('rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36') else .58
 cond=(390*tc+.30*tf)*.001 # W/K per square
 cap=4e-9*(tc*8940*385+tf*1850*1000)
 mask=np.stack([inside]*2);idx=np.full(shape,-1);idx[mask]=np.arange(mask.sum());N=mask.sum()
 def solve_temp(htc,anchor):
  bonds=[]
  for dim in [1,2]:
   sub=lambda a,i:np.take(a,range(i,a.shape[dim]-1+i),axis=dim)
   a,b=sub(idx,0),sub(idx,1)
   g=2/(1/sub(cond,0)+1/sub(cond,1))
   ok=(a>=0)&(b>=0);bonds.append((a[ok],b[ok],g[ok]))
  gz=(.30*4/(.795 if version in ('rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36') else .79)+390*walls/(.795 if version in ('rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36') else .79))*.001
  bonds.append((idx[0,inside],idx[1,inside],gz[inside]))
  a,b,g=[np.concatenate(c) for c in zip(*bonds)]
  A=sp.coo_matrix((-g,(a,b)),shape=(N,N)).tocsc();A=A+A.T
  cooling=np.full(shape,htc*4e-6)
  for side in ['PACK-','BATT+']:
   for ref,num,xc,yc,dia,*_ in geom['nets'][side]['pads']:
    if ref.startswith('PAD') and dia>3:
     sel=np.hypot(x-xc,y-yc)<4
     cooling[:,sel]+=anchor/(2*sel.sum())
  A=A+sp.diags(cooling[mask]-A.sum(axis=1).A1)
  rhs=np.stack([q0[mask],q1[mask]],axis=1)
  full=factorized(A.tocsc())(rhs)
  assert np.max(abs(A@full-rhs))<1e-7
  T=full*(80/150)**2;capM=sp.diags(cap[mask])
  yield '80A',0,T
  prev=0
  for dt,stop in [(.05,1),(.2,3),(.2,5),(.25,10),(.5,30)]:
   fn=factorized((A+capM/dt).tocsc())
   for j in range(round((stop-prev)/dt)):T=fn(rhs+capM@T/dt)
   yield '150A',stop,T
   prev=stop
  yield '150A_steady',-1,full
  T=full*(80/150)**2
  fast=factorized((A+capM/.2).tocsc())
  slow=factorized((A+capM/.5).tocsc())
  for i in range(10):
   for j in range(15):T=fast(rhs+capM@T/.2)
   yield 'cycle150',i*30+3,T
   for j in range(54):T=slow(rhs*(80/150)**2+capM@T/.5)
   yield 'cycle80',(i+1)*30,T
 rows=[]
 sensor=[]
 for kind,h,anchor in [('air8',8,0),('air30',30,0),('air8_bolt',8,.10)]:
  for mode,t,Ts in solve_temp(h,anchor):
   for j,c in enumerate(['typ25','stress']):
    tmap=np.full(shape,np.nan);tmap[mask]=Ts[:,j]
    k,u,v=np.unravel_index(np.nanargmax(tmap),shape)
    rows.append(dict(cooling=kind,htc=h,bolt_W_K=anchor,loss=c,mode=mode,seconds=t,peakRise_K=np.nanmax(tmap),x_mm=x[u,v],y_mm=y[u,v],side='FB'[k],QareaRise_K=np.nanmax(tmap[:,(x>=198)&(x<=242)&(y>=128)&(y<=142)])))
    # Four nearest front-side grid points, bilinear interpolation at RT101.
    # This is a board field estimate without thermistor package dynamics.
    if mode in ('80A','150A'):
     rise=sum(float(tmap[0,(y==yy)&(x==xx)][0])*wx*wy for xx,wx in [(219,.5),(221,.5)] for yy,wy in [(139,.525),(141,.475)])
     sensor.append(dict(cooling=kind,loss=c,mode=mode,seconds=t,RT101_board_rise_K=rise,board_peak_K=np.nanmax(tmap),gap_K=np.nanmax(tmap)-rise))
    if t==5 and j==0:np.savez(out/('thermal_'+kind+'.npz'),x=x,y=y,rise=tmap)
 write('thermal',rows)
 if version in ('rev35','rev36'):write('RT101_site',sensor)
if __name__=='__main__':thermal()
