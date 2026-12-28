# how much the legs must grow, and the hips rise, for the knees to clear the front of each seat; written to legs.json
import json,sys;from seat import *
from multiprocessing import Pool
KN=json.load(open('knees.json'));LEG=[(P[::2],w[::2]) for g,m,P,u,I,w in MESH if g=='legs']
def deep(p,A,x0,hz,hy):
    V=np.concatenate([p.lbs(P,w) for P,w in LEG]);out=[]
    for sd in 'LR':
        a,b=p.P['thigh'+sd],p.P['shin'+sd];w=0;prev=None
        for z in np.arange(hz-.14,b[2]-.10,-.02):
            f=np.clip((z-a[2])/(b[2]-a[2]),0,1.1);x=a[0]+(b[0]-a[0])*f;q=A[(abs(A[:,2]-z)<.012)&(abs(A[:,0]-x)<.05),1];lim=(hy+.03) if prev is None else prev+.03;q=q[(q<lim)&(q>(hy-.25 if prev is None else prev-.12))]
            if not len(q):
                if prev is None:continue
                break
            prev=np.percentile(q,97);v=V[(abs(V[:,2]-z)<.012)&(abs(V[:,0]-x)<.045),1]
            if len(v)>4:w=max(w,prev-np.percentile(v,12))
        out.append(w)
    return out
def one(c):
    kw=dict(PARAM[c]);r,p=fit(c,**kw);x0,yw,zw=RIMS[c]['at'];h,o=load(c);T=soup([q for q in o if q[1] not in BELTS.get(c,())],['body']);hip=p.P['thighR'];hz=hip[2];ce=T.mean(1);T=T[(abs(ce[:,0]-x0)<.34)&(ce[:,2]<hz)&(ce[:,2]>hz-.62)&(ce[:,1]<hip[1]+.2)&(ce[:,1]>r['floor']+.09)]
    nn=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]);T=T[abs(nn[:,1])>.45*np.linalg.norm(nn,axis=1)];a=np.linalg.norm(np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]),axis=1);n=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]);R=np.random.default_rng(1);k=R.choice(len(T),60000,p=a/a.sum());u=R.random((60000,2));u=np.where(u.sum(1)[:,None]>1,1-u,u);S=T[k,0]+u[:,:1]*(T[k,1]-T[k,0])+u[:,1:]*(T[k,2]-T[k,0])
    res=[];root=p.root.copy()
    for up in(0,.015,.03,.045,.06):
        for lf in(1,1.03,1.06,1.09):
            p.root=root+[0,up,0];p.lf=lf;p.solve();w=[]
            for R_ in(PED[c]['gas'][2],PED[c]['brake'][2] if c!='nascar' else PED[c]['gas'][2]):
                m=0
                for sd,b,i in(('L',REST[c],0),('R',R_,1)):foot(p,c,sd,b,r['floor'],KN[c][i]*(-1 if sd=='L' else 1))
                w+=deep(p,S,x0,p.P['thighR'][2],hip[1])
            res.append((up,lf,[round(float(x)*1e3) for x in w]))
            if max(w)<.006:break
    return c,res
if __name__=='__main__':
    out={}
    with Pool(4) as q:
        for c,r in q.imap(one,CARS):
            ok=[x for x in r if max(x[2])<=9];b=min(ok,key=lambda x:x[0]/.010+(x[1]-1)/.03) if ok else min(r,key=lambda x:max(x[2]));print(c,'now',r[0][2],'->',b);out[c]=[b[1],b[0]]
    json.dump(out,open('legs.json','w'))
