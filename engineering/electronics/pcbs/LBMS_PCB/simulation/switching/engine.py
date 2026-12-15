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
def simulate(net,expressions):
 errors.clear()
 Path('case.cir').write_text(net)
 run('source case.cir');run('run')
 run('set wr_singlescale');run('wrdata tmp.dat '+expressions)
 run('destroy all');run('remcirc')
 if errors:raise RuntimeError(errors)
 a=np.loadtxt('tmp.dat')
 assert np.isfinite(a).all()
 return a.T
def mdl(name='main',vt=3,cap=1,bv=165,rd=1):
 return f'.model {name} VDMOS(Vto={vt} Kp=190 Lambda=0.005 Rd={1.85*rd}m Rs={.70*rd}m Rg=1.5 Cgdmax={2.4*cap}n Cgdmin={24*cap}p A=0.073 Cgs={9.45*cap}n Cjo=5.9n Vj=0.8 M=0.5 Is=50p Rb=2m BV={bv} IBV=1m)'
def calibrate(model):
 net=f"""Gate charge proxy. 20 A current source and 75 V idealized clamp
V1 bus 0 75
I1 0 d 20
Dcl d bus fast
.model fast D(Is=10m N=.1 Rs=.1m)
Ig 0 g PULSE(0 10m .1u 1n 1n 50u 100u)
Roff g 0 100meg
M1 d g 0 main
{model}
.options method=gear reltol=1e-4
.save all
.tran 10n 26u 0 10n
.end"""
 t,d,g=simulate(net,'v(d) v(g)')
 Q=(t*1e6-.1005)*10
 vals=[Q[np.where(p)[0][0]]for p in (d<74.25,d<.75,g>=10)]
 return [*vals,vals[1]-vals[0],np.interp(10,g,d)/20*1000]
