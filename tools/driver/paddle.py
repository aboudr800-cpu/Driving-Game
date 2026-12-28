# the shift paddles behind six of the wheels: which triangles they are, where they hinge, and how the pointer finger reaches round and pulls one
import json,sys
from car import *
import pickle,numpy as np
# material and box (to the side from the middle, up, towards the driver) of the right-hand one; the left is its mirror image
PART={'m4':[('Carbon1_Material1',(.074,.141,-.089,.058,-.078,-.035)),('InteriorA_Material1',(.115,.138,-.067,.052,-.058,-.040))],'svj':[('SVJLOGO_21',(.088,.158,-.049,.094,-.152,-.070))],
 'trackhawk':[('Coloured_Material',(.101,.154,.013,.075,-.065,-.033)),('InteriorA_Material',(.097,.158,-.026,.038,-.069,-.022))],'mclaren':[('ext_black',(.060,.145,-.028,.044,-.104,-.039))],
 'gt2rs':[('Carbon2',(.0865,.150,-.079,.049,-.063,-.0345))],'gtd':[('Paddle',(.090,.156,-.070,.086,-.088,-.040))]}
ROLE={c:c in PART for c in CARS}
def paddle(c,s,R):
    """Triangles of a paddle, seen from the wheel's middle: side, up, towards the driver. s: 1 right, -1 left."""
    h,o=load(c);r=R[c];M=np.stack([r['side'],r['up'],r['ax']]);out=[]
    for g,m,v,t in o:
        if g!='steering':continue
        for n,b in PART[c]:
            if n!=m:continue
            q=v@M.T*[s,1,1];k=np.all((q>[b[0],b[2],b[4]])&(q<[b[1],b[3],b[5]]),1);T=q[t[k[t].all(1)]];out.append(T)
    return np.concatenate(out)*[s,1,1]
def hinge(T,s):
    x=T.reshape(-1,3)[:,0]*s;q=T.reshape(-1,3);lo,hi=x.min(),x.max();n=q[x<lo+.012];p=[s*(lo+.002),float(n[:,1].mean()),float(n[:,2].mean())];return p,.0085/(hi-lo-.002)
def pulled(T,p,w,s,k):
    a=-w*k*s;q=T-p;c,n=np.cos(a),np.sin(a);return np.stack([q[...,0]*c+q[...,2]*n,q[...,1],-q[...,0]*n+q[...,2]*c],-1)+p
if __name__=='__main__':
    R=pickle.load(open('rims.pkl','rb'));out={}
    for c in PART:
        a=[];
        for s in(-1,1):
            T=paddle(c,s,R);p,w=hinge(T,s);q=T.reshape(-1,3)
            if c=='gt2rs':p=[s*.08,.008,-.047];w=.0085/.06
            a.append(([round(v,4) for v in p],round(w,3)));print(c,s,len(T),np.ptp(q,0).round(3),'hinge',a[-1])
        out[c]=dict(parts=[[m,list(b)] for m,b in PART[c]],hinge=[x[0] for x in a],far=a[1][1])
    json.dump(out,open(sys.argv[1],'w'),separators=(',',':'))
