"""Steady temperature of the P08 charge pair Q201/Q202 on the real copper of the board.
   python3 thermal.py geometry.json thermal_rev42.csv   (NumPy, SciPy, Pillow; about 2 minutes)

Six copper layers on 0.5 mm cells. Cells of one net conduct through copper, different nets only through the FR4 gap
that lies between them on a 0.1 mm raster. Vias have 18 um plating. The six shunts, the MOSFET bodies and, in two
cases, the busbar bolts (0.10 W/K each) carry heat as well. Heat sources: both MOSFETs and F201 with its copper.
F201 since Littelfuse PCN EFU135-22 (June 2025): 1.30 mOhm cold, 110 mV at 40 A, so 2.75 mOhm warm at 40 A. In between
the resistance is taken to rise with the square of the current. Copper 0.54 mOhm, all of it placed at the fuse pads.
Not in the model: J35 blades and cables, the lid, the cells, losses of the main current. Nothing was measured."""
import csv, json, sys
import numpy as np, scipy.sparse as sp, scipy.sparse.linalg as sla
from PIL import Image, ImageDraw
D=json.load(open(sys.argv[1])); f,c=.1,.5; n=5; k=2; KC,KF=390.,.30
W,H=int(D['w']/f)+1,int(D['h']/f)+1
def paint(im,poly,val):
    o,hs=poly; o=[(x/f,y/f) for x,y in o]
    if len(o)<3: return
    if not hs: ImageDraw.Draw(im).polygon(o,fill=val); return
    xs=[p[0] for p in o]; ys=[p[1] for p in o]; a,b=int(min(xs))-1,int(min(ys))-1; w,h=int(max(xs))+2-a,int(max(ys))+2-b
    m=Image.new('1',(w,h),0); d=ImageDraw.Draw(m); d.polygon([(x-a,y-b) for x,y in o],fill=1)
    for q in hs:
        if len(q)>2: d.polygon([(x/f-a,y/f-b) for x,y in q],fill=0)
    im.paste(val,(a,b,a+w,b+h),m)
R=[]
for o in D['lay']:
    im=Image.new('I',(W,H),0)
    for net_,p in o: paint(im,p,net_)
    R.append(np.array(im))
e=Image.new('I',(W,H),0); [paint(e,p,1) for p in D['edge']]; e=np.array(e)
ny,nx=H//n,W//n; ed=e[k:ny*n:n,k:nx*n:n][:ny,:nx]>0
net=np.array([r[k:ny*n:n,k:nx*n:n][:ny,:nx] for r in R])*ed
z=np.array([.203,.411,.292,.411,.203])*1e-3; tcu=np.array([70,61,61,61,61,70])*1e-6
tfr=np.array([z[0]/2]+[(z[i]+z[i+1])/2 for i in range(4)]+[z[4]/2])
N=6*ny*nx; ix=np.arange(N).reshape(6,ny,nx); I,J,G=[],[],[]
def link(a,b,g): I.append(a.ravel()); J.append(b.ravel()); G.append(np.broadcast_to(g,a.shape).ravel())
for l in range(6):
    for ax in (0,1):
        A,B=(np.s_[:,:-1],np.s_[:,1:]) if ax else (np.s_[:-1,:],np.s_[1:,:])
        a=net[l][A]; on=ed[A]&ed[B]; yy,xx=np.mgrid[0:a.shape[0],0:a.shape[1]]; y0,x0=yy*n+k,xx*n+k
        free=np.zeros(a.shape); brk=np.zeros(a.shape,bool)
        for s in range(n+1):
            q=R[l][y0+(0 if ax else s),x0+(s if ax else 0)]; free+=(q==0)*(s>0); brk|=q!=a
        same=~brk&(a>0)
        link(ix[l][A],ix[l][B],on*np.where(same,KC*tcu[l]+KF*tfr[l],KF*tfr[l]*n/np.maximum(free,1)))
for l in range(5): link(ix[l],ix[l+1],ed*KF*(c*1e-3)**2/z[l])
for x,y,d,q in D['via']:
    a,b=min(int(y/f)//n,ny-1),min(int(x/f)//n,nx-1); ls=[l for l in range(6) if net[l][a,b]==q]
    for u,v in zip(ls,ls[1:]): link(np.array([ix[u,a,b]]),np.array([ix[v,a,b]]),KC*np.pi*d*1e-3*18e-6/z[u:v].sum())
yy,xx=np.mgrid[0:ny,0:nx]; X,Y=xx*c+c/2,yy*c+c/2
def cells(ref,num):
    q=D['pos'][ref]; l=5 if q['back'] else 0
    return np.concatenate([ix[l][(X>p[1])&(X<p[3])&(Y>p[2])&(Y<p[4])] for p in q['pads'] if p[0] in num])
def bridge(a,b,g): m=max(len(a),len(b)); link(np.resize(a,m),np.resize(b,m),g/m)
for i in range(1,7): bridge(cells(f'RS20{i}','1'),cells(f'RS20{i}','4'),2.44e-8*320/.3e-3)
for r in ('Q201','Q202','Q501','Q504','Q505','Q507','Q508','Q509','Q510'): bridge(cells(r,'9'),cells(r,'2345678'),1.)
I,J,G=map(np.concatenate,(I,J,G)); m=G>0; I,J,G=I[m],J[m],G[m]
bolts=[]
for r in ('PAD1','PAD2'):
    p=D['pos'][r]['pads']; a,b=min(q[1] for q in p),max(q[3] for q in p)
    bolts+=[(a+t*(b-a),np.mean([(q[2]+q[4])/2 for q in p])) for t in (.125,.375,.625,.875)]
O={'Q201':cells('Q201','9'),'Q202':cells('Q202','9'),'F201':cells('F201','12'),'RT102':cells('RT102','12')}
def influence(h,gb):
    s=np.zeros(N); s[ix[0][ed]]=s[ix[5][ed]]=h*(c*1e-3)**2
    if gb:
        for bx,by in bolts: i=ix[0][(np.hypot(xx*c-bx,yy*c-by)<4)&ed]; s[i]+=gb/len(i)
    dg=s.copy(); np.add.at(dg,I,G); np.add.at(dg,J,G); dg[dg==0]=1
    A=sp.csr_matrix((np.r_[-G,-G,dg],(np.r_[I,J,np.arange(N)],np.r_[J,I,np.arange(N)])),shape=(N,N))
    P=sla.LinearOperator((N,N),matvec=lambda v:v/dg); K={}
    for r in ('Q201','Q202','F201'):
        q=np.zeros(N); q[O[r]]=1/len(O[r]); t,info=sla.cg(A,q,rtol=1e-7,maxiter=60000,M=P)
        assert info==0 and abs((s*t).sum()-1)<1e-3; K[r]={o:t[j].mean() for o,j in O.items()}
    return K
# RDS(on) at 25 C and the 7 to 8 V of the VOM1271T, typical curves of the data sheets; normalized curve by eye
T9=[-50,0,25,50,75,100,125,150,175]; F9=[.62,.86,1,1.15,1.33,1.53,1.77,2.0,2.28]
PART={'IPT015N10N5, 100 V, typ':1.35,'IPT020N13NM6, 135 V, typ at 8 V':1.83,'IPT020N13NM6, 135 V, typ at 7 V':1.95,'IPT020N13NM6, 135 V, high at 7 V':1.95*2.3/1.83,
      'IPT025N15NM6, 150 V, typ at 8 V':2.35,'IPT025N15NM6, 150 V, typ at 7 V':2.70,'IPT025N15NM6, 150 V, high at 7 V':2.70*2.9/2.4}
def steady(K,r25,amps,ta):
    j=[ta+40.]*2
    for _ in range(300):
        p=[amps**2*r25*1e-3*np.interp(t,T9,F9) for t in j]; pf=amps**2*(1.30+(2.75-1.30)*(amps/40)**2+.54)*1e-3
        t={o:ta+p[0]*K['Q201'][o]+p[1]*K['Q202'][o]+pf*K['F201'][o] for o in O}
        w=[t['Q201']+.38*p[0],t['Q202']+.38*p[1]]
        if max(abs(a-b) for a,b in zip(j,w))<.01: break
        j=[(a+b)/2 for a,b in zip(j,w)]
    return sum(p),max(j),t['F201'],t['RT102']
with open(sys.argv[2],'w',newline='') as g:
    w=csv.writer(g); w.writerow('case,part,ambient_C,current_A,pair_W,junction_C,F201_pads_C,RT102_C,current_for_125C_A,at_RT102_85C_current_A,at_RT102_85C_junction_C,at_RT102_85C_F201_pads_C'.split(','))
    for name,h,gb in (('board alone, 8 W/m2K',8,0),('busbars bolted on, 8 W/m2K',8,.1),('busbars bolted on, 5 W/m2K',5,.1)):
        K=influence(h,gb)
        for part,r in PART.items():
            lim=max(a for a in np.arange(5,40.01,.25) if steady(K,r,a,40)[1]<=125)
            trip=next((a,q) for a in np.arange(10,60,.25) for q in [steady(K,r,a,40)] if q[3]>=85); show=lambda v:round(v) if v<=175 else 'above 175'
            for amps in (10,20,25,30):
                q=steady(K,r,amps,40); w.writerow([name,part,40,amps,round(q[0],1),*map(show,q[1:]),lim,trip[0],show(trip[1][1]),show(trip[1][2])])
