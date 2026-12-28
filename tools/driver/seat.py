from grip import *
from car import *
RIMS=pickle.load(open('rims.pkl','rb'))
X=np.array([1.,0,0])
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
def arms(p,c,ph=(61,-61),al=(50,50),de=(-34,-34),pole=(.75,-1,.35),fingers=None,turn=0):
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
        if fingers is None:o[sd]['f']=close(p,rim,sd,sec)
    return o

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
ARM={}
def save(c,p):pickle.dump((c,{(g,m):(p.dq(P,w),u,I) for g,m,P,u,I,w in MESH}),open(f'posed_{c}.pkl','wb'))
if __name__=='__main__':
    import sys
    from multiprocessing import Pool
    def one(c):
        r,p,o=make(c);save(c,p);return r,{k:(round(v['miss'],3),round(v['twist']),round(v['bend']),{f:np.degrees(a).round().astype(int).tolist() for f,a in v['f'].items()}) for k,v in o.items()}
    with Pool(4) as q:
        for r,o in q.imap(one,sys.argv[1:] or CARS):print({a:(b.tolist() if hasattr(b,'tolist') else b) for a,b in r.items()},'\n   ',o)
