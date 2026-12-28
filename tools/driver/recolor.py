# the suit's cloth pictures in black and white, on one sheet of 3 x 2
import glob,numpy as np
from PIL import Image,ImageFilter
from scipy import ndimage as nd
C=512;W=np.array([228,229,231.]);K=np.array([20,20,22.])
def load(n):return np.asarray(Image.open(glob.glob(f'tex/{n}.*')[0]).convert('RGB').resize((C,C),3),float)
def paint(n,base,line,panel=None,dark=None):
    a=load(n);hi=a.max(2);lo=a.min(2);sat=(hi-lo);lum=a@[.3,.59,.11]
    aqua=(a[...,1]-a[...,0]>55);orange=(a[...,0]-a[...,2]>90)&(a[...,0]>140);ivory=(lum>120)&~aqua&~orange;mesh=(a[...,2]-a[...,0]<9)&(lum>38)&(lum<120)
    empty=hi<3;med=np.median(lum[~(aqua|orange|ivory|empty)]);det=np.clip(lum/med,.25,2.2)
    out=base*np.clip(det,.3,1.9)[...,None]**(.55 if base.mean()>99 else .9)
    if base.mean()>99:out=np.minimum(out,246)
    if ivory.any():
        m2=np.median(lum[ivory]);iv=np.clip(lum/m2,.3,1.12)[...,None]
        soft=nd.gaussian_filter(nd.binary_opening(ivory,iterations=2).astype(float),.8)[...,None]
        if panel is not None:out=out*(1-soft)+panel*iv*soft
        thin=ivory&~nd.binary_dilation(nd.binary_opening(ivory,iterations=2),iterations=2)
        t=nd.gaussian_filter(thin.astype(float),.6)[...,None];out=out*(1-np.minimum(1,t*1.3))+line*np.minimum(1,t*1.3)
    l=nd.gaussian_filter(nd.binary_dilation(aqua|orange).astype(float),.7)[...,None];l=np.minimum(1,l*1.25);out=out*(1-l)+line*l
    if dark is not None:
        B=lambda v,r=5:nd.uniform_filter(v,r)
        gmask=nd.binary_opening((B(a[...,2]-a[...,0])<11)&(B(lum)>34)&~ivory|(B(lum,7)<med*.86)&(nd.maximum_filter(lum,5)<med*1.05),iterations=2)&(np.arange(C)[:,None]>.14*C)
        d=nd.gaussian_filter(gmask.astype(float),1.)[...,None];out=out*(1-d)+dark*np.clip(det,.4,1.6)[...,None]*d
    return out,ivory
torso,_=paint(41,K,W,W)
legs,_=paint(47,W,K)
s,iv=paint(53,K,W,K)
iv=nd.binary_opening(iv,iterations=2);e=iv&~nd.binary_erosion(iv,iterations=4);e[:, :]&=True
e[int(.895*C):]=False;l=nd.gaussian_filter(e.astype(float),.8)[...,None];s=s*(1-l)+W*l
gl,_=paint(38,W,W,W,K*1.3)
v_=np.arange(C)[:,None]/C;u_=np.arange(C)[None]/C
a_=load(38)@[.3,.59,.11];ratio=np.clip(a_/(nd.gaussian_filter(a_,9)+1),.8,1.15);k_=nd.binary_closing(gl.mean(2)<115,iterations=2);lab_,n_=nd.label(k_);big=nd.sum(k_,lab_,range(1,n_+1));k_=np.isin(lab_,1+np.flatnonzero(big>260));isdark=np.clip((nd.gaussian_filter(k_.astype(float),(4,1.6))-.5)*4+.5,0,1)[...,None];isdark[int(.45*C):]=nd.gaussian_filter(isdark[int(.45*C):],(9,5,0))*.75;gl=np.where(np.arange(C)[:,None,None]>.45*C,W*.66,K*1.3)*(1+(ratio-1)*.4)[...,None];gl=gl*isdark+(W*(1+(ratio-1)*.12)[...,None])*(1-isdark);gl[:int(.16*C)]=W
m=np.zeros((C,1,1))
def spots():  # where on the hand every point of the glove's picture lies
    from pose import MESH,J,IX
    g,m,P,u,I,w=[x for x in MESH if x[0]=='gloveR'][0];a,h=J['farmR'],J['handR'];d=(h-a)/np.linalg.norm(h-a);ac=J['i1R']-J['p1R'];ac=ac-d*(ac@d);ac/=np.linalg.norm(ac);n=np.cross(d,ac);n=n if n[0]<0 else -n
    t=P[I];N=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);v=np.zeros_like(P);_,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();o=np.zeros((q.max()+1,3))
    for i in range(3):np.add.at(o,q[I[:,i]],N)
    v=(o/(np.linalg.norm(o,axis=1)[:,None]+1e-12))[q];th=w[:,[IX['t1R'],IX['t2R'],IX['t3R']]].sum(1);x_=(P-h)@d;y_=(P-h)@ac;z_=(P-h)@n;b_=(x_>-.01)&(x_<.09)&(th<.2);cy=np.polyfit(x_[b_],y_[b_],1);cz=np.polyfit(x_[b_],z_[b_],1);wide=np.arctan2((y_-np.polyval(cy,x_))/1.35,-(z_-np.polyval(cz,x_)));F=np.stack([x_,np.abs(wide),v@n,th,(P-a)@d],1);out=np.full((C,C,5),np.nan)
    for tri,uv_ in zip(I,u):
        p=uv_*C-.5;lo=np.floor(p.min(0)).astype(int)-1;hi=np.ceil(p.max(0)).astype(int)+2;lo=np.maximum(lo,0);hi=np.minimum(hi,C)
        if (hi<=lo).any():continue
        X,Y=np.meshgrid(np.arange(lo[0],hi[0]),np.arange(lo[1],hi[1]));e1,e2=p[1]-p[0],p[2]-p[0];D=e1[0]*e2[1]-e1[1]*e2[0]
        if abs(D)<1e-9:continue
        x,y=X-p[0][0],Y-p[0][1];b=(x*e2[1]-y*e2[0])/D;c=(e1[0]*y-e1[1]*x)/D;k=(b>-.08)&(c>-.08)&(b+c<1.08);out[Y[k],X[k]]=(1-b[k]-c[k])[:,None]*F[tri[0]]+b[k][:,None]*F[tri[1]]+c[k][:,None]*F[tri[2]]
    bad=np.isnan(out[...,0]);i=nd.distance_transform_edt(bad,return_distances=False,return_indices=True);return out[i[0],i[1]]
sp=spots();ss=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1));al_,ac_,back,thumb,fore=[nd.gaussian_filter(sp[...,i],1.) for i in range(5)]
reach_=.95-.35*ss(.03,-.0,al_);panel=(1-ss(-.03,.03,ac_-reach_))*ss(.004,.0065,al_)*(1-ss(.078,.0805,al_))*(1-ss(.45,.6,thumb));grip_=ss(.35,.6,back)*ss(.02,.03,al_)*(1-ss(.5,.7,thumb))
hem=ss(.2385,.2395,fore)*(1-ss(.2415,.2425,fore));gl=W*np.ones((C,C,1))*(1+(ratio-1)*.25)[...,None];gl=gl*(1-.24*grip_[...,None]);gl=gl*(1-panel[...,None])+K*1.4*panel[...,None];gl=gl*(1-.45*hem[...,None])
yy,xx=np.mgrid[0:C,0:C];knit=np.sin(xx*2*np.pi/4.)*np.sin(yy*2*np.pi/5.);gl=np.minimum(gl*(1+.035*knit[...,None]),250)
col,_=paint(35,K,W);belt,_=paint(32,K,W);calf,_=paint(86,K*1.2,W)
CELL={'torso':(0,0),'legs':(1,0),'sleeves':(2,0),'glove':(0,1),'collar':(1,1),'belt':(1,1),'calf':(2,1)}
def sheet(f):
    im=np.zeros((C*2,C*3,3));P=lambda a,h=C:np.asarray(Image.fromarray(np.clip(a,0,255).astype('uint8')).resize((C,h),3),float)
    for n,(x,y) in CELL.items():
        a=f[n];o=0
        if n in('collar','belt'):a=P(a,C//2);o=0 if n=='collar' else C//2
        im[y*C+o:y*C+o+len(a),x*C:x*C+C]=a
    return Image.fromarray(np.clip(im,0,255).astype('uint8'))
color=sheet(dict(torso=torso,legs=legs,sleeves=s,glove=gl,collar=col,belt=belt,calf=calf))
FLAT=np.array([128,128,255.]);n_s=load(55);n_s=n_s*(1-m)+FLAT*m;n_g=load(40);n_g=FLAT+np.clip(n_g-nd.gaussian_filter(n_g,(6,6,0)),-26,26)*.3;n_g[...,0]+=9*np.cos(xx*2*np.pi/4.)*np.sin(yy*2*np.pi/5.);n_g[...,1]+=9*np.sin(xx*2*np.pi/4.)*np.cos(yy*2*np.pi/5.)
bump=sheet(dict(torso=load(43),legs=load(49),sleeves=n_s,glove=n_g,collar=load(37),belt=load(34),calf=load(88)))
def uv(n,u):
    x,y=CELL[n];u=np.clip(u,.004,.996).copy()
    if n in('collar','belt'):u[...,1]=u[...,1]*.5+(0 if n=='collar' else .5)
    return (u+[x,y])/[3,2]
if __name__=='__main__':color.save('sheet_c.png');bump.save('sheet_n.png');im=Image.new('RGB',(1536,2048));im.paste(color,(0,0));im.paste(bump,(0,1024));im.resize((1152,1536)).save('sheet.png')
