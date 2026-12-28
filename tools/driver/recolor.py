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
edge=.845+.022*np.cos(2*np.pi*(u_*2));m=np.clip((v_-edge)*C/2+.5,0,1)[...,None];s=s*(1-m)+(W*(.985+.015*(s.mean(2,keepdims=True)/20)))*m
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
FLAT=np.array([128,128,255.]);n_s=load(55);n_s=n_s*(1-m)+FLAT*m;n_g=load(40);n_g=FLAT+np.clip(n_g-nd.gaussian_filter(n_g,(6,6,0)),-26,26)*.35;n_g[:int(.16*C)]=FLAT
bump=sheet(dict(torso=load(43),legs=load(49),sleeves=n_s,glove=n_g,collar=load(37),belt=load(34),calf=load(88)))
def uv(n,u):
    x,y=CELL[n];u=np.clip(u,.004,.996).copy()
    if n in('collar','belt'):u[...,1]=u[...,1]*.5+(0 if n=='collar' else .5)
    return (u+[x,y])/[3,2]
if __name__=='__main__':color.save('sheet_c.png');bump.save('sheet_n.png');im=Image.new('RGB',(1536,2048));im.paste(color,(0,0));im.paste(bump,(0,1024));im.resize((1152,1536)).save('sheet.png')
