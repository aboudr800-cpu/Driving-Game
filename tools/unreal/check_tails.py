# The rear of every car as the garage's red and clear tail lights leave it, worked out as the materials of unreal_cars.py do, without Unreal:
#   python tools/unreal/check_tails.py <folder for the pictures> [car ...]
import json,sys,struct,re,os,numpy as np
from PIL import Image,ImageDraw
F='unreal/Import/CarParts'; src=open('tools/unreal/unreal_cars.py').read(); LENSES=eval(re.search(r"^LENSES = (\(.*?\))  #",src,re.M).group(1)); CLEARS=eval(re.search(r"^CLEARS = (dict\(.*?\))  #",src,re.M).group(1)); REDS=eval(re.search(r'^REDS = (.*)$',src,re.M).group(1))
W,H,SC=960,420,440.
def sm(a,b,x): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def run(cid,out):
    info=json.load(open(f'{F}/{cid}/parts.json')); [m.update(zip(('colour','opacity'),REDS[cid,m['slot']])) for m in info['materials'] if (cid,m['slot']) in REDS]; M={m['slot']:m for m in info['materials']}; solid=[];glass=[]; pics={}
    for p in info['parts']:
        if not re.match(r'body|glass|door|mod_(?!wing)|window|trunk|still_R|wheel_R',p['name']): continue
        b=open(f"{F}/{cid}/SM_{cid}_{p['name']}.rmesh",'rb').read(); nv,ns=struct.unpack('<2i',b[4:12]); V=np.frombuffer(b,'<f4',nv*8,12+ns*68).reshape(-1,8); I=np.frombuffer(b,'<i4',-1,12+ns*68+nv*32); o=0
        if re.match('still|wheel|door|mod',p['name']): continue
        for k in range(ns):
            s=b[12+k*68:76+k*68].rstrip(b'\0').decode(); c=struct.unpack('<i',b[76+k*68:80+k*68])[0]; T=I[o:o+c].reshape(-1,3); o+=c; m=M.get(s)
            if not m: continue
            P=V[T]; P=P[P[...,0].min(1)<-1.3]
            if len(P): (glass if m['kind']=='Glass' else solid).append((s,m,P))
    zb=np.full((H,W),1e9); ids=np.full((H,W),-1); uv=np.zeros((H,W,2)); nr=np.zeros((H,W,3))
    def rast(P,zb_,cb):
        X=W/2+P[...,1]*SC; Y=H-10-(P[...,2]-(.55 if cid=='trackhawk' else .15))*SC; Z=P[...,0]
        for t in range(len(P)):
            x,y=X[t],Y[t]; x0,x1=max(int(x.min()),0),min(int(x.max())+2,W); y0,y1=max(int(y.min()),0),min(int(y.max())+2,H)
            if x0>=x1 or y0>=y1: continue
            d=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0])
            if abs(d)<1e-6: continue
            gx,gy=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); w1=((gx-x[0])*(y[2]-y[0])-(x[2]-x[0])*(gy-y[0]))/d; w2=((x[1]-x[0])*(gy-y[0])-(gx-x[0])*(y[1]-y[0]))/d; w0=1-w1-w2; In=(w0>=-1e-4)&(w1>=-1e-4)&(w2>=-1e-4)
            if not In.any(): continue
            z=w0*Z[t,0]+w1*Z[t,1]+w2*Z[t,2]; zz=zb_[y0:y1,x0:x1]; In&=z<zz; zz[In]=z[In]; w=np.stack([w0,w1,w2],-1)[In]; cb(slice(y0,y1),slice(x0,x1),In,w@P[t,:,6:8],w@P[t,:,3:6])
    def look(m,u):
        c=np.array(m['colour'][:3])[None]*np.ones((len(u),1)); a=np.ones(len(u))
        if m.get('map'):
            k=m['map'] if m['map'].endswith('.png') else m['map']+'.png'
            if k not in pics: pics[k]=np.asarray(Image.open(f'{F}/{cid}/{k}').convert('RGBA')).astype(float)/255
            t=pics[k]; h,w=t.shape[:2]; u=u%1; q=t[(u[:,1]*(h-1)).astype(int),(u[:,0]*(w-1)).astype(int)]; c=c*q[:,:3]**2.2; a=q[:,3]
        return c,a
    def shade(n): L=np.array([-.7,.3,.65]); return .35+.75*np.clip(np.abs(n@L),0,1)
    for i,(s,m,P) in enumerate(solid):
        if m['kind'] in('Cut','AccentCut'):
            continue
        def cb(a,b,In,u,n,i=i): ids[a,b][In]=i; uv[a,b][In]=u; nr[a,b][In]=n
        rast(P,zb,cb)
    res=[]
    for clear in (0,1):
        im=np.full((H,W,3),.25)
        for i,(s,m,P) in enumerate(solid):
            k=ids==i
            if not k.any(): continue
            c,_=look(m,uv[k]); 
            if m['kind']=='Lamp' or s in CLEARS.get(cid,()):
                top=np.maximum(c.max(1),.004); r=clear*sm(.35,.75,(top-np.maximum(c[:,1],c[:,2]))/top)*sm(.004,.03,top); c=c*(1-r)[:,None]+np.array([.6,.61,.63])*(.45+.55*np.clip(top*2.5,0,1))[:,None]*r[:,None]
            im[k]=c*shade(nr[k])[:,None]
        for s,m,P in sorted(glass,key=lambda g:-g[2][...,0].mean()):
            z2=zb.copy()+1e-4; N=np.zeros((H,W),bool); U=np.zeros((H,W,2)); 
            def cb(a,b,In,u,n): N[a,b][In]=1; U[a,b][In]=u
            rast(P,z2,cb)
            if not N.any(): continue
            c,a=look(m,U[N]); film=min(m['opacity'],.16) if m['role']=='glass' else m['opacity']
            if s in LENSES and clear: film=min(film,.12); c=c*0+.05
            a=np.clip(film*a,0,1)[:,None]; im[N]=im[N]*(1-a)+c*.4*a+.01
        res.append(Image.fromarray((np.clip(im,0,1)**(1/2.2)*255).astype('u1')))
    o=Image.new('RGB',(W*2,H)); o.paste(res[0],(0,0)); o.paste(res[1],(W,0)); ImageDraw.Draw(o).text((10,10),cid,fill=(255,255,0)); o.save(f'{out}/{cid}.png')
for c in sys.argv[2:] or sorted(d for d in os.listdir(F) if os.path.isdir(f'{F}/{d}')): run(c,sys.argv[1])
