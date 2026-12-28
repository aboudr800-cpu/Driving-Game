# the suit's cloth pictures in black and white, on one sheet of 3 x 2. The painted-on parts are found at the pictures' own size, then drawn again at N with clean edges, piping and stitches.
import glob,numpy as np
from PIL import Image,ImageFilter
from scipy import ndimage as nd
C=512;N=1024;Z=N//C;W=np.array([219,220,222.]);K=np.array([20,20,22.])
def load(n):return np.asarray(Image.open(glob.glob(f'tex/{n}.*')[0]).convert('RGB').resize((C,C),3),float)
up=lambda a:np.asarray(Image.fromarray(a.astype('float32')).resize((N,N*len(a)//C),3),float)
def crisp(m,s=1.5,at=.5,w=5.):return np.clip((up(nd.gaussian_filter(m.astype(float),s))-at)*w*1.4+.5,0,1)  # an even, sharp edge from a rough mask
def cloth(lum,base):  # stains and grain out, seams stay
    x=np.log((lum+2)/(nd.gaussian_filter(nd.median_filter(lum,9),14)+2));x=nd.gaussian_filter(x,.45);
    if base.mean()>99:  # only long, thin, dark lines are seams
        k=np.zeros_like(x)
        for a in (-6,0,6,84,90,96):
            t=np.arange(-13,14);f=np.zeros((27,27),bool);f[np.round(13+t*np.sin(np.radians(a))).astype(int),np.round(13+t*np.cos(np.radians(a))).astype(int)]=True;k=np.maximum(k,nd.grey_opening(np.maximum(-x,0),footprint=f))
        x=-np.maximum(nd.gaussian_filter(k,.4)-.035,0)*1.25
    else:x=np.sign(x)*np.maximum(abs(x)-.1,0)
    return up(np.exp(np.clip(x,-.9,.18)*(.62 if base.mean()>99 else .75)))
MARK={}
def line(m,col,out,name,at,s=1.6,stitch=True):  # a band of piping with a row of stitches along both sides
    k=crisp(m,s,at);out=out*(1-k[...,None])+col*k[...,None]
    if stitch:
        big=nd.binary_opening(k>.5,iterations=2);d=nd.gaussian_filter(nd.distance_transform_edt(~big),1.);gy,gx=np.gradient(d);yy_,xx_=np.mgrid[0:len(k),0:N];along=np.where(abs(gx)>abs(gy),yy_,xx_);t=np.clip(1.6-abs(d-5.2),0,1)*np.clip(2.2*np.sin(along*2*np.pi/9)+.9,0,1)*nd.gaussian_filter((nd.gaussian_filter(big.astype(float),6)>.12).astype(float),1);c=np.where(out.mean(2)>120,out.mean(2)*.72,out.mean(2)*1.+62)[...,None];out=out*(1-t[...,None]*.8)+c*t[...,None]*.8;MARK[name]=np.maximum(MARK.get(name,0),k*1.+t*.35)
    return out
def paint(n,base,line_,panel=None,dark=None):
    a=load(n);hi=a.max(2);lo=a.min(2);sat=(hi-lo);lum=a@[.3,.59,.11]
    aqua=(a[...,1]-a[...,0]>55);orange=(a[...,0]-a[...,2]>90)&(a[...,0]>140);ivory=(lum>120)&~aqua&~orange;mesh=(a[...,2]-a[...,0]<9)&(lum>38)&(lum<120)
    empty=hi<3;med=np.median(lum[~(aqua|orange|ivory|empty)]);det=np.clip(lum/med,.25,2.2)
    out=base*cloth(np.where(aqua|orange|ivory|empty,med,lum),base)[...,None];out=np.minimum(out,246)
    if ivory.any():
        wide=nd.binary_opening(ivory,iterations=2)
        if panel is not None:m2=np.median(lum[ivory]);k=crisp(wide,1.2)[...,None];out=out*(1-k)+panel*np.minimum(cloth(np.where(wide,lum,m2),W),1.04)[...,None]*k
        thin=ivory&~wide;out=line(thin,line_,out,n,.42,.8,False)
    l=nd.binary_dilation(aqua|orange);out=line(l,line_,out,n,.36,2.6)
    return out,ivory
torso,_=paint(41,K,W,W)
legs,_=paint(47,W,K)
s,iv=paint(53,K,W,K)
iv=nd.binary_opening(iv,iterations=2);e=iv&~nd.binary_erosion(iv,iterations=4);e[:, :]&=True
e[int(.895*C):]=False;s=K*cloth(load(53)@[.3,.59,.11]*0+30,K)[...,None];s=line(e,W,s,53,.45)
a_=load(38)@[.3,.59,.11];ratio=1+(cloth(a_,W)-1)*.35
m=np.zeros((C,1,1))
def spots():  # where on the hand every point of the glove's picture lies
    from pose import MESH,J,IX
    g,m,P,u,I,w=[x for x in MESH if x[0]=='gloveR'][0];a,h=J['farmR'],J['handR'];d=(h-a)/np.linalg.norm(h-a);ac=J['i1R']-J['p1R'];ac=ac-d*(ac@d);ac/=np.linalg.norm(ac);n=np.cross(d,ac);n=n if n[0]<0 else -n
    t=P[I];N_=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);v=np.zeros_like(P);_,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();o=np.zeros((q.max()+1,3))
    for i in range(3):np.add.at(o,q[I[:,i]],N_)
    v=(o/(np.linalg.norm(o,axis=1)[:,None]+1e-12))[q];th=w[:,[IX['t1R'],IX['t2R'],IX['t3R']]].sum(1);x_=(P-h)@d;y_=(P-h)@ac;z_=(P-h)@n;b_=(x_>-.01)&(x_<.09)&(th<.2);cy=np.polyfit(x_[b_],y_[b_],1);cz=np.polyfit(x_[b_],z_[b_],1);wide=np.arctan2((y_-np.polyval(cy,x_))/1.35,-(z_-np.polyval(cz,x_)));F=np.stack([x_,np.abs(wide),v@n,th,(P-a)@d],1);out=np.full((N,N,5),np.nan)
    for tri,uv_ in zip(I,u):
        p=uv_*N-.5;lo=np.floor(p.min(0)).astype(int)-1;hi=np.ceil(p.max(0)).astype(int)+2;lo=np.maximum(lo,0);hi=np.minimum(hi,N)
        if (hi<=lo).any():continue
        X,Y=np.meshgrid(np.arange(lo[0],hi[0]),np.arange(lo[1],hi[1]));e1,e2=p[1]-p[0],p[2]-p[0];D=e1[0]*e2[1]-e1[1]*e2[0]
        if abs(D)<1e-9:continue
        x,y=X-p[0][0],Y-p[0][1];b=(x*e2[1]-y*e2[0])/D;c=(e1[0]*y-e1[1]*x)/D;k=(b>-.08)&(c>-.08)&(b+c<1.08);out[Y[k],X[k]]=(1-b[k]-c[k])[:,None]*F[tri[0]]+b[k][:,None]*F[tri[1]]+c[k][:,None]*F[tri[2]]
    bad=np.isnan(out[...,0]);i=nd.distance_transform_edt(bad,return_distances=False,return_indices=True);return out[i[0],i[1]]
sp=spots();ss=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1));al_,ac_,back,thumb,fore=[nd.gaussian_filter(sp[...,i],2.) for i in range(5)]
reach_=.95-.35*ss(.03,-.0,al_);panel=(1-ss(-.03,.03,ac_-reach_))*ss(.004,.0065,al_)*(1-ss(.078,.0805,al_))*(1-ss(.45,.6,thumb));grip_=ss(.35,.6,back)*ss(.02,.03,al_)*(1-ss(.5,.7,thumb))
hem=ss(.2385,.2395,fore)*(1-ss(.2415,.2425,fore));gl=W*np.ones((N,N,1))*ratio[...,None];gl=gl*(1-.24*grip_[...,None]);gl=gl*(1-panel[...,None])+K*1.4*panel[...,None];gl=gl*(1-.45*hem[...,None])
gl=np.minimum(gl,250)
col,_=paint(35,K,W);belt,_=paint(32,K,W);calf,_=paint(86,K*1.2,W)
CELL={'torso':(0,0),'legs':(1,0),'sleeves':(2,0),'glove':(0,1),'collar':(1,1),'belt':(1,1),'calf':(2,1)}
def sheet(f):
    C=N;im=np.zeros((C*2,C*3,3));P=lambda a,h=C:np.asarray(Image.fromarray(np.clip(a,0,255).astype('uint8')).resize((C,h),3),float)
    for n,(x,y) in CELL.items():
        a=f[n];o=0
        if n in('collar','belt'):a=P(a,C//2);o=0 if n=='collar' else C//2
        im[y*C+o:y*C+o+len(a),x*C:x*C+C]=a
    return Image.fromarray(np.clip(im,0,255).astype('uint8'))
color=sheet(dict(torso=torso,legs=legs,sleeves=s,glove=gl,collar=col,belt=belt,calf=calf))
FLAT=np.array([128,128,255.])
def relief(n,k=1.,name=None):  # the folds and seams larger and without grain, the piping raised
    a=load(n);a=np.stack([up(nd.gaussian_filter(a[...,i],.55)) for i in range(3)],2);a=FLAT+(a-FLAT)*k
    if name in MARK:h=nd.gaussian_filter(MARK[name],1.6);gy,gx=np.gradient(h);a[...,0]-=gx*230;a[...,1]-=gy*230*GREEN
    return a
GREEN=1
n_g=load(40);n_g=np.stack([up(np.clip(n_g-nd.gaussian_filter(n_g,(6,6,0)),-26,26)[...,i]*.3) for i in range(3)],2)+FLAT
bump=sheet(dict(torso=relief(43,1.3,41),legs=relief(49,1.7,47),sleeves=relief(55,1.4,53),glove=n_g,collar=relief(37),belt=relief(34),calf=relief(88)))
def uv(n,u):
    x,y=CELL[n];u=np.clip(u,.004,.996).copy()
    if n in('collar','belt'):u[...,1]=u[...,1]*.5+(0 if n=='collar' else .5)
    return (u+[x,y])/[3,2]
if __name__=='__main__':color.save('sheet_c.png');bump.save('sheet_n.png');im=Image.new('RGB',(3*N,4*N));im.paste(color,(0,0));im.paste(bump,(0,2*N));im.resize((1152,1536)).save('sheet.png')
