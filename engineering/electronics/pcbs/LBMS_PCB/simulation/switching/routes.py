"""Path lengths from actual KiCad track and arc centerlines, leaving out pad traversal."""
import json,math,heapq,csv
from collections import defaultdict
from pathlib import Path
base=Path(__file__).parent
d=json.loads((base/'tracks.json').read_text())
pairs=list(zip([501,504,505,507,508,509,510],[510,514,518,525,528,536,540]))
def path(name,src,end):
 graph=defaultdict(list)
 def add(a,b,l,v=0):
  graph[a].append((b,l,v));graph[b].append((a,l,v))
 vias=[]
 for net,l,p,q,length,w in d['tracks']:
  if name!=net:continue
  if l=='via':vias.append(p);continue
  add((l,*p),(l,*q),length)
 for i,p in enumerate(vias):
  for vertex in list(graph):
   if vertex[0] in ('pad','via'):continue
   if math.dist(p,vertex[1:])<.426:add(vertex,('via',i),0,.5)
 for net,r,l,p,box in d['pads']:
  if net!=name:continue
  x,y,u,v=box
  for vertex in list(graph):
   if vertex[0]==l and x-.01<=vertex[1]<=u+.01 and y-.01<=vertex[2]<=v+.01:add(vertex,('pad',r),0)
 h=[(0,0,('pad',src),[])];visited=set()
 while h:
  l,count,node,steps=heapq.heappop(h)
  if node in visited:continue
  visited.add(node)
  if node==('pad',end):return l,int(count),steps
  for nxt,w,v in graph[node]:heapq.heappush(h,(l+w,count+v,nxt,steps+[(nxt,w)]))
 raise ValueError((name,src,end,len(visited)))
def paths():
 rows=[];routes=[]
 for q,r in pairs:
  a,av,steps=path('/BMS_SWITCH/SWITCHED_GATE_V','U507.5',f'R{r}.1')
  b,bv,_=path(f'Net-(Q{q}-G)',f'R{r}.2',f'Q{q}.1')
  rows.append([q,r,a,av,b,bv]);routes.append(steps)
 common=sum(z[0][1] for z in zip(*routes) if all(t==z[0] for t in z))
 return rows,common
if __name__=='__main__':
 rows,common=paths()
 with open(base/'routes.csv','w')as f:
  w=csv.writer(f);w.writerow('FET Rgate driver_to_R_mm driver_to_R_vias R_to_gate_mm R_to_gate_vias shared_all_mm'.split())
  for q,r,a,av,b,bv in rows:
   w.writerow([f'Q{q}',f'R{r}',round(a,4),av,round(b,4),bv,round(common,4)])
   print(q,r,round(a,2),av,round(b,2),bv,round(common,2))
