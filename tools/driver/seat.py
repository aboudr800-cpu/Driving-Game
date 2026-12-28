from grip import *
from car import *
RIMS=pickle.load(open('rims.pkl','rb'))
X=np.array([1.,0,0])
import json
from pedals import PED,REST
BALL=np.array([.004,-.105,-.15]);HEEL=np.array([0,-.105,.03])
def foot(p,c,sd,ball,floor,out=None):
    """Stand the ball of a foot on a place (from the driver's middle), heel on the floor where it reaches."""
    k=p.k;x0=RIMS[c]['at'][0];s=-1 if sd=='L' else 1;b=np.array([x0+ball[0],ball[1]+.006,ball[2]+.006]);floor=floor+.008
    th=np.arcsin(np.clip((ball[1]-floor)/(.18*k),0,np.sin(np.radians(58))));G=rot([0,1,0],-s*np.radians(5))@rot(X,th)
    a=b-G@BALL*k;m=p.limb('thigh'+sd,'shin'+sd,'foot'+sd,a,np.array([s*(p.spread*4 if out is None else out),1,-.2]));p.aim('foot'+sd,G);return m,np.degrees(th)
def sit(c,k,hip,lean,bend,floor,spread=.09,head=-3,balls=None):
    """hip: height and place of the hips; lean: how far the back leans; bend: how much the chest comes forward again"""
    x0=RIMS[c]['at'][0];p=Pose(k);p.root=np.array([x0,hip[0],hip[1]])+np.array([0,J['pelvis'][1]-J['thighR'][1],0])*k
    r=np.radians;p.spread=spread;p.floor=floor
    p.L['pelvis']=rot(X,r(lean+bend));p.L['spine']=rot(X,r(-bend*1.3));p.L['chest']=rot(X,r(-bend*.7));p.L['neck']=np.eye(3);p.solve();p.aim('neck',rot(X,r(lean*.4)));p.aim('head',rot(X,r(head)))
    b=balls or (REST[c],PED[c]['gas'][2]);p.reach=[foot(p,c,sd,q,floor) for sd,q in zip('LR',b)]
    return p
def arms(p,c,ph=(61,-61),al=(0,0),de=(-34,-34),pole=(.75,-1,.35),fingers=None,turn=0):
    rim=Rim(RIMS[c]);o={}
    for i,(sd,s) in enumerate((('L',-1),('R',1))):
        G,P,sec=place(p,rim,sd,ph[i],np.radians(al[i]),np.radians(de[i]))
        had=0
        for t in range(4):  # the shoulder follows when the arm is short
            miss=p.limb('uarm'+sd,'farm'+sd,'hand'+sd,P,np.array([s*pole[0],pole[1],pole[2]]))
            if miss<.001:break
            d=P-p.P['clav'+sd];a=ny(J['uarm'+sd]-J['clav'+sd]);cur=p.G['clav'+sd]@a;ax=np.cross(cur,ny(d));a_=min(.42-had,miss*6)
            if a_<=0:break
            had+=a_;p.aim('clav'+sd,rot(ax,a_)@p.G['clav'+sd])
        tw,b=p.twist(sd,G);o[sd]=dict(miss=miss,twist=tw,bend=b)
        o[sd]['sec']=sec
        if fingers is None:o[sd]['f']=close(p,rim,sd,sec,ph=abs(ph[i]))
    return o

import paddle as PD
def reach(p,c,sd,rim,sec,f='i'):
    """The pointer finger behind its shift paddle: at rest there, and with it pulled. Returns two sets of joint turns and how well they fit."""
    s=1 if sd=='R' else -1;R=RIMS[c];M=np.stack([R['side'],R['up'],R['ax']]);T=PD.paddle(c,s,RIMS);h=json.load(open('paddles.json'))[c];H=np.array(h['hinge'][(s+1)//2]);keep=dict(p.L)
    r=np.random.default_rng(3);ar=np.linalg.norm(np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]),axis=1);k=r.choice(len(T),2500,p=ar/ar.sum());u=r.random((2500,2));u=np.where(u.sum(1)[:,None]>1,1-u,u)
    P,W=GL['glove'+sd];b=[f+q+sd for q in '123'];ids=[IX[x] for x in b];m=W[:,ids].sum(1)>.5;Q=P[m][::2];Wq=W[m][::2];own=Wq[:,ids].argmax(1);d,w,n=hand(sd);ax=w*(1 if np.cross(w,d)@n>0 else -1);res=[];x0s=[[.2,.5,.3,0],[.5,.8,.4,.2],[0,.3,.3,-.2],[-.2,.6,.5,0]]
    v3=END[b[2]]-J[b[2]];pad=(own==2)&(((Q-J[b[2]])@v3/(v3@v3))>.35)&((Q-J[b[2]])@np.cross(ax,ny(v3))*-1>.0) if False else (own==2)
    for pull in(0,1):
        A=PD.pulled(T,H,h['far'],s,pull);S=A[k,0]+u[:,:1]*(A[k,1]-A[k,0])+u[:,1:]*(A[k,2]-A[k,0]);tr=cKDTree(S[:,:2])
        def setp(a):
            for i in range(3):p.L[b[i]]=(rot(n,a[3]*s)@rot(ax,a[i])) if i==0 else rot(ax,a[i])
            p.solve()
        def back(q):  # how far in front of the paddle's far face a spot is, and how far beside it
            dd,i=tr.query(q[:,:2],k=12);z=S[i,2].min(1);return q[:,2]-z,np.maximum(dd[:,0]-.003,0)
        def cost(a,tell=False):
            setp(a);V=p.lbs(Q,Wq);q=(V-R['at'])@M.T;z,o=back(q);e=rim.sd(V,sec);tip=(p.P[b[2]]+p.G[b[2]]@(v3*.6)*p.k-R['at'])@M.T;_,ot=back(tip[None])
            hit=np.where(o<.001,np.maximum(z+.0006,0),0);near=np.sort(np.where(pad&(o<.002),-z,.05+o))[:6].mean()
            if tell:return dict(touch=round(near*1e3,1),beside=round(ot[0]*1e3,1),into=round(hit.max()*1e3,1),rim=round(e.min()*1e3,1))
            a=np.array(a);return ((abs(near)*1e3)**2*.7 if near<.05 else 1700+(ot[0]*1e3)**2)+(np.minimum(hit,.006)**2).sum()*4e5+(np.minimum(e+.0005,0)**2).sum()*16e5+(ot[0]*1e3)**2*.5+6*(a[3])**2+6e3*max(0,abs(a[3])-.13)**2+1.5*(a[1]-a[2]-.2)**2+80*(np.maximum(a-[1.5,1.7,1.1,.35],0)**2+np.maximum([-.45,.05,.03,-.35]-a,0)**2).sum()
        bst=None
        for x0 in(x0s if not pull else [bst0]):
            o_=minimize(cost,x0,method='Nelder-Mead',options=dict(maxiter=220,xatol=.003,fatol=.05,initial_simplex=np.array([x0]+[np.array(x0)+.22*np.eye(4)[i] for i in range(4)])))
            if bst is None or o_.fun<bst.fun:bst=o_
        bst0=list(bst.x);t=cost(bst.x,True);res.append(([p.L[x].copy() for x in b],round(bst.fun),np.round(bst.x,2).tolist(),t))
    p.L=keep;p.solve();return res

def fingers(p,c,sd,rim,sec):
    """Middle and ring finger at the paddle: [resting, pulled], six joints each. The ring finger lies level with every paddle; the middle one bends along with it, as a pair, so they never cross."""
    i=reach(p,c,sd,rim,sec,'r');d,w,n=hand(sd);ax=w*(1 if np.cross(w,d)@n>0 else -1);s=1 if sd=='R' else -1
    pair=[[rot(n,np.clip(a[3],-.05,.05)*s*q)@rot(ax,a[0]-(1-q)*.04),rot(ax,a[1]),rot(ax,a[2])] for a in(i[0][2],i[1][2]) for q in(0,1)]
    return [pair[0]+pair[1],pair[2]+pair[3]],[(q[1],q[3],[float(v) for v in q[2]]) for q in i]

BELTS={'rx7':('int_belt',),'mclaren':('ext_black_7',)}
def around(c):
    """The seat, floor and roof round the driver, from the car's own triangles."""
    f=f'around_{c}.npz'
    try:return dict(np.load(f))
    except OSError:pass
    h,o=load(c);T=soup([q for q in o if q[1] not in BELTS.get(c,())],['body']);x0,yw,zw=RIMS[c]['at'];d=T.mean(1)
    a=np.linalg.norm(np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]),axis=1)/2;near=(abs(T[:,:,0]-x0).min(1)<.3)|((T[:,:,0].min(1)<x0)&(T[:,:,0].max(1)>x0));T=T[near];a=a[near]
    n=np.maximum(1,np.minimum(a*6e4,4e4)).astype(int);k=np.repeat(np.arange(len(T)),n);r=np.random.default_rng(2).random((len(k),2));r=np.where(r.sum(1)[:,None]>1,1-r,r);P=T[k,0]+r[:,:1]*(T[k,1]-T[k,0])+r[:,1:]*(T[k,2]-T[k,0]);P[:,0]-=x0;P=P[(abs(P[:,0])<.3)&(P[:,2]>zw-1.2)&(P[:,2]<zw+1.2)]
    m=abs(P[:,0])<.09;Q=P[m];zz=np.arange(zw-1.0,zw+1.1,.02);yy=np.arange(0,1.7,.02)
    top=np.array([q.max() if len(q:=Q[(abs(Q[:,2]-z)<.012)&(Q[:,1]<yw-.22)&(Q[:,1]>.03),1]) else np.nan for z in zz])
    # backrest: from the wheel backwards, the first surface at each height
    back=np.array([q.min() if len(q:=Q[(abs(Q[:,1]-y)<.012)&(Q[:,2]>zw+.42),2]) else np.nan for y in yy])
    roof=np.array([q.min() if len(q:=Q[(abs(Q[:,2]-z)<.012)&(Q[:,1]>yw+.27),1]) else np.nan for z in zz])
    r=dict(zz=zz,yy=yy,top=top,back=back,roof=roof,P=P);np.savez(f,**r);return r
BODY=[(g,P,w) for g,m,P,u,I,w in MESH if g in('torso','legs','belt')]
HEAD=[(P,w) for g,m,P,u,I,w in MESH if g=='helmet'][0]
FLOOR={'nascar':.51}
def fit(c,k=None,lean=None,bend=14,spread=.09,press=.04,fwd=(0,.03,.06,.09,.12),drop=0,**kw):
    A=around(c);x0,yw,zw=RIMS[c]['at'];best=None;good=~np.isnan(A['roof']);A['roof']=np.interp(A['zz'],A['zz'][good],A['roof'][good]);fl=FLOOR.get(c) or np.nanmin(A['top'][(A['zz']>PED[c]['gas'][2][2]+.12)&(A['zz']<PED[c]['gas'][2][2]+.35)])
    for k,L,fw in [(k_,l,f) for k_ in ([k] if k else (.97,.94,.91,.88)) for l in ([lean] if lean is not None else range(8,34,5)) for f in fwd]:
        hip=[.4,zw+.45]
        for _ in range(5):
            p=sit(c,k,hip,L,bend,fl,spread)
            V=np.concatenate([p.lbs(P[::2],w[::2]) for g,P,w in BODY]);V[:,0]-=x0;q=V[abs(V[:,0])<.12];b=np.interp(q[:,1],A['yy'],np.where(np.isnan(A['back']),9,A['back']));hi=(q[:,1]>hip[0]+.12)
            dz=(b-q[:,2])[hi];hip[1]+=np.percentile(dz,1)+.015-fw
            q2=V[(abs(V[:,0])<.2)&(V[:,2]<hip[1]+.05)&(V[:,2]>hip[1]-.33)];t=np.interp(q2[:,2],A['zz'],np.where(np.isnan(A['top']),-9,A['top']));hip[0]-=np.percentile(q2[:,1]-t,2)+press+drop
        eye=p.P['head']+p.G['head']@np.array([0,.10,-.085])*k;hd=p.lbs(*HEAD);rf=np.interp(hd[:,2],A['zz'],np.where(np.isnan(A['roof']),9,A['roof']));over=(hd[:,1]-rf).max() if c!='svj' else 0
        sh=(p.P['uarmR']+p.P['uarmL'])/2;gap=np.linalg.norm(sh-(RIMS[c]['at']+RIMS[c]['up']*.09));back=np.interp(hd[:,1],A['yy'],np.where(np.isnan(A['back']),9,A['back']));hb=(hd[:,2]-back)[abs(hd[:,0]-x0)<.09].max();far=max(m for m,_ in p.reach)
        E=RIMS[c]['eye'];cost=40*max(0,over+.012)+14*max(0,gap-.535*k)+12*max(0,hb)+abs(eye[2]-E[2])+(1-k)*3+3*max(0,np.mean(dz)-.16)+abs(eye[1]-E[1])*3+15*far+fw*3
        r=dict(c=c,k=k,lean=L,fw=fw,hip=np.round(hip,3),floor=round(float(fl),3),eye=eye.round(3),want=E,over=round(over,3),gap=round(gap,3),headrest=round(hb,3),far=round(far,3),behind=round(float(np.mean(dz)),3),cost=round(cost,3))
        if kw.get('show'):print(k,L,fw,r)
        if best is None or cost<best[0]:best=(cost,r,p)
    return best[1],best[2]
PARAM={c:{} for c in CARS};PARAM['nismo']=dict(k=.89,lean=12,bend=22,drop=.012,fwd=(.125,));PARAM['rx7']=dict(k=.85,lean=27,bend=22,fwd=(.055,));PARAM['nascar']=dict(k=.9,lean=18,fwd=(.05,))
def make(c,**kw):
    r,p=fit(c,**{**PARAM[c],**kw});o=arms(p,c,**ARM.get(c,{}));return r,p,o
ARM={c:dict(ph=(84,-84),de=(-35,-35)) for c in PD.PART}
def save(c,p):pickle.dump((c,{(g,m):(p.dq(P,w),u,I) for g,m,P,u,I,w in MESH}),open(f'posed_{c}.pkl','wb'))
if __name__=='__main__':
    import sys
    from multiprocessing import Pool
    def one(c):
        r,p,o=make(c);save(c,p);return r,{k:(round(v['miss'],3),round(v['twist']),round(v['bend']),{f:np.degrees(a).round().astype(int).tolist() for f,a in v['f'].items()}) for k,v in o.items()}
    with Pool(4) as q:
        for r,o in q.imap(one,sys.argv[1:] or CARS):print({a:(b.tolist() if hasattr(b,'tolist') else b) for a,b in r.items()},'\n   ',o)
