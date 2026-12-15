"""Sensitivity to the location of stray inductance. Only model cases."""
from study import *
if __name__=='__main__':
 with work():
  a=[];b=[];sets={}
  for r in [220,330,470]:
   for k,spec in [('off150',dict(kind='off',load=150,late=509)),('combined',cases()['combined']),('lowSourceL',dict(lt=20,ld=12,ls=.05,li=.3,knee=84,late=509)),('drainL',dict(lt=30,ld=30,ls=.15,li=1,knee=84,late=509)),('lowSupply',dict(supply=10.4)),('smallCap',dict(cap=122/148,ctvs=.1,ls=.1,li=.3,ld=12,lt=20,late=509))]:
    name=k+str(r);sets[name]=dict(rg=r,**spec)
    su,rr=test(name,name in ('off150220','lowSourceL220'),**sets[name]);a.append(su);b+=rr
    write('compare',a);write('compare_branches',b)
  (base/'compare_cases.json').write_text(json.dumps(sets,indent=2))
