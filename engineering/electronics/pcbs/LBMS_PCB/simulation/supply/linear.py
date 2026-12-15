import csv
with open('ldo.csv','w')as f:
 w=csv.writer(f);w.writerow(['input_V','I_A','power_W','theta_K_W','ambient_C','extrapolated_Tj_C','over125'])
 for vcc in [5,5.1]:
  for current in [.05,.15,.25,.35,.45,.55,.6]:
   for ta in [25,40,60]:
    for th in [75,100.7,140]:
     p=(vcc-3.3)*current;w.writerow([vcc,current,p,th,ta,ta+p*th,ta+p*th>125])
with open('uvlo.csv','w')as f:
 w=csv.writer(f);w.writerow(['Rtop_ohm','Rbot_ohm','start_V','stop_V','Uin_on_V','Uin_off_V'])
 for r1 in [.99,1.,1.01]:
  for r2 in [.99,1.,1.01]:
   for u,d in [(1.45,1.35),(1.5,1.4),(1.55,1.44)]:
    k=1+23.5*r1/r2;w.writerow([4.7e6*r1,2e5*r2,u,d,u*k,d*k])
