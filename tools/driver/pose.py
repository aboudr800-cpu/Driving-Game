import numpy as np,pickle
from skel import *
from scipy.spatial import cKDTree
IX={n:i for i,n in enumerate(NAMES)};TW=[IX['twistR'],IX['twistL']]
R_=pickle.load(open('slim4.pkl','rb'));W_=pickle.load(open('w.pkl','rb'))
def outer():
    Q=[];N=[]
    for (g,m),(p,u,i) in R_.items():
        if g in('torso','sleeves','legs','collar','gloveL','gloveR','shoeL','shoeR'):
            t=p[i];n=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);n/=np.linalg.norm(n,axis=1)[:,None]+1e-12
            for b in((1/3,1/3,1/3),(.7,.15,.15),(.15,.7,.15),(.15,.15,.7),(.45,.45,.1),(.1,.45,.45),(.45,.1,.45)):Q.append(np.einsum('k,nkd->nd',b,t));N.append(n)
    Q=np.concatenate(Q);N=np.concatenate(N);v,W=W_['body'];d,q=cKDTree(Q).query(v,k=5);k=(np.einsum('nkd,nkd->nk',v[:,None]-Q[q],N[q]).mean(1)>-.009);print('outer',k.mean().round(3))if __name__=='__main__' else 0
    W=W[k].copy();v=v[k];L=[IX[n] for n in NAMES if n[-1]=='L' and n[:-1]+'R' in IX];R=[IX[NAMES[i][:-1]+'R'] for i in L]
    for a,b,s in((L,R,1),(R,L,-1)):  # nothing of the other side's limbs
        m=np.clip(1-(v[:,0]*s-.004)/.03,0,1)[:,None];t=W[:,a]*(1-m);W[:,b]+=t;W[:,a]-=t
    low=v[:,1]<.93
    for n in NAMES:
        if low.any() and n[:4] in('hand','uarm','farm','twis','clav'):W[low&(abs(v[:,0])<.235),IX[n]]=0
    W_['body']=(v,W/np.maximum(W.sum(1),1e-6)[:,None])
def soft(w,I,P,n=14):
    from scipy.sparse import coo_matrix
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();k=q.max()+1;e=np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]]);e=q[e];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(k,k)).tocsr();A=((A+A.T)>0).astype(float);D=np.maximum(np.asarray(A.sum(1)).ravel(),1);x=np.zeros((k,w.shape[1]));c=np.bincount(q,minlength=k)
    np.add.at(x,q,w);x/=c[:,None]
    for _ in range(n):x=.5*x+.5*(A@x)/D[:,None]
    return x[q]
def ny(v):return v/(np.linalg.norm(v,axis=-1,keepdims=True)+1e-12)
def near(q,v,W,k=6):
    d,i=cKDTree(v).query(q,k);w=1/(d+.0015)**2;w/=w.sum(1)[:,None];return (W[i]*w[...,None]).sum(1)
def weights(g,P,I=None):
    if g in('helmet','visor','dark','neck'):w=np.zeros((len(P),len(NAMES)));w[:,IX['head']]=1;return w
    if g[:4]=='shoe':w=np.zeros((len(P),len(NAMES)));k=np.clip((P[:,1]-.10)/.08,0,1);w[:,IX['foot'+g[4]]]=1-k*.5;w[:,IX['shin'+g[4]]]=k*.5;return w
    if g[:5]=='glove':
        s=g[5];Q=P*([1,1,1] if s=='R' else [-1,1,1]);w=near(Q,*W_['gloveR']);k=np.clip((P[:,1]-.985)/.03,0,1)[:,None]
        if s=='L':
            z=np.zeros_like(w)
            for n in NAMES:
                if n.endswith('R'):z[:,IX[n[:-1]+'L']]=w[:,IX[n]]
            w=z
    else:
        w=near(P,*W_['body'],k=8);w[:,IX['head']]=0
        if I is not None:w=soft(w,I,P)
        for s in 'RL':  # hands carry no cloth but the cuff's end
            if g=='sleeves':w[:,IX['farm'+s]]+=w[:,IX['hand'+s]];w[:,IX['hand'+s]]=0
    # the forearm's twist is spread along it
    for s in 'RL':
        a,b=J['farm'+s],J['hand'+s];t=np.clip((P-a)@(b-a)/((b-a)@(b-a)),0,1);t=t*t*(3-2*t);f=w[:,IX['farm'+s]]+w[:,IX['twist'+s]];w[:,IX['twist'+s]]=f*t;w[:,IX['farm'+s]]=f*(1-t)
    i=np.argsort(-w,1)[:,4:];np.put_along_axis(w,i,0,1);w[w<.01]=0;return w/w.sum(1)[:,None]
def cuff(g,P,w):  # sleeve and glove bend together at the wrist, so that nothing opens up between them
    m=np.where(P[:,0]>0,1,-1);X=P*np.stack([m,m*0+1,m*0+1],1);a,b=J['farmR'],J['handR'];d=(b-a)/np.linalg.norm(b-a);t=(X-a)@d;st=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1));h=st(.262,.35,t);k=(1 if g[:5]=='glove' else st(.20,.25,t))*(1-st(.35,.375,t));w=w.copy()
    for s,o in(('R',m>0),('L',m<0)):
        z=np.zeros((len(P),w.shape[1]));z[:,IX['hand'+s]]=h;z[:,IX['twist'+s]]=1-h;kk=(k*o)[:,None];w=w*(1-kk)+z*kk
    return w
outer();MESH=[]
for (g,m),(P,u,I) in R_.items():
    if g in('dark','cuffs'):continue
    q,inv=np.unique(I,return_inverse=True);P=P[q];I=inv.reshape(-1,3);MESH.append((g,m,P,u,I,cuff(g,P,weights(g,P,I)) if g=='sleeves' or g[:5]=='glove' else weights(g,P,I)))
def basis(d,n):
    d=ny(d);n=ny(n-d*(n@d));return np.stack([d,n,np.cross(d,n)],1)
def bulk(g,P):
    P=P.copy()
    if g=='legs':  # race trousers over real legs: a little fuller than the figure's
        for sd,s in(('L',-1),('R',1)):
            m=P[:,0]*s>=0;q=P[m];a,b,c=J['thigh'+sd],J['shin'+sd],J['foot'+sd];y=q[:,1];x=np.interp(y,[c[1],b[1],a[1]],[c[0],b[0],a[0]]);z=np.interp(y,[c[1],b[1],a[1]],[c[2],b[2],a[2]]);k=np.interp(y,[.1,.2,.38,.55,.75,.86,.95],[1.04,1.1,1.15,1.12,1.13,1.08,1]);P[m]=np.stack([x+(q[:,0]-x)*k,y,z+(q[:,2]-z)*k],1)
    if g in('helmet','visor'):c=np.array([0,1.70,.01]);P=c+(P-c)*.945
    return P
MESH=[(g,m,bulk(g,P),u,I,w) for g,m,P,u,I,w in MESH]
HS=.93  # hands a touch slimmer than the figure's bulky gloves
def small(g,P):
    if g[:5]!='glove':return P
    s=g[5];h=J['hand'+s];a=J['farm'+s];d=(h-a)/np.linalg.norm(h-a);t=(P-a)@d;k=1-(1-HS)*np.clip((t-.30)/.05,0,1)[:,None];return h+(P-h)*k
MESH=[(g,m,small(g,P),u,I,w) for g,m,P,u,I,w in MESH]
for _s in 'RL':
    for _f in 'timrp':
        for _k in '123':
            for _T in (J,END):_T[_f+_k+_s]=J['hand'+_s]+(_T[_f+_k+_s]-J['hand'+_s])*HS
FL=dict(i=1.075,m=1.02,r=.97,p=1.02)  # finger lengths as on a real hand: the pointer and the ring finger end just below the middle one
def longer(g,P,w):
    if g[:5]!='glove':return P
    P=P.copy();s=g[5];Q=P.copy()
    for f,k in FL.items():a=J[f+'1'+s];v=END[f+'3'+s]-a;v=v/np.linalg.norm(v);t=np.clip((Q-a)@v-.012,0,None);P+=((k-1)*1.15*t*w[:,[IX[f+q+s] for q in '123']].sum(1))[:,None]*v
    return P
MESH=[(g,m,longer(g,P,w),u,I,w) for g,m,P,u,I,w in MESH]
for _s in 'RL':
    for _f,_k in FL.items():
        _a=J[_f+'1'+_s].copy();_v=END[_f+'3'+_s]-_a;_v=_v/np.linalg.norm(_v)
        for _T,_q in((J,'23'),(END,'123')):
            for _n in _q:_x=_T[_f+_n+_s];_T[_f+_n+_s]=_x+_v*(_k-1)*1.15*max(0,(_x-_a)@_v-.012)
import os
PLAIN={g:(P,w) for g,m,P,u,I,w in MESH if g[:5]=='glove'}
if os.path.exists('cup.npz'):  # the palm shaped to the rim (cup.py)
    _c=np.load('cup.npz');PLAIN={g:(P,w) for g,m,P,u,I,w in MESH if g[:5]=='glove'};MESH=[(g,m,P+_c[g] if g in _c else P,u,I,w) for g,m,P,u,I,w in MESH]
def rot(ax,a):
    ax=ny(np.array(ax,float));K=np.array([[0,-ax[2],ax[1]],[ax[2],0,-ax[0]],[-ax[1],ax[0],0]]);return np.eye(3)+np.sin(a)*K+(1-np.cos(a))*K@K
class Pose:
    """Global rotation and place of every bone; bones hang on their parents unless placed."""
    def __init__(s,scale=1):s.k=scale;s.L={n:np.eye(3) for n in NAMES};s.root=J['pelvis'].copy();s.solve()
    def solve(s):
        s.G={};s.P={}
        for n in NAMES:
            p=PAR[n]
            if p is None:s.G[n]=s.L[n];s.P[n]=s.root
            else:s.G[n]=s.G[p]@s.L[n];s.P[n]=s.P[p]+s.G[p]@(J[n]-J[p])*s.k
        return s
    def aim(s,n,G):  # give a bone a global rotation
        s.L[n]=s.G[PAR[n]].T@G;s.solve()
    def mats(s):return np.stack([np.hstack([s.G[n]*s.k,(s.P[n]-s.G[n]@J[n]*s.k)[:,None]]) for n in NAMES])
def two(S,W,pole,a,b):  # elbow place for a two-bone limb
    d=W-S;l=np.linalg.norm(d);l2=min(l,(a+b)*.9995);d/=l;x=(a*a-b*b+l2*l2)/(2*l2);h=np.sqrt(max(0,a*a-x*x));p=ny(pole-d*(pole@d));return S+d*x+p*h,S+d*l2
def limb(s,up,lo,end,W,pole):
    a=np.linalg.norm(J[lo]-J[up])*s.k;b=np.linalg.norm(J[end]-J[lo])*s.k;lf=getattr(s,'lf',1) if up[0]=='t' else 1;a*=lf;b*=lf;E,W2=two(s.P[up],W,pole,a,b)
    u,f=J[lo]-J[up],J[end]-J[lo];n=np.array([-1. if up[0]=='t' else 1.,0,0]);u2,f2=E-s.P[up],W2-E;n2=np.cross(u2,f2)
    if np.linalg.norm(n2)<1e-6:n2=np.cross(u2,-pole)
    s.aim(up,basis(u2,n2)@basis(u,n).T);s.aim(lo,basis(f2,n2)@basis(f,n).T);return np.linalg.norm(W2-W)
def twist(s,sd,G):  # hand to a global rotation, half of its twist goes to the forearm
    f='farm'+sd;d=ny(J['hand'+sd]-J[f]);Q=s.G[f].T@G  # hand in forearm terms
    from scipy.spatial.transform import Rotation as Ro
    q=Ro.from_matrix(Q).as_quat();t=np.arctan2(q[:3]@d,q[3])*2;t=(t+np.pi)%(2*np.pi)-np.pi;s.L['twist'+sd]=rot(d,t*.9);s.solve();s.aim('hand'+sd,G);b=np.degrees(np.arccos(np.clip(d@(rot(d,t).T@Q@d),-1,1)));return np.degrees(t),b
def dq(s,P,w):
    from scipy.spatial.transform import Rotation as Ro
    q=Ro.from_matrix(np.stack([s.G[n] for n in NAMES])).as_quat();t=np.stack([s.P[n]-s.G[n]@J[n]*s.k for n in NAMES])
    x,y,z,W=q.T;a,b,c=t.T;d=.5*np.stack([a*W+b*z-c*y,-a*z+b*W+c*x,a*y-b*x+c*W,-a*x-b*y-c*z],1)
    pv=w.argmax(1);sg=np.where((q[pv]@q.T)<0,-1,1);ww=w*sg;Q=ww@q;D=ww@d;l=np.linalg.norm(Q,axis=1)[:,None];Q/=l;D/=l
    V=P*s.k;v=Q[:,:3];r=Q[:,3:];p=V+2*np.cross(v,np.cross(v,V)+r*V);tr=2*(r*D[:,:3]-D[:,3:]*v+np.cross(v,D[:,:3]));return p+tr
def lbs(s,P,w):M=s.mats();return np.einsum('ij,jkl,il->ik',w,M,np.hstack([P,np.ones((len(P),1))]))
Pose.limb=limb;Pose.twist=twist;Pose.dq=dq;Pose.lbs=lbs
