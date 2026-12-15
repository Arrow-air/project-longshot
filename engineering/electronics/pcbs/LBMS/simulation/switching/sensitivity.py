"""Cross-check gate charge with a different assumed Cgd(Vgd) shape."""
from study import *
import switch
def second(*args,**kw):
 cap=kw.get('cap',1)
 model=mdl(*args,**kw).replace('A=0.073','A=0.6')
 return model.replace(f'Cgdmax={2.4*cap}n',f'Cgdmax={3.5*cap}n')
if __name__=='__main__':
 with work():
  switch.mdl=second
  print('steeper Cgd',calibrate(second()),flush=True)
  sums=[];out=[]
  for n,a in cases().items():
   if n in ['nominal','late','combined','refine'] or n.startswith(('R','longR')) and n[-3:] in ['100','220','330','470','680']:
    s,w=test('fast_'+n,n in ['nominal','combined'],**a)
    sums.append(s);out+=w;write('fast_summary',sums);write('fast_branches',out)
