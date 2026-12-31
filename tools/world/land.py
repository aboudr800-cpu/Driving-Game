"""The land of the big map, first draft: 36 by 21 km at 14 m, new country with the forest and the canyon set into it, and the ground of the race park made flat.
    python tools/world/old_maps.py WORK; python tools/world/land.py WORK        WORK/forest: land.npz and roads.npz of tools/forest_land.py and forest_roads.py. Makes w2.npz, w2.png."""
import sys
import pickle,json,numpy as np,time
from scipy import ndimage as nd
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.interpolate import splprep,splev
from PIL import Image,ImageDraw,ImageFilter
from numba import njit
S=sys.argv[1]+'/';rng=np.random.default_rng(11);K=14.;W,Hh=2580,1500;X,Y=np.meshgrid((np.arange(W)+.5)*K/1000,(np.arange(Hh)+.5)*K/1000)
def noise(sc,oc,seed,ridge=False):
    r=np.random.default_rng(seed);o=np.zeros((Hh,W),'f4');a=1;t=0
    for k in range(oc):
        q=sc/2**k;g=r.normal(size=(int(Hh*K/1000/q)+5,int(W*K/1000/q)+5));v=nd.map_coordinates(g,[Y/q+1+.3*k,X/q+1+.7*k],order=3)*.8;v=1-np.abs(v)*1.5 if ridge else v;o+=v*a;t+=a;a*=.5
    return o/t
wx,wy=noise(2.2,6,1)*.95,noise(2.2,6,2)*.95
def poly(P,sm=0):
    I=Image.new('L',(W,Hh));ImageDraw.Draw(I).polygon([(x*1000/K,y*1000/K) for x,y in P],fill=1);return np.array(I)>0
coast=[(-1,-1),(38,-1),(38,13.6),(35.6,14.6),(33.2,13.7),(31.4,15.0),(29.6,14.3),(28,15.6),(26,15.0),(25.0,13.7),(24.3,12.2),(24.2,10.5),(23.1,9.2),(21.7,8.7),(20.7,9.6),(20.4,11.0),(21.1,12.3),(21.6,13.9),(20.9,15.3),(19.4,15.5),(18.2,14.5),(16.6,13.9),(15.2,12.9),(13.6,13.0),(12.4,14.1),(11.7,14.3),(11,14.9),(9,17),(0,30),(-1,30)]
def warp(M):return nd.map_coordinates(M.astype('f4'),[np.arange(Hh)[:,None]+wy*1000/K*.8,np.arange(W)[None]+wx*1000/K*.8],order=1,mode='nearest')>.5
land=warp(poly(coast))
for cx,cy,rx,ry in (): land|=((X+wx*.8-cx)/rx)**2+((Y+wy*.8-cy)/ry)**2<1
d=nd.distance_transform_edt(land)*K/1000-nd.distance_transform_edt(~land)*K/1000
pk=lambda x,y,r:np.exp(-(((X-x)**2+(Y-y)**2)/r**2))
mt=np.clip(1.25*pk(17,2.8,4.4)+.95*pk(23.5,2.2,3.6)+.35*pk(12,2.6,2.6)+.6*pk(31.5,2.4,3.6)+.35*pk(35.5,8.5,2.4)+.32*pk(3,2,5),0,1.6)
rg=noise(3.4,6,5,True);fl=noise(2.4,5,6);H=np.clip(d,0,1.4)*22+np.clip(d,0,5)*14*(1+fl)+np.clip(d/2.2,0,1)*mt*(620+900*np.clip(rg,0,1)**1.5)*1.0+np.clip((d-.6)/1.8,0,1)*(55+95*np.clip(noise(1.5,5,9,True),0,1))*(1-np.exp(-((X-20.5)**2/16+(Y-12.5)**2/9)))
isl=(Y>15.9)&land;H=np.where(isl,np.clip(d,0,1)*150*(1+.6*fl)+3,H)
# the real canyon
o=pickle.load(open(S+'maps.pkl','rb'));cs,CC,CP,CR=o['canyon'];q=cs/len(CC);CX,CZ=(X-5.8)*1000,(Y-15.2)*1000;cy=nd.map_coordinates(nd.uniform_filter(CC.astype('f4'),3),[(CZ+cs/2)/q-.5,(CX+cs/2)/q-.5],order=1,mode='nearest');wc=np.clip(np.minimum(cs/2-CX,(CZ+cs/2)*.55)/1700,0,1);wc=wc*wc*(3-2*wc);cl=cy>1
FH=np.load(S+'forest/land.npz')['h'];FX,FZ=(X-5.6)*1000,(Y-4.6)*1000;fy=nd.map_coordinates(nd.uniform_filter(FH,3),[(FZ+6144)/4-.5,(FX+6144)/4-.5],order=1,mode='nearest');wf=np.clip(np.minimum(6100-FX,4600-FZ)/1700,0,1);wf=wf*wf*(3-2*wf);H=H*(1-wf)+(np.maximum(fy,0)+20)*wf;flk=(fy<0)&(wf>.9)
H=np.where(land|(wc>.0)&cl,H,-30);H=H*(1-wc)+np.where(cy>800,800+(cy-800)*.3,cy)*wc;sea0=np.where(wc>.5,~cl,~land&(wc<.5));H=np.where(sea0,-10,np.maximum(H,2))
# lakes
lake=flk.copy()
for cx,cy_,rx,ry,lv in ((26.9,5.6,1.6,.75,210),):
    e=((X+wx*1.3-cx)/rx)**2+((Y+wy*1.1-cy_)/ry)**2;b=np.clip((e-1)/3.0,0,1);H=np.where((e<4)&(H>0),lv+4+(H-lv)*b,H);lake|=e<1;H[e<1]=lv
@njit(cache=True)
def erode(h,n,seed):
    np.random.seed(seed);R,C=h.shape
    for _ in range(n):
        x=np.random.random()*(C-3)+1;y=np.random.random()*(R-3)+1;dx=dy=0.;v=1.;w=1.;s=0.
        for k in range(70):
            i,j=int(y),int(x);u,t=x-j,y-i;a,b,c,e=h[i,j],h[i,j+1],h[i+1,j],h[i+1,j+1];gx=(b-a)*(1-t)+(e-c)*t;gy=(c-a)*(1-u)+(e-b)*u;h0=a*(1-u)*(1-t)+b*u*(1-t)+c*(1-u)*t+e*u*t
            if h0<4:break
            dx=dx*.1-gx*.9;dy=dy*.1-gy*.9;l=(dx*dx+dy*dy)**.5
            if l<1e-6:break
            dx/=l;dy/=l;x+=dx;y+=dy
            if x<1 or y<1 or x>=C-2 or y>=R-2:break
            i2,j2=int(y),int(x);u2,t2=x-j2,y-i2;h1=h[i2,j2]*(1-u2)*(1-t2)+h[i2,j2+1]*u2*(1-t2)+h[i2+1,j2]*(1-u2)*t2+h[i2+1,j2+1]*u2*t2;dh=h1-h0;cap=max(-dh,.4)*v*w*4
            if s>cap or dh>0:
                q=min(dh,s) if dh>0 else (s-cap)*.3;s-=q
            else: q=-min((cap-s)*.3,-dh)
            h[i,j]+=q*(1-u)*(1-t);h[i,j+1]+=q*u*(1-t);h[i+1,j]+=q*(1-u)*t;h[i+1,j+1]+=q*u*t
            if q<0:s-=0*q; s+=-q
            v=min((v*v+max(-dh,0)*.05)**.5,4.);w*=.985
    return h
H0=H.copy();E=erode(H.astype('f8').copy(),700000,3);E=H0+nd.gaussian_filter(E-H0,.7);E=H0+(E-H0)*np.clip((.95-np.maximum(wc,wf))/.8,0,1);H=np.where(lake|(H0<2),H0,np.clip(E,3,None))
# flat places: city, airport, track, casino mile
def flat(cx,cy,rx,ry,lv,ang=0):
    global H
    a=np.radians(ang);u=(X-cx)*np.cos(a)+(Y-cy)*np.sin(a);v=-(X-cx)*np.sin(a)+(Y-cy)*np.cos(a);e=np.maximum(np.abs(u)/rx,np.abs(v)/ry);b=np.clip((e-1)/2.2,0,1);b=b*b*(3-2*b);H=np.where((H>0)&(e<3.2),lv+(H-lv)*b,H)
TR=(31.0,9.0);AP=(29.0,12.4);flat(*TR,1.5,1.05,120);pass
sea=H<0;np.savez(S+'w2.npz',H=H,sea=sea,lake=lake,wc=wc,wf=wf,mt=mt,X=X,Y=Y,fl=fl);Image.fromarray(np.clip(128+(np.gradient(H,K,axis=1)+np.gradient(H,K,axis=0))*-90,0,255).astype('u1')).resize((1290,750)).save(S+'w2.png');print(H.max(),time.process_time())
