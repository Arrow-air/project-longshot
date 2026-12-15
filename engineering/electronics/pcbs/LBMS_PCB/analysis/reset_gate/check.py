"""Static logic and bounds only. No timing simulation or input protection model."""
from pathlib import Path
import math,csv,itertools
root=Path(__file__).parent
def write(name,items):
 with open(root/(name+'.csv'),'w',newline='') as f:
  csv.writer(f).writerows(items)
truth=[['por','trip_raw','main_set','prior_Q','reset','trip_ok','new_Q','Qbar','invalid_SR']]
for c,b,s,q in itertools.product((0,1),repeat=4):
 # TI 1G97 table in C B A order. A is tied to supply.
 r=(0,0,1,1,0,1,0,1)[c*4+b*2+1]
 assert r==(c|b)
 y=q
 for _ in range(3):
  z=int(not(s or y))
  y=int(not(r or z))
 assert y==(0 if r else 1 if s else q)
 assert (y==z)==bool(r and s)
 truth.append([c,b,s,q,r,1-r,y,z,int(r and s)])
write('logic',truth)
# Upper and lower arms. Leakage positive into the measurement pin.
def calc(v,r1,r2,r3,r4,i):
 hi=r1+r2
 lo=1/(1/r3+1/r4)
 rt=lo*hi/(lo+hi)
 return (v*lo/(lo+hi)-rt*i)*5
rs=(47000*.99,47000*1.01)
t=[['gate_V','adc_ideal_V','estimate_min_V_linear','estimate_max_V_linear','load_uA_nom']]
for v in [0,1,2.5,5,8,10,11,12,13,15]:
 vals=[calc(v,*k) for k in itertools.product(rs,rs,rs,rs,(-1e-6,1e-6))]
 t.append([v,v/5,min(vals),max(vals),v/117500*1e6])
write('divider',t)
print('16 logic cases, including simultaneous set/reset. Release order is not modeled.')
print('Falling threshold range V',2.93*.98,2.93*1.02)
print('Rising threshold range V',2.93*.98*1.009,2.93*1.02*1.015)
print('RC nominal ms',1.88,'99 percent ms',math.log(100)*1.88)
print('11 V scenario',t[7])
for v in (11,12):
 print('Ideal driver V, branch gate before/after',v,v/(1+470/10000),v/(1+470/10000+470/117500))
