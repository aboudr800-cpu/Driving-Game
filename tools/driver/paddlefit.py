# fingers at a car's paddle, for the travel it has in the game. args: car travel [wider: out, towards the driver, from, to]
import sys,os,pickle
from reach import *
c=sys.argv[1];f=float(sys.argv[2]);wide=[float(x) for x in sys.argv[3:7]]
o0,p0=PD.pulled,PD.paddle
PD.pulled=lambda T,p,w,s,k:o0(T,p,w*f,s,k)
if wide:
    def pad(c,s,R):
        T=p0(c,s,R).copy();q=np.clip((T[...,0]*s-wide[2])/(wide[3]-wide[2]),0,1);T[...,0]+=s*wide[0]*q;T[...,2]+=wide[1]*q;return T
    PD.paddle=pad
fn=f'pose_{c}.pkl'
if os.path.exists(fn):r=pickle.load(open(fn,'rb'))
else:
    r=fit(c,**PARAM[c]);o=arms(r[1],c,**ARM.get(c,{}));r=(r[1].P,r[1].G,r[1].L,r[1].k,o['R']['sec'],r[1].root,r[1].__dict__);pickle.dump(r,open(fn,'wb'))
p=Pose(r[3]);p.__dict__.update(r[6]);p.solve()
sec=r[4];rim=Rim(RIMS[c]);d,w,n=hand('R');ax=w*(1 if np.cross(w,d)@n>0 else -1)
rf,mf=reach(p,c,'R',rim,sec,'r'),reach(p,c,'R',rim,sec,'m')
T=PD.paddle(c,1,RIMS);h=json.load(open('paddles.json'))[c];R=RIMS[c];M=np.stack([R['side'],R['up'],R['ax']]);u=np.random.default_rng(1).random((60,2));u=np.where(u.sum(1)[:,None]>1,1-u,u)
def deep(f,k,L):
    """How many mm the finger sticks into or through the paddle, and how much of its breadth lies behind it."""
    for q,l in zip('123',L):p.L[f+q+'R']=l
    p.solve();A=PD.pulled(T,np.array(h['hinge'][1]),h['far'],1,k);G=np.concatenate([A[:,0]+a*(A[:,1]-A[:,0])+b*(A[:,2]-A[:,0]) for a,b in u]);P,W=GL['gloveR'];m=W[:,[IX[f+q+'R'] for q in '123']].sum(1)>.5;V=(p.lbs(P[m],W[m])-R['at'])@M.T
    dd,i=cKDTree(G[:,:2]).query(V[:,:2],k=12);on=dd[:,0]<.0015;return (round(float(np.maximum(V[on,2]-G[i[on],2].min(1),0).max()*1e3),1),int(on.sum())) if on.any() else (0.,0)
x=[]
for k in(0,1):
    a=rf[k][2];sp=lambda v:float(np.clip(v,-.05,.05));best=None
    J3=lambda q,s_:[rot(n,s_)@rot(ax,q[0]),rot(ax,q[1]),rot(ax,q[2])]
    ring=J3(a,sp(a[3]));g=[((lambda e:e[0]+(0 if e[1] else 4))(e:=deep('m',k,L)),e,nm,L) for nm,L in(('own',J3(mf[k][2],sp(mf[k][2][3]))),('pair',J3([a[0]-.04,a[1],a[2]],0)),('open',J3([a[0]-.12,a[1],a[2]],0)),('opener',J3([a[0]-.2,a[1],a[2]],0)))]
    b=min(g,key=lambda v:v[0]);print(c,'pulled' if k else 'rest','ring',deep('r',k,ring),'middle',[(v[2],v[1]) for v in g],'->',b[2],flush=True);x.append(b[3]+ring)
json.dump([[[round(float(v),4) for v in Ro.from_matrix(l).as_quat()] for l in k] for k in x],open('out_'+'_'.join(sys.argv[1:])+'.json','w'))
