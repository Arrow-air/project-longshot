"""Combine terminal admittances with individual branch and interface resistances.
mOhm, A, mV, W. All contact resistances are illustrative parameters.
"""
from mesh import *
version=os.environ.get('BMS_VERSION','rev36')
import csv,functools
def write(name,rows):
 with open(root/version/(name+'.csv'),'w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader()
  for row in rows:w.writerow({k:round(float(v),8) if isinstance(v,(float,np.floating)) else v for k,v in row.items()})
@functools.lru_cache(None)
def ports(tag):
 return [dict(np.load(root/version/tag/f'ports{j}.npz')) for j in range(4)]
def solve(tag='base',load=80,cu=25,fet=3.3,hot=1.0,blade=.20,bolt=.03,adjust=None):
 data=ports(tag);adjust=adjust or {};scale=1+.00393*(cu-20)
 vals={};power={};res={};vs={};cuLoss={};drop=0
 for first,refs in [(0,fets),(2,shunts)]:
  l,r=data[first:first+2];left=list(l['names']);right=list(r['names'])
  k=len(left);size=k+len(right)
  G=np.zeros((size+2,size+2))
  G[2:2+k,2:2+k]=l['Yp']/scale;G[k+2:,k+2:]=r['Yp']/scale
  edges=[]
  def add(a,b,m,key):
   m=adjust.get(key,m);res[key]=m
   gg=1/max(1e-7,m)
   G[a,a]+=gg;G[b,b]+=gg;G[a,b]-=gg;G[b,a]-=gg
   edges.append((a,b,gg,str(key)))
  for j,name in enumerate(left):
   if name not in refs:add(0,j+2,blade if name[0]=='P' else bolt,name)
  for j,name in enumerate(right):
   if name not in refs:add(j+k+2,1,blade if name[0]=='P' else bolt,name)
  for name in refs:add(2+left.index(name),k+2+right.index(name),fet*hot if name in fets else .30,name)
  V=np.zeros(size+2);live=np.r_[0,2:size+2];V[live]=np.linalg.solve(G[live,:][:,live],np.r_[load,np.zeros(size)])
  drop+=V[0]
  assert np.max(abs(G@V-np.r_[load,-load,np.zeros(size)]))<1e-4
  for a,b,gg,key in edges:
   vals[key]=(V[a]-V[b])*gg;power[key]=vals[key]**2*res[key]/1000
  for j,U in [(first,V[2:2+k]),(first+1,V[2+k:])]:
   vs[j]=U;cuLoss[nets[j]]=(U@data[j]['Yp']@U)/scale/1000
 W=sum(cuLoss.values())+sum(power.values())
 assert abs(W-load*drop/1000)<1e-5
 for refs in (fets,shunts):
  assert abs(sum(vals[k] for k in refs)-load)<.0001
 return dict(I=vals,P=power,R=res,V=vs,Cu=cuLoss,W=W,drop=drop,load=load,scale=scale)
def cases():
 cases={}
 for current in [70,80,150]:
  for key,kw in [('nom',{}),('max25',dict(fet=3.8)),('hot',dict(cu=80,fet=3.8,hot=1.7)),('ideal',dict(blade=0,bolt=0)),('higher_Rc',dict(blade=.50,bolt=.08))]:
   cases[key+str(current)]=dict(load=current,**kw)
  for j in range(9,13):cases['P%02d_open_'%j+str(current)]=dict(load=current,adjust={'P%02d'%j:1e9})
  for j in range(1,6):cases['P%02d_open_'%j+str(current)]=dict(load=current,adjust={'P%02d'%j:1e9})
  for q in fets:
   cases[q+'_open_'+str(current)]=dict(load=current,adjust={q:1e9})
   cases[q+'_low_'+str(current)]=dict(load=current,fet=3.8,adjust={q:2.8})
  for j in [9,10,11,12]:cases['P%02d_low_'%j+str(current)]=dict(load=current,adjust={'P%02d'%j:.1})
 for k in ('fine','coarse','front','back','thin'):
  if (root/version/k/'ports3.npz').exists():cases[k+'150']=dict(load=150,tag=k)
 return cases
if __name__=='__main__':
 sums=[];details=[];cs=cases()
 for case,kw in cs.items():
  result=solve(**kw);I=result['I'];P=result['P'];R=result['R'];load=result['load']
  d=dict(case=case,A=load,drop_mV=result['drop'],total_W=result['W'],board_W=sum(result['Cu'].values())+sum(P[r]for r in fets+shunts),Cu_W=sum(result['Cu'].values()),**{n+'_W':p for n,p in result['Cu'].items()})
  for key,group in [('Q',fets),('RS',shunts),('Jplus',['P%02d'%i for i in range(9,13)]),('Jminus',['P%02d'%i for i in range(1,6)]),('Bolts',[q for q in I if q.startswith('B')])]:
   top=max(group,key=I.get)
   d.update({key+'_W':sum(P[r]for r in group),key+'_min_A':min(I[r]for r in group),key+'_peak':top,key+'_max_A':I[top],key+'_max_W':max(P[r]for r in group)})
   for r in group:details.append(dict(case=case,A=load,group=key,ref=r,mOhm=R[r],branch_A=I[r],share_pct=100*I[r]/load,W=P[r]))
  sums.append(d)
  if case in ['nom80','nom150','hot150','ideal150','fine150']:
   print(case,'total, board, Cu, FET W',*[round(d[key],4) for key in ('total_W','board_W','Cu_W','Q_W')])
   print(' '.join('%s=%.2f'%(r,I[r])for r in sorted(I)))
 write('summary',sums);write('branches',details)
 (root/version/'cases.json').write_text(json.dumps(cs,indent=2))
