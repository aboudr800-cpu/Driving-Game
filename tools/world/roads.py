"""The roads, stops and neighborhoods of the big map, first draft, and the picture of it without its words. After land.py.
    python tools/world/roads.py WORK        Makes marks.json and the picture that draw.cjs puts the words on."""
import sys
import json,numpy as np,pickle
from scipy import ndimage as nd
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.interpolate import splprep,splev
from PIL import Image,ImageDraw,ImageFilter
S=sys.argv[1]+'/';z=np.load(S+'w2.npz');H,sea,lake,wc,mt,X,Y,fl=(z[k] for k in 'H sea lake wc mt X Y fl'.split());wf=z['wf'];Hh,W=H.shape;K=14.;rng=np.random.default_rng(5);p=lambda x,y:(np.asarray(x)*1000/K,np.asarray(y)*1000/K)
gy,gx=np.gradient(H,K);sl=np.hypot(gx,gy);l=np.clip(.86-(gx*.62+gy*.78),.28,1.42);n1=nd.gaussian_filter(rng.normal(size=H.shape),1.2)*2.4;n2=nd.gaussian_filter(rng.normal(size=H.shape),10)*22;C=lambda *c:np.array(c,float)
ds=nd.distance_transform_edt(sea)*K;dl=nd.distance_transform_edt(~sea)*K;f=lambda a,b,x:np.clip((x-a)/(b-a),0,1)[...,None]
wood=f(-.35,.45,fl*.8+n2*.5+mt*.55-wc*3+wf*1.6);grass=C(118,128,72)+f(0,420,H)*C(6,-6,4);c=grass*(1-wood)+C(46,70,40)*wood;dry=f(.1,.9,wc+n2*.25*wc);c=c*(1-dry)+(C(158,136,94)*(1-f(.25,.7,sl)*.35)*(1-f(-.2,.6,n2-.1)*.0)+0)*dry
bush=(f(.2,.9,n1+n2*.4)*.35)*dry;c=c*(1-bush)+C(92,96,58)*bush;rock=f(.42,.85,sl+n1*.05)*(1-dry*.5);c=c*(1-rock)+C(134,124,112)*rock;snow=f(900,1200,H+n2*90-sl*160)*(1-f(0,.3,wc));c=c*(1-snow)+C(240,244,250)*snow
beach=(f(70,25,dl+n1*8)*f(.30,.12,sl))*(~sea)[...,None];c=c*(1-beach)+C(226,208,166)*beach;c=c*l[...,None]+n1[...,None]*5
w=C(16,62,98)+C(26,92,96)*np.exp(-ds/330)[...,None]+C(70,70,40)*np.exp(-ds/55)[...,None]+nd.gaussian_filter(rng.normal(size=H.shape),(1,3))[...,None]*4+n2[...,None]*2;w=w+np.exp(-((ds-18)/12)**2)[...,None]*C(70,70,62)*f(-.5,.6,n2)
rgb=np.where(sea[...,None],w,np.where(lake[...,None],C(28,84,104)+n1[...,None]*2,c))
# ---- city: districts with their own directions, blocks, towers and their shadows
def mask(P): I=Image.new('L',(W,Hh));ImageDraw.Draw(I).polygon([tuple(map(float,p(*q))) for q in P],fill=255);return nd.gaussian_filter(np.array(I).astype('f4')/255,22)
city=np.maximum(mask([(14.2,12.4),(15.4,10.0),(18.4,8.6),(20.9,8.6),(21.6,12),(22.4,14),(21.4,16.2),(18.3,15.9),(16,14.4)]),mask([(23.4,8.8),(26.2,9.4),(27.2,11.4),(28.9,13.4),(28.4,16),(25.4,15.8),(23.8,12)]))+n2*.10+fl*.55*(1-np.exp(-ds*0-dl/400))+nd.gaussian_filter(rng.normal(size=H.shape),4)*2.2;
for a,b_,r in ((8.75,8.5,.62),(24.7,7.75,.6),(33.55,8.1,.62),(33.2,13.0,.55),(11.9,12.75,.6),(8.6,10.9,.0)): city=np.maximum(city,1.05-.55*((X-a)**2+(Y-b_)**2)/max(r,.01)**2+n2*.2+fl*.45)
city[(np.abs(X-31.05)<1.25)&(np.abs(Y-8.95)<1.0)]=0
core=nd.gaussian_filter(1.*(city>.62),30)>.1;ok=core&(city>.45)&~sea&(dl>80)&(sl<.22)&~lake
sites=[(15.6,12,.15),(17.2,10.4,-.3),(19.2,9.8,.05),(17.6,13.2,.5),(19.6,12.2,-.12),(19.9,14.4,.25),(25,10.5,.35),(25.2,13,-.2),(27.2,14.2,.1),(27,12,-.35),(8.75,8.5,.3),(24.7,7.75,-.25),(33.55,8.1,.2),(33.2,13.0,.1),(11.9,12.75,-.4)];D=np.argmin(np.stack([(X+n2*.25-a)**2+(Y-b)**2 for a,b,_ in sites]),0);I=Image.fromarray(np.clip(rgb,0,255).astype('u1'));Z=3;I=I.resize((W*Z,Hh*Z),Image.LANCZOS);d=ImageDraw.Draw(I);base=np.clip(rgb,0,255)
dt=np.array([19.75,13.7]);B=[]
for k,(a,b,t) in enumerate(sites):
    ct,st=np.cos(t),np.sin(t)
    for u in np.arange(-2.6,2.6,.15):
        for v in np.arange(-2.6,2.6,.098):
            x,y=a+u*ct-v*st,b+u*st+v*ct;i,j=int(y*1000/K),int(x*1000/K)
            if 0<=i<Hh and 0<=j<W and ok[i,j] and D[i,j]==k: B.append((y,x,ct,st,np.exp(-((x-dt[0])**2+(y-dt[1])**2)/.75)+.35*np.exp(-((x-25.3)**2+(y-12.6)**2)/.3),k))
B.sort();q=lambda x,y:(x*1000/K*Z,y*1000/K*Z);quad=lambda x,y,ct,st,a,b:[q(x+u*a*ct-v*b*st,y+u*a*st+v*b*ct) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))]
for y,x,ct,st,t,k in B: d.polygon(quad(x,y,ct,st,.076,.050),fill=(104,104,106))
for y,x,ct,st,t,k in B:
    g=rng.random()
    if g<.05 and t<.4: d.polygon(quad(x,y,ct,st,.066,.040),fill=(84,122,62));continue
    d.polygon(quad(x,y,ct,st,.068,.042),fill=(150,148,140) if t>.25 else (132,138,112))
    for u in np.arange(-.052,.06,.026 if t<.35 else .036):
        for v in (-.02,.02):
            if rng.random()<.12: continue
            h=(.012+.05*rng.random()*t+.16*t*rng.random()**2) if t>.12 else .008;s1=.009+.004*rng.random();cx,cy=x+u*ct-v*st,y+u*st+v*ct;m_=[(cx+a*s1*ct-b*s1*st,cy+a*s1*st+b*s1*ct) for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
            d.polygon([q(e+h*.8,g_+h*.55) for e,g_ in m_]+[q(*e) for e in m_][::-1],fill=(58,62,66));tone=rng.choice([0,1,2]);col=[(214,212,206),(176,150,132),(150,164,176)][tone] if t>.12 else [(204,196,184),(170,104,82),(140,134,128)][tone];d.polygon([q(*e) for e in m_],fill=tuple(int(c_*(.9+.2*rng.random())) for c_ in col))
# airport and port
def rect(cx,cy,a,b,t,col): ct,st=np.cos(t),np.sin(t);d.polygon(quad(cx,cy,ct,st,a,b),fill=col)

# ---- roads
def spline(P,loop=False,n=900):
    P=np.array(P+[P[0]] if loop else P,float);t,_=splprep(P.T,s=0,per=loop,k=min(3,len(P)-1));return np.array(splev(np.linspace(0,1,n),t)).T
F=4;h=H[::F,::F];R_,C_=h.shape;bad=nd.minimum_filter(H,9)[::F,::F]<0;bad|=nd.maximum_filter(lake,9)[::F,::F];idx=np.arange(R_*C_).reshape(R_,C_);rows=[]
for a,b in ((0,1),(1,0),(1,1),(1,-1),(1,2),(2,1),(1,-2),(2,-1),(1,3),(3,1),(1,-3),(3,-1)):
    s0=(slice(0,R_-a),slice(max(0,-b),C_-max(0,b)));s1=(slice(a,R_),slice(max(0,b),C_-max(0,-b)));L=np.hypot(a,b)*F*K;g=np.abs(h[s1]-h[s0])/L;co=L*(1+(g/.055)**2.2)+np.where(bad[s0]|bad[s1],1e5,0);rows.append((idx[s0].ravel(),idx[s1].ravel(),co.ravel()))
G=coo_matrix((np.concatenate([r[2] for r in rows]),(np.concatenate([r[0] for r in rows]),np.concatenate([r[1] for r in rows]))),shape=(R_*C_,)*2).tocsr()
def wind(*P):
    out=[]
    for a,b in zip(P,P[1:]):
        i,j=(int(q_[1]*1000/K/F)*C_+int(q_[0]*1000/K/F) for q_ in (a,b));_,pr=dijkstra(G,directed=False,indices=i,return_predecessors=True);L=[j]
        while L[-1]!=i and pr[L[-1]]>=0:L.append(pr[L[-1]])
        L=np.array(L[::-1]);out.append(np.c_[(L%C_+.5)*F*K/1000,(L//C_+.5)*F*K/1000])
    P=np.concatenate(out);P=P[np.r_[True,np.hypot(*np.diff(P,axis=0).T)>1e-6]];return np.c_[nd.gaussian_filter1d(P[:,0],1.1,mode='nearest'),nd.gaussian_filter1d(P[:,1],1.1,mode='nearest')]
ring=spline([(20.0,11.2),(20.9,13.0),(22.8,13.55),(24.9,13.0),(26.4,11.3),(28.6,10.3),(32.4,11.1),(34.9,9.6),(35.1,6.6),(33.0,4.6),(29.8,3.6),(26.6,4.0),(24.0,5.4),(20.8,6.7),(17.4,7.4),(14.8,6.7),(12.6,6.6),(11.6,8.3),(12.0,10.0),(14.2,10.9),(17.2,9.7)],True)
can=[]
o=pickle.load(open(S+'maps.pkl','rb'));_,_,CP,CR=o['canyon']
for r in CR:P=CP[r[0]:r[0]+r[1]:3][:,[0,2]]/1000+(5.8,15.2);can.append(np.r_[P,P[:1]] if r[2] else P)
at=lambda P,x,y:tuple(P[np.argmin(np.hypot(P[:,0]-x,P[:,1]-y))]);ct=can[0]
coastr=[wind(at(ct,10.05,15.15),(12.3,13.6),(13.6,12.5),(15.6,12.7),(17.6,14.0),(20.2,14.9),(20.9,13.0)),wind((25.2,12.9),(26.4,14.6),(28.3,14.6),(30.0,13.6),(32.0,14.0),(34.0,12.2),at(ring,33.6,10.7))]
FR=np.load(S+'forest/roads.npz');fo=[FR[k][::4,:2]/1000+(5.6,4.6) for k in FR];fo[0]=np.r_[fo[0],fo[0][:1]]
touge=[wind((17.4,7.4),(17.3,4.6),(16.6,2.6),(20.4,2.0),(24.0,5.4)),wind((26.6,4.0),(24.9,5.2),(26.2,6.9),(29.0,6.2),(29.8,3.6)),wind(at(ct,9.75,11.4),(12.0,10.0)),wind(at(fo[0],10.2,5.6),(12.6,6.6)),wind(at(fo[0],6.5,7.0),at(ct,6.6,12.1)),wind((26.4,11.3),(27.4,8.2),(26.2,6.9)),wind(at(ring,22.0,6.4),(24.7,7.75),(26.0,6.85)),wind(at(ring,13.0,10.9),(11.9,12.75),(12.3,13.6)),wind(at(ring,35.2,8.0),(33.55,8.1),(32.1,9.6))]
def stroke(P,wd,col,edge=None,ew=0):
    L=[q(*a) for a in P]
    if edge: d.line(L,fill=edge,width=wd+ew,joint='curve')
    d.line(L,fill=col,width=wd,joint='curve')
for P in touge+can+fo: stroke(P,6,(236,232,220),(62,60,56),5)
for P in coastr: stroke(P,8,(250,240,206),(62,60,56),6)
stroke(ring,14,(255,206,74),(70,56,24),7)
# the track
RS,RC,RP,RR=o['racepark'];T0=np.array([31.05,9.55])
for i,r in enumerate(RR):
    if i>4: continue
    P=RP[r[0]:r[0]+r[1]:2][:,[0,2]]/1000+T0;P=np.r_[P,P[:1]] if r[2] else P;stroke(P,8 if i<2 else 4,(236,52,60) if i<2 else (225,225,225),(40,40,42),4)
stroke(np.r_[[(30.2,9.56)],wind((30.0,9.75),at(ring,29.3,10.3))],6,(236,232,220),(62,60,56),5)
I=I.resize((W*2,Hh*2),Image.LANCZOS) if 0 else I;I.save(S+'land3.jpg',quality=92);I.resize((W,Hh),Image.LANCZOS).save(S+'land2.jpg',quality=94);le=lambda P:np.hypot(*np.diff(P,axis=0).T).sum()/1.609;print('forest %.0f'%sum(map(le,fo)));print('miles: ring %.0f canyon %.0f coast %.0f mountain %.0f'%(le(ring),sum(map(le,can)),sum(map(le,coastr)),sum(map(le,touge))),len(B))


pt=lambda P,f_:[float(v) for v in P[int(f_*(len(P)-1))]]
rg=lambda x,y:[float(v) for v in at(ring,x,y)]
M=[]
for nm,i in (('Coastline Gas',3144),('Summit Gas',7441),('Seaside Diner',2248),('Bluff Point',2520),('Canyon Rim',4744),('Eagle Pass',11938)): M.append((nm,'gas' if 'Gas' in nm else 'food' if 'Diner' in nm else 'photo',[float(v) for v in CP[i,[0,2]]/1000+(5.8,15.2)]))
for k_,nm,q_ in json.load(open(S+'forest/spots.json')): M.append((nm,'gas' if k_=='gas' else 'photo',[q_[0]*12.288/1100-6.144+5.6,q_[1]*12.288/1100-6.144+4.6]))
for nm,k_,q_ in (('West Rest Stop','rest',rg(13.6,10.9)),('Mountain View Rest Stop','rest',rg(19.4,7.0)),('Lakeside Rest Stop','rest',rg(30.6,3.7)),('Race Park Rest Stop','rest',rg(31.6,11.1)),('Snow Pass Overlook','photo',pt(touge[0],.47)),('Lake Overlook','photo',pt(touge[1],.55)),('Bay Bridge View','photo',rg(22.8,13.55)),('Shoreline Park','photo',pt(coastr[0],.32)),('East Beach','photo',pt(coastr[1],.62)),('Harbor Gas','gas',pt(coastr[0],.62)),('Eastside Gas','gas',pt(coastr[1],.22))): M.append((nm,k_,q_))
json.dump(M,open(S+'marks.json','w'));print(len(M))
