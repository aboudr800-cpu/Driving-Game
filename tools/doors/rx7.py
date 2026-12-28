"""Writes the "cuts" and "made" of rx7.json:  python tools/doors/rx7.py, then build.py rx7.  The RX-7 has a door skin and an inner card and nothing in between, so the jamb, the inside of the door, the rubber, latch, striker and hinge arms are laid along the door's own outline here. "pieces" and "move" in rx7.json are written by hand and kept."""
import json, os, sys, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build as B; from shapes import along; from collections import defaultdict
from scipy.spatial import ConvexHull, cKDTree; from scipy.ndimage import gaussian_filter1d as smooth
def chains(V,F,weld=5e3):
    _,first,w=np.unique(np.round(V*weld).astype(int),axis=0,return_index=True,return_inverse=True); w=w.ravel(); Q=V[first]; f=w[F]; E=defaultdict(int)
    for a,b in np.concatenate([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]]): 
        if a!=b: E[(min(a,b),max(a,b))]+=1
    adj=defaultdict(list)
    for (a,b),n in E.items():
        if n==1: adj[a].append(b); adj[b].append(a)
    used=set(); out=[]
    ends=[v for v in adj if len(adj[v])!=2]+[v for v in adj if len(adj[v])==2]
    for s in ends:
        for t in adj[s]:
            if (s,t) in used: continue
            c=[s,t]; used|={(s,t),(t,s)}
            while len(adj[c[-1]])==2 and c[-1]!=c[0]:
                n=[x for x in adj[c[-1]] if (c[-1],x) not in used]
                if not n: break
                used|={(c[-1],n[0]),(n[0],c[-1])}; c.append(n[0])
            out.append(Q[c])
    return out
def dump(d):
    import json; o=[]
    for k,v in d.items():
        if isinstance(v,list) and v and isinstance(v[0],dict): o.append(f'  "{k}": [\n'+',\n'.join('    '+json.dumps(x) for x in v)+'\n  ]')
        else: o.append(f'  "{k}": '+json.dumps(v))
    return '{\n'+',\n'.join(o)+'\n}\n'
f=B.HERE+'/rx7.json'; d=json.load(open(f)); h,ps,_=B.model('rx7')
def left(i,t): p=ps[i]; L,lo,hi,n=B.pieces(p['V'],p['F']); k=[k for k in np.where(n==t)[0] if hi[k][0]<0][0]; return p['V'],p['F'][L==k]
S=np.concatenate([V[np.unique(F)] for V,F in (left(64,2520),left(65,1315))])
def hull(): Q=S[:,[2,1]]; H=Q[ConvexHull(Q).vertices]; return H
def planes(shrink,maxn=70,skip_top=False):
    H=list(hull()); c=np.mean(H,0); cr=lambda a,b:a[0]*b[1]-a[1]*b[0]
    while len(H)>maxn: H.pop(int(np.argmin([abs(cr(H[i]-H[i-1],H[(i+1)%len(H)]-H[i-1])) for i in range(len(H))])))
    pl=[]
    for i in range(len(H)):
        a,b=H[i-1],H[i]; n=np.array([b[1]-a[1],a[0]-b[0]]); n/=np.linalg.norm(n); n=n if n@(c-a)<0 else -n
        if skip_top and n[1]>.9: continue
        pl.append([0,round(float(n[1]),5),round(float(n[0]),5),round(float(n@a-shrink),5)])
    return pl
# the outline from the front end of the window line down, along the sill and up the rear edge, in (z, y)
H=hull(); c=H.mean(0); i0=np.argmin(np.hypot(H[:,0]+.376,H[:,1]-.726)); o=H[np.argsort(np.arctan2(H[:,1]-c[1],H[:,0]-c[0]))]; o=np.roll(o,-int(np.argmin(np.hypot(o[:,0]+.376,o[:,1]-.726))),0)
i1=int(np.argmin(np.hypot(o[:,0]-.784,o[:,1]-.782))); o=o[:i1+1]; assert o[1][0]<o[0][0],o[:3]
al=lambda P,n: along(np.c_[P,np.zeros(len(P))],n)[:,:2]
def by(P,marks,ns):  # points on a line, counted between marks so that two lines run side by side
    P=al(P,1200); k=[0]+[int(np.argmin(np.hypot(*(P-m).T))) for m in marks]+[len(P)-1]; return np.concatenate([al(P[a:b+1],n+1)[:-1] for a,b,n in zip(k[:-1],k[1:],ns)]+[P[-1:]])
NS=[30,30,44]; out=by(o,[(-.50,.178),(.46,.25)],NS); out=np.c_[smooth(out[:,0],.6,mode='nearest'),smooth(out[:,1],.6,mode='nearest')]
def nrm(P): t=np.gradient(P,axis=0); n=np.c_[t[:,1],-t[:,0]]; n/=np.linalg.norm(n,axis=1,keepdims=True); n=n*np.where((n*(P-c)).sum(1)[:,None]<0,-1,1); n=np.c_[smooth(n[:,0],2,mode='nearest'),smooth(n[:,1],2,mode='nearest')]; return n/np.linalg.norm(n,axis=1,keepdims=True)
N=nrm(out)
V,F=left(23,1372); card=max(chains(V,F),key=len)[:,[2,1]]
if card[0][0]<.5: raise SystemExit('card starts elsewhere')
rim=card[3:36][::-1]; rn=nrm(rim); ope=np.r_[[(-.352,.712),(-.395,.66),(-.424,.60),(-.434,.51)],rim+rn*.010,[(.738,.780)]]; ope=by(ope,[(-.41,.258),(.41,.283)],NS); ON=nrm(ope)
lp=np.concatenate([along(c_,1500) for c_ in (max(chains(*left(64,2520)),key=len),)]); lt=cKDTree(lp[:,[2,1]])
xs=np.array([lp[lt.query_ball_point(q,lt.query(q)[0]+.0015),0].mean() for q in out]); xs=smooth(xs,1,mode='nearest'); E=lp[lt.query(out)[1]]; xo=np.array([lp[lt.query_ball_point(q,max(.012,lt.query(q)[0]+.001)),0].min() for q in out])
Vb,Fb=left(8,5958) if False else (ps[8]['V'],ps[8]['F']); T=Vb[Fb]; w=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); w/=np.linalg.norm(w,axis=1,keepdims=True)+1e-9; m=(w[:,0]<-.8)&(T[:,:,0].max(1)<-.70)&(T[:,:,0].min(1)>-.86)&(B.pieces(Vb,Fb)[3][B.pieces(Vb,Fb)[0]]==5958); cb=T[m].mean(1); xb=smooth(cb[cKDTree(cb[:,[2,1]]).query(out-N*.01)[1],0],3)
r3=lambda x,q:[[round(float(a),4),round(float(b[1]),4),round(float(b[0]),4)] for a,b in zip(np.broadcast_to(x,len(q)),q)]
if __name__=='__main__':
    H_=dict(hand=1)
    d['cuts']=[c for c in d['cuts'] if c.get('hand')]
    pl=planes(.0015); top=planes(.0015,skip_top=True)
    d['cuts']+=[dict(why='black sheet that closes the opening behind the outer skin: its middle lies inside the door',part=8,**{'in':[[-.88,.1,-.66],[-.745,.68,.90]]},planes=pl,clear=False),
      dict(why='its upper edge, rolled inwards under the window line',part=8,**{'in':[[-.88,.55,-.50],[-.725,.745,.90]]},planes=top,clear=False),
      dict(why='its front end, across the end of the dash',part=8,**{'in':[[-.755,.605,-.40],[-.55,.70,-.39]]},planes=[[1,0,0,-.70]],clear=False),
      dict(why='shelf on it',part=8,**{'in':[[-.755,.60,-.56],[-.54,.64,-.39]]},planes=planes(.014)+[[1,0,0,-.742]],clear=False)]
    q=ope-ON*.002; q=q[ConvexHull(q).vertices]; cc=q.mean(0); pq=[]
    while len(q)>30: q=np.delete(q,int(np.argmin([abs((q[i]-q[i-1])[0]*(q[(i+1)%len(q)]-q[i-1])[1]-(q[i]-q[i-1])[1]*(q[(i+1)%len(q)]-q[i-1])[0]) for i in range(len(q))])),0)
    for i in range(len(q)):
        a,b=q[i-1],q[i]; m=np.array([b[1]-a[1],a[0]-b[0]]); m/=np.linalg.norm(m); m=m if m@(cc-a)<0 else -m
        if m[1]>.8: continue
        pq.append([0,round(float(m[1]),5),round(float(m[0]),5),round(float(m@a),5)])
    d['cuts']+=[dict(why='flat liner behind the inner card: with the door open it would stand in the opening',part=8,**{'in':[[-.722,.17,-.56],[-.598,.735,.80]]},planes=pq+[[0,.6,-.8,.62]],clear=False),dict(why='its upper rear end',part=8,**{'in':[[-.722,.60,.45],[-.598,.83,.80]]},planes=pq,clear=False)]
    d['cuts']+=[dict(why='end of the seal under the window, one piece with the seal of the roof',part=15,**{'in':[[-.73,.76,.65],[-.697,.80,.7862]]},planes=[])]
    ke=int(np.argmax((out[:,1]>.668)&(out[:,0]>0)))+1; P='paint_2'; n=170; W=lambda s:out-N*np.reshape(np.broadcast_to(s,len(out)),(-1,1)); bk=.003*np.clip((out[:,1]-.60)/.07,0,1)*(out[:,0]>0); X1=np.minimum(xs+.018,-.744); X2=np.maximum(xb-.010,X1+.001); X3=np.maximum(xb-.006,X2+.001); X4=np.maximum(xb+.003,X3+.001)
    d['made']=[
      dict(why='jamb on the body: wall behind the outer skin, face with the rubber, edge round the opening',kind='loft',to='body',mat=P,out=[-1,0,0],n=n,shade=.5,crease=50,rows=[r3(X1,W(-.0012-bk)),r3(X2,W(-.0008-bk)),r3(X3,W(.003-bk)),r3(X4,W(.0035-bk)),r3(np.maximum(np.maximum(xb+.012,-.742),X4+.001),W(.004-bk)),r3(-.738,W(.008)),r3(-.7285,W(.017)),r3(-.7245,ope+ON*.012),r3(-.718,ope)]),
      dict(why='lip of the seat of the rubber, round the opening',kind='loft',to='body',mat='black',out=[0,1,0],n=n,shade=.35,rows=[r3(-.7185,ope),r3(-.664,ope)]),
      dict(why='rubber on it',kind='bar',to='body',mat='black',r=.0075,sides=10,shade=.3,points=r3(-.7315,ope+ON*.020)[::2]),
      dict(why='inside of the door: folded edge of the skin, wall and face',kind='loft',to='door',mat=P,out=[1,0,0],n=n,shade=.5,crease=50,rows=[q_[:ke] for q_ in [r3(E[:,0]-.0024,E[:,[2,1]]-N*.0035),r3(E[:,0]-.0022,E[:,[2,1]]+N*.0001),r3(np.maximum(xb+.003,xs+.002),W(.0006+.006*(xs>-.76))),r3(np.maximum(np.maximum(xb+.008,-.752),xs+.004),W(.012)),r3(np.maximum(-.7435,xs+.006),W(.028)),r3(-.7415,ope-ON*.012)]]),
      dict(why='edge of the inner card, back to the door',kind='loft',to='door',mat='ext_smooth_plastic',out=[0,-1,0],n=n,shade=.45,crease=50,rows=[q_[:ke] for q_ in [r3(-.7415,ope-ON*.0115),r3(-.7415+.03,ope-ON*.0115),r3(-.690,ope-ON*.014),r3(-.676,ope-ON*.03)]]),
      dict(why='sheet behind the inner card, seen in front of it where the end of the dash fits in',kind='loft',to='door',mat='ext_smooth_plastic',out=[1,0,0],n=24,shade=.5,rows=[r3(-.741,ope[:26]-ON[:26]*.0112),r3(-.741,np.c_[np.linspace(-.08,-.08,26),np.linspace(.735,.30,26)])])]
    L=[[-.634,.712,-.300],[-.622,.692,-.256],[-.609,.660,-.228],[-.602,.625,-.218],[-.600,.593,-.219],[-.603,.545,-.248],[-.611,.499,-.302],[-.625,.458,-.360],[-.640,.422,-.428],[-.648,.422,-.50],[-.625,.722,-.50],[-.630,.720,-.40]]
    e=dict(kind='cap',to='body',mat='int_smooth_plastic',out=[-1,0,0],shade=.5,loop=L)
    d['made']+=[dict(why='end of the dash, which the shut door covers',deep=[-.004,0,0],rim=.006,**e)]
    cu=[v for v in card[36:58]]; cx=[]
    Vc,Fc=left(23,1372); C3=max(chains(Vc,Fc),key=len)[36:58]
    d['made']+=[dict(why='from the front edge of the inner card back to the door, round the end of the dash',kind='loft',to='door',mat='ext_smooth_plastic',out=[0,0,-1],n=40,shade=.4,rows=[[[round(float(x),4) for x in v] for v in C3],[[round(float(-.70),4),round(float(v[1]+(v[1]-.57)*.05),4),round(float(v[2]+.004),4)] for v in C3],[[-.7405,round(float(v[1]+(v[1]-.57)*.08),4),round(float(v[2]+.008),4)] for v in C3]])]
    d['made']+=[dict(why='pillar behind the panel with the handle',kind='loft',to='body',mat='black',out=[0,0,-1],n=40,shade=.35,rows=[[[-.722,.735,.788],[-.722,.765,.796],[-.716,.785,.797],[-.703,.80,.802],[-.69,.825,.806],[-.675,.855,.802],[-.655,.89,.785],[-.635,.925,.762]],[[-.662,.735,.735],[-.662,.765,.742],[-.660,.785,.752],[-.655,.80,.768],[-.652,.825,.782],[-.646,.855,.786],[-.636,.89,.772],[-.622,.92,.75]]])]
    # a quarter round behind the fender: the front edge of the door slides along it, so that the gap stays shut
    Y=np.linspace(.185,.565,14); fr=out[:40]; fr=fr[fr[:,1].argsort()]; fz=np.interp(Y,fr[4:,1],fr[4:,0]); fx=np.interp(Y,fr[4:,1],xs[:40][out[:40][:,1].argsort()][4:]); hx,_y,hz=d['move']['hinge']
    rr=np.hypot(fx-hx,fz-hz)-.0022; ph=np.arctan2(-(fz-hz),fx-hx); RW=[]
    for q_ in np.linspace(4,-56,9): RW.append([[round(float(hx+r_*np.cos(p_+np.radians(q_))),4),round(float(y_),4),round(float(hz-r_*np.sin(p_+np.radians(q_))),4)] for r_,p_,y_ in zip(rr,ph,Y)])
    d['made']+=[dict(why='quarter round behind the fender: the front edge of the door runs along it and the gap stays shut',kind='loft',to='body',mat='black',out=[-1,0,0],n=24,shade=.3,rows=RW)]; print('gap',rr.round(3),np.degrees(ph).round())
    # latch in the rear end of the door, striker on the body, hinges
    k=int(np.argmin(np.abs(out[90:,1]-.50)))+90; q=out[k]; nn_=N[k]; tt=np.array([-nn_[1],nn_[0]]); xm=(xs[k]+-.752)/2; P3=lambda x,a,b:[round(float(x),4),round(float(q[1]+tt[1]*a+nn_[1]*b),4),round(float(q[0]+tt[0]*a+nn_[0]*b),4)]
    db=-.0025; no=[0,float(nn_[1]),float(nn_[0])]
    d['made']+=[dict(why='latch in the rear end of the door',kind='plate',to='door',mat='int_chrome',out=no,thick=.004,soft=.001,shade=.6,loop=[P3(xm+a,b,db+.0015) for a,b in((-.026,-.040),(.020,-.040),(.026,-.034),(.026,.034),(.020,.040),(-.026,.040))]),
      dict(why='its slot',kind='plate',to='door',mat='black',out=no,thick=.004,soft=.0005,shade=.1,loop=[P3(xm+a,b,db+.002) for a,b in((-.010,-.007),(.0265,-.007),(.0265,.007),(-.010,.007),(-.014,0))])]
    d['made']+=[dict(why='screw of the latch',kind='plate',to='door',mat='int_chrome',out=no,thick=.002,soft=.0008,shade=.7,loop=[P3(xm+u+.0045*np.cos(t),w_+.0045*np.sin(t),db+.0032) for t in np.linspace(0,2*np.pi,10,endpoint=False)]) for u,w_ in((-.016,-.028),(.014,-.028),(0,.028))]
    d['made']+=[dict(why='plate of the striker',kind='plate',to='body',mat='int_chrome',out=[0,-no[1],-no[2]],thick=.004,soft=.001,shade=.55,loop=[P3(xm+a,b,-.0022) for a,b in((-.020,-.026),(.020,-.026),(.024,-.022),(.024,.022),(.020,.026),(-.020,.026),(-.024,.022),(-.024,-.022))]),
      dict(why='striker',kind='bar',to='body',mat='int_chrome',r=.0042,sides=10,shade=.6,points=[P3(xm-.012,0,-.001),P3(xm-.012,0,-.014),P3(xm-.010,0,-.0185),P3(xm-.005,0,-.020),P3(xm+.008,0,-.020),P3(xm+.013,0,-.0185),P3(xm+.015,0,-.014),P3(xm+.015,0,-.001)])]
    hx,_y,hz=d['move']['hinge']; ar=lambda r,t:[hx+r*np.cos(np.radians(t)),hz-r*np.sin(np.radians(t))]
    for y in (.31,.585):  # the arms bend round the hinge line, so that they always run through the same slot in the door
        lo_=[ar(.112,t) for t in np.linspace(46,-46,16)]+[ar(.092,t) for t in np.linspace(-46,46,16)]
        for u in (-.018,.018): d['made']+=[dict(why='hinge arm on the pillar',kind='plate',to='body',mat=P,out=[0,1,0],thick=.007,soft=.0012,shade=.45,loop=[[round(float(a_),4),round(y+u,4),round(float(b_),4)] for a_,b_ in lo_])]
        d['made']+=[dict(why='slot of the hinge in the door',kind='plate',to='door',mat='black',out=[0,0,-1],thick=.004,soft=.0005,shade=.15,loop=[[round(-.802+a_,4),round(y+b_,4),round(float(np.interp(y,out[14:34,1][::-1],out[14:34,0][::-1]))-.0004,4)] for a_,b_ in ((-.020,-.030),(.020,-.030),(.020,.026),(-.020,.026))])]
    d['made']+=[dict(why='backing under the panel with the handle',kind='loft',to='door',mat='black',out=[0,0,1],n=8,shade=.3,rows=[[[-.733,.742,.774],[-.690,.742,.700]],[[-.713,.797,.774],[-.684,.797,.704]]]),dict(why='across the front corner under the window line',kind='loft',to='door',mat='black',out=[0,1,0],n=16,shade=.3,rows=[[[-.7155,.7205,-.377],[-.7205,.7215,-.30],[-.7295,.7215,-.15],[-.737,.7225,-.03]],[[-.692,.731,-.352],[-.691,.734,-.29],[-.696,.735,-.15],[-.700,.737,-.03]],[[-.640,.706,-.312],[-.676,.710,-.290],[-.692,.728,-.10]]]),dict(why='front edge of the triangle at the mirror',kind='loft',to='door',mat='black',out=[.6,.3,-.7],n=16,shade=.35,rows=[[[-.703,.742,-.325],[-.694,.784,-.279],[-.681,.816,-.234],[-.668,.847,-.193],[-.662,.863,-.170]],[[-.684,.742,-.270],[-.669,.776,-.220],[-.662,.795,-.196],[-.659,.810,-.176],[-.658,.818,-.169]]]),dict(why='top of that panel',kind='loft',to='door',mat='black',out=[1,0,0],n=8,shade=.4,rows=[[[-.6215,.930,.7395],[-.6035,.963,.7185]],[[-.6215,.911,.7025],[-.5995,.931,.7015]]])]
    M=[m for m in d['made'] if m['to']=='door']; g=lambda i,j:M[i]['rows'][j][-1]
    A=r3(E[ke-7:,0]-.0022,E[ke-7:][:,[2,1]]+N[ke-7:]*.0001)+[[-.708,.799,.785]]
    Bm=[M[0]['rows'][4][-7],g(0,4),[-.7435,.683,.785],[-.735,.706,.7945],[-.724,.735,.7945],[-.718,.750,.7925],[-.708,.766,.782],[-.703,.799,.776]]
    Bc=[M[0]['rows'][5][-7],g(0,5),[-.7415,.692,.692],[-.738,.715,.706],[-.728,.738,.716],[-.716,.755,.718],[-.704,.769,.716],[-.699,.799,.716]]
    C_=[M[1]['rows'][2][-7],g(1,2),[-.696,.692,.689],[-.699,.715,.702],[-.701,.738,.712],[-.698,.755,.716],[-.695,.769,.713],[-.692,.799,.712]]
    d['made']+=[dict(why='rear end of the door under the window line, outer half',kind='loft',to='door',mat=P,out=[0,0,1],n=40,shade=.5,rows=[[[a_+.001,b_-.003,c_-.004] for a_,b_,c_ in A],A,Bm]),dict(why='the same, face towards the cabin',kind='loft',to='door',mat=P,out=[0,0,1],n=40,shade=.5,rows=[Bm,Bc]),dict(why='the same, up to the inner card',kind='loft',to='door',mat='ext_smooth_plastic',out=[0,0,1],n=40,shade=.45,rows=[Bc,C_]),
      dict(why='between the outer and the inner half of the panel with the handle',kind='loft',to='door',mat='black',out=[0,0,1],n=40,shade=.4,rows=[[[-.709,.780,.784],[-.698,.794,.784],[-.684,.817,.781],[-.674,.838,.785],[-.660,.866,.779],[-.644,.898,.763],[-.624,.935,.739],[-.610,.963,.719]],[[-.693,.779,.712],[-.665,.787,.724],[-.661,.807,.731],[-.654,.830,.735],[-.644,.857,.730],[-.633,.882,.719],[-.619,.912,.703],[-.611,.950,.707]]])]
    # nothing of it may show through the skin of the shut door
    from scipy.interpolate import LinearNDInterpolator as LI
    up=S[S[:,1]>.64]; top_=LI(up[:,[0,2]],up[:,1]); side_=LI(S[S[:,1]<.62][:,[1,2]],S[S[:,1]<.62][:,0]); moved=0
    for m in d['made']:
        for row in m.get('rows',[])+[m.get('points',[])]:
            for v in row:
                if v[0]<-.700 and v[1]>.66 and 'handle' not in m['why'] and 'mirror' not in m['why']:
                    t=float(top_(v[0],v[2])); 
                    if t==t and v[1]>t-.004: v[1]=round(t-.004,4); moved+=1
                if 'quarter' in m['why']:
                    t=float(side_(v[1],v[2]))
                    if t==t and v[0]<t+.004: v[0]=round(t+.004,4); moved+=1
    print('moved in',moved)
    open(f,'w').write(dump(d)); print(len(d['cuts']),xs[::12].round(3),xb[::12].round(3))
