"""Finite-volume DC network and terminal reduction. Distances mm, R in mOhm.
Study of the charging path from F201.1 to Q201.9, same stack on both boards.
"""
from pathlib import Path
import numpy as np, json,sys,time,os
from scipy import sparse as sp
from scipy.sparse.linalg import splu
from scipy.sparse.csgraph import connected_components
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parent
version=os.environ.get('BMS_VERSION','rev36')
geom={}
fets=["F201","Q201"]
shunts=['RS20'+str(i) for i in range(1,7)]
nets=["Net-(Q201-D)"]
rho=.01724 # mOhm mm at 20 C
# Copper center spacing in mm, nominal JLC061622-1080
dz=np.array([.203,.411,.292,.411,.203]) if version in ('rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36','rev37','rev38','rev39','rev40','rev41','rev42','rev47','rev48','rev49') else np.array([.17,.50,.17,.50,.17])
inner=.061/.070 if version in ('rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36','rev37','rev38','rev39','rev40','rev41','rev42','rev47','rev48','rev49') else 1.0
def mesh(n,h,plating=.020,contact='both',thickness=.070):
 d=geom['nets'][n]; i=nets.index(n)
 x0,x1,y0,y1=174,195,125,139
 nx,ny=int(np.ceil((x1-x0)/h)),int(np.ceil((y1-y0)/h))
 X=x0+h*(np.arange(nx)+.5);Y=y0+h*(np.arange(ny)+.5)
 def draw(poly,im): # exact even-odd crossings at cell centers, also handles KiCad fractured contours
  paths=[np.array(p) for p in poly if len(p)>=3]
  if not paths:return
  a=np.concatenate(paths);b=np.concatenate([np.roll(p,1,axis=0)for p in paths])
  lo=np.searchsorted(Y,np.minimum(a[:,1],b[:,1]));hi=np.searchsorted(Y,np.maximum(a[:,1],b[:,1]))
  row=np.repeat(np.arange(len(lo)),hi-lo)
  if not len(row):return
  iy=np.repeat(lo-np.r_[0,np.cumsum(hi-lo)[:-1]],hi-lo)+np.arange(len(row))
  cross=a[row,0]+(Y[iy]-a[row,1])*(b[row,0]-a[row,0])/(b[row,1]-a[row,1])
  ix=np.searchsorted(X,cross)
  edges=np.sort(iy*(nx+1)+ix).reshape(-1,2)
  assert np.all(edges[:,0]//(nx+1)==edges[:,1]//(nx+1))
  for u,v in edges:im[u//(nx+1),u%(nx+1):v%(nx+1)]=True
 mask=np.zeros((6,ny,nx),bool)
 for l,polys in enumerate(d['fill']):
  for poly in polys:draw(poly,mask[l])
 def disk(x,y,r):
  xs=np.flatnonzero(abs(X-x)<=r);ys=np.flatnonzero(abs(Y-y)<=r)
  dy,dx=np.where((X[xs]-x)**2+(Y[ys,None]-y)**2<=r*r)
  return ys[dy],xs[dx]
 ports={};holes=[]
 def add(ref,l,iy,ix):
  ports.setdefault(ref,[]).append((l,iy,ix))
 for ref,num,x,y,drill,ls,sh in d['pads']:
  if drill:holes.append((x,y,drill,ref,num))
  if ref in fets+shunts:
   m=np.zeros((ny,nx),bool)
   for poly in sh:draw(poly,m)
   add(ref,ls[0],*np.where(m))
  if ref.startswith('PAD') and drill>3:
   iy,ix=disk(x,y,4.0)
   for l in {'both':[0,5],'front':[0],'back':[5]}[contact]:add('B'+str(x),l,iy,ix)
 for x,y,dia,w in d['vias']:
  iy,ix=disk(x,y,w/2)
  mask[:,iy,ix]=True
  holes.append((x,y,dia,'via',''))
 # Tie a narrow annulus at each layer to the plated wall. Model PTH connector pins as conducting posts.
 rings=[]
 for x,y,dia,ref,num in holes:
  iy,ix=disk(x,y,dia/2+.63*h)
  dist=np.hypot(X[ix]-x,Y[iy]-y)
  keep=dist>=dia/2-.15*h
  mask[:,iy[~keep],ix[~keep]]=False
  iy,ix=iy[keep],ix[keep]
  if ref=='J35':
   for l in range(6):add(num.split('_')[0],l,iy,ix)
  else:rings.append((x,y,dia,iy,ix,ref))
 names=sorted(ports);k=len(names)
 idx=np.full(mask.shape,-1,np.int32);idx[mask]=np.arange(mask.sum())+k
 for j,name in enumerate(names):
  for l,iy,ix in ports[name]:
   m=idx[l,iy,ix]>=0
   idx[l,iy[m],ix[m]]=j
 # Collapse each barrel edge per layer. Copper outside the annulus remains distributed.
 vertical=[]
 for x,y,dia,iy,ix,ref in rings:
  links=[]
  for l in range(6):
   a=idx[l,iy,ix];values=a[a>=0]
   if len(values):
    val=values.min();idx[l,iy[a>=0],ix[a>=0]]=val
    links.append((l,val))
  for (l,u),(m,v) in zip(links,links[1:]):
   if u!=v:vertical.append((u,v,np.pi*dia*plating/(rho*sum(dz[l:m])),l,x,y,dia,ref=='via'))
 assert np.all(np.isin(np.arange(k),idx))
 a=np.array(vertical)
 terms=[]
 for dim in [1,2]:
  aa,bb=(idx[:,:-1,:],idx[:,1:,:]) if dim==1 else (idx[:,:,:-1],idx[:,:,1:])
  z=np.flatnonzero((aa>=0)&(bb>=0)&(aa!=bb))
  terms.append((aa.ravel()[z],bb.ravel()[z],thickness/rho*np.where(np.isin(np.unravel_index(z,aa.shape)[0],[0,5]),1.,inner),np.ravel_multi_index(np.unravel_index(z,aa.shape),idx.shape)))
 terms.append((a[:,0].astype(int),a[:,1].astype(int),a[:,2],np.zeros(len(a),int)))
 r,c,g,location=[np.concatenate(t) for t in zip(*terms)]
 size=int(mask.sum()+k)
 A=sp.coo_matrix((-g,(r,c)),shape=(size,size)).tocsr()
 A=A+A.T;A=A+sp.diags(-np.asarray(A.sum(axis=1)).ravel())
 _,label=connected_components(A,directed=False)
 assert np.all(label[:k]==label[0]),(n,names,label[:k])
 active=(label==label[0]);active[:k]=False
 B=A[active,:k].toarray()
 M=A[active,:][:,active].tocsc()
 print(n,h,k,'ports',len(B),'interior',len(vertical),'barrel sections',flush=True)
 lu=splu(M,permc_spec='MMD_AT_PLUS_A',diag_pivot_thresh=0,options={'SymmetricMode':True})
 v=np.zeros((size,k));v[:k]=np.eye(k)
 for j in range(k):v[active,j]=lu.solve(-B[:,j])
 del lu
 residual=float(np.max(abs(M@v[active]+B)))
 Yp=A[:k]@v
 assert residual<1e-8 and np.max(abs(Yp.sum(axis=1)))<1e-7
 return locals()
import csv
rows=[]
for rev in ['rev28','rev29','rev30','rev31','rev32','rev33','rev34','rev35','rev36','rev37','rev38','rev39','rev40','rev41','rev42','rev47','rev48','rev49']:
 geom=json.loads((root/(rev+'.json')).read_text())
 assert len(geom['nets'][nets[0]]['vias'])==(20 if rev in ('rev33','rev34','rev35','rev36','rev37','rev38','rev39','rev40','rev41','rev42','rev47','rev48','rev49') else 16)
 for h in [.15,.10,.075]:
  res=mesh(nets[0],h)
  assert res['names']==['F201','Q201']
  Y=res['Yp'][0,0]
  drop=40/Y
  barrel=res['a']; cur=drop*barrel[:,2]*(res['v'][barrel[:,0].astype(int),0]-res['v'][barrel[:,1].astype(int),0])
  assert abs(cur[barrel[:,3]==0].sum()-40)<1e-3
  rows.append([rev,h,round(1000/Y,3),round(drop,4),round(40*drop,3),round(abs(cur).max(),3)])
  print(rows[-1],flush=True)
with open(root/'result.csv','w')as f:csv.writer(f).writerows([['layout','grid_mm','R_uOhm','mV_at_40A','mW_at_40A','peak_barrel_segment_A']]+rows)
