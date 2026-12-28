# presses the soft inside of the gloves onto the rim: works out, in the driving pose, how far each spot is off the wheel, and moves it there, evenly fading out
import os,sys
if os.path.exists('cup.npz') and __name__=='__main__':os.rename('cup.npz','cup_old.npz')
from seat import *
from scipy.sparse import coo_matrix
def lap(I,P):
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();n=q.max()+1;e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];e=e[e[:,0]!=e[:,1]];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(n,n)).tocsr();A=((A+A.T)>0).astype(float);D=np.asarray(A.sum(1)).ravel();return q,n,A,np.maximum(D,1)
sm=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1))
r,p=fit('m4',**PARAM['m4']);arms(p,'m4',**ARM['m4']);rim=Rim(RIMS['m4']);out={}
for g,m,P,u,I,w in MESH:
    if g[:5]!='glove':continue
    sd=g[5];sec=rim.sec(84 if sd=='L' else -84);V=p.dq(P,w);q,n,A,D=lap(I,P);x=np.zeros((n,3));np.add.at(x,q,V);x/=np.bincount(q,minlength=n)[:,None];W=np.zeros((n,w.shape[1]));W[q]=w;T=q[I]
    d,_,_=hand(sd);palm=(W[:,IX['hand'+sd]]+W[:,IX['t1'+sd]]+.6*sum(W[:,IX[f+'1'+sd]] for f in 'imrp')).clip(0,1);reach=.006+.013*palm;tot=np.zeros((n,3))
    def grad(x):
        h=1e-4;return ny(np.stack([rim.sd(x+h*e,sec)-rim.sd(x-h*e,sec) for e in np.eye(3)],1))
    def nor(x):
        t=x[T];c=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);o=np.zeros((n,3))
        for i in range(3):np.add.at(o,T[:,i],c)
        return ny(o)
    s0=rim.sd(x,sec);N=nor(x);face=-(N*grad(x)).sum(1);k=face>.3;print(g,'before: inside spots within 20 mm',(k&(s0<.02)&(palm>.5)).sum(),'share touching (<1.5mm)',((s0<.0015)&k&(s0<.02)&(palm>.5)).sum()/max(1,(k&(s0<.02)&(palm>.5)).sum()))
    for it in range(5):
        s=rim.sd(x,sec);gr=grad(x);N=nor(x);f=sm(.05,.55,-(N*gr).sum(1));want=np.where(s>.0004,-(s-.0004)*f*(1-sm(reach*.55,reach,s0)),-(s-.0004)*1.);dv=want
        for _ in range(3):dv=.5*dv+.5*(A@dv)/D
        x=x+gr*dv[:,None]
        for _ in range(2):  # keep the skin even
            l=(A@x)/D[:,None]-x;x=x+.25*l*sm(0,.002,abs(dv))[:,None]
    s=rim.sd(x,sec);print('after share touching',((s<.0015)&k&(s0<.02)&(palm>.5)).sum()/max(1,(k&(s0<.02)&(palm>.5)).sum()),'deepest mm',(s.min()*1e3).round(2),'moved up to mm',(np.linalg.norm(x[q]-V,axis=1).max()*1e3).round(1))
    # back to the standing figure: through each spot's own turn
    e=1e-3;M=np.stack([(p.dq(P+e*a,w)-V)/e for a in np.eye(3)],2);out[g]=np.linalg.solve(M,(x[q]-V)[:,:,None])[:,:,0]
np.savez('cup.npz',**out)
