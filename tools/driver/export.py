import bpy,io,gzip,json,struct,sys,pickle;from seat import *;import recolor
from scipy.spatial.transform import Rotation as Ro
from scipy.sparse import coo_matrix
q_=lambda G:[round(float(v),5) for v in Ro.from_matrix(G).as_quat()]
r3=lambda v:[round(float(x),5) for x in v]
# the pose the skin is bound in: seated, hands closed, whole size, hips at the middle
r,p0=fit('m4',**PARAM['m4']);arms(p0,'m4',**ARM['m4'])
b=Pose(1);b.root=np.zeros(3);b.L={k:v.copy() for k,v in p0.L.items()};b.solve()
def soften(P,I,n,l=.5):
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();k=q.max()+1;e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];e=e[e[:,0]!=e[:,1]];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(k,k)).tocsr();both=A.multiply(A.T)>0;edge=np.zeros(k,bool);z=coo_matrix(A-A.multiply(both));edge[z.row]=edge[z.col]=True
    A=((A+A.T)>0).astype(float);D=np.asarray(A.sum(1)).ravel();x=np.zeros((k,3));np.add.at(x,q,P);x/=np.bincount(q,minlength=k)[:,None]
    for i in range(n):
        for f in(l,-l*1.04):d=(A@x)/np.maximum(D,1)[:,None]-x;d[edge]*=.0;x=x+f*d
    return x[q]
def smooth1(P,I,n):
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();k=q.max()+1;e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];e=e[e[:,0]!=e[:,1]];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(k,k)).tocsr();A=((A+A.T)>0).astype(float);D=np.maximum(np.asarray(A.sum(1)).ravel(),1);x=np.zeros((k,3));np.add.at(x,q,P);x/=np.bincount(q,minlength=k)[:,None]
    for i in range(n):x=x+(.5 if i%2==0 else -.42)*((A@x)/D[:,None]-x)
    return x[q]
def normals_v(P,I):
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();t=P[I];n=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);o=np.zeros((q.max()+1,3))
    for i in range(3):np.add.at(o,q[I[:,i]],n)
    return (o/(np.linalg.norm(o,axis=1)[:,None]+1e-15))[q]
def normals(P,I,deg):
    t=P[I];n=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);u=n/(np.linalg.norm(n,axis=1)[:,None]+1e-15)
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel()[I];M=coo_matrix((np.ones(I.size),(np.repeat(np.arange(len(I)),3),q.ravel())),(len(I),q.max()+1)).tocsc();o=np.zeros((len(I),3,3));c=np.cos(np.radians(deg))
    e=t[:,[1,2,0]]-t;f=t[:,[2,0,1]]-t;an=np.arccos(np.clip((e*f).sum(2)/(np.linalg.norm(e,axis=2)*np.linalg.norm(f,axis=2)+1e-15),-1,1))
    ang={};
    for a in range(len(I)):
        for k in range(3):
            fs=M.indices[M.indptr[q[a,k]]:M.indptr[q[a,k]+1]];ok=fs[u[fs]@u[a]>c];w=(an[ok]*(q[ok]==q[a,k])).sum(1);o[a,k]=(u[ok]*w[:,None]).sum(0)
    return o/(np.linalg.norm(o,axis=2)[:,:,None]+1e-15)
WHITE,BLACK,STEEL=(.80,.81,.83),(.012,.012,.014),(.32,.33,.35)
HEL={'Arctic_pearl':WHITE,'Midnight_blue_lacquer':BLACK,'Blue_graphite':BLACK,'Piano_black':BLACK,'Aqua_piping':WHITE,'Brushed_titanium':STEEL,'Polished_alloy':STEEL,'Release_lever':(.05,.05,.055),'Anodised_orange':WHITE}
SHOE={'Aqua':WHITE,'13__Strap':WHITE,'13__folded_platinum':STEEL,'13__shadow_facet':STEEL,'Nickel':STEEL,'13__Alloy':STEEL,'13__satin_return':STEEL,'13__counter_lip':STEEL,'13__Knit':(.6,.61,.63)}
OUT={}
from mathutils.bvhtree import BVHTree
def shade(V,N):  # how much light the folds, the other cloth and the rim keep out of each spot
    r=np.random.default_rng(4);D=r.normal(size=(40,3));D/=np.linalg.norm(D,axis=1)[:,None];key,fi,inv=np.unique(np.round(V*8e2).astype(int)*64+np.round(N*2).astype(int),axis=0,return_index=True,return_inverse=True);inv=inv.ravel();o=np.zeros(len(fi))
    for a,j in enumerate(fi):
        n=N[j];s=V[j]+n*.0025;s_=Vector(s);t=0;w=0
        for d in D:
            k=d@n;d=d if k>0 else -d;k=abs(k)
            if k<.1:continue
            h=TREE.ray_cast(s_,Vector(d),.11);w+=k
            if h[0] is not None:t+=k*(1-(h[3]/.11)**1.5)
        o[a]=t/max(w,1e-6)
    return (1-.72*np.clip(o,0,1))[inv]
from mathutils import Vector
_v=[];_f=[];_n=0
for g,m,P,u,I,w in MESH:
    if g in('helmet','visor','cuffs','dark'):continue
    _v.append(b.dq(P,w));_f.append(I+_n);_n+=len(P)
h_,o_=load('m4')  # the wheel, seen from the seated figure
_T=soup(o_,['steering'],RIMS['m4']['at']).reshape(-1,3);_T=(_T-p0.P['pelvis'])@p0.G['pelvis']@b.G['pelvis'].T/p0.k;_v.append(_T);_f.append(np.arange(len(_T)).reshape(-1,3)+_n)
TREE=BVHTree.FromPolygons(np.concatenate(_v).tolist(),np.concatenate(_f).tolist())
for g,m,P,u,I,w in MESH:
    if g in('cuffs','dark'):continue
    cloth=g in('torso','sleeves','legs','belt','collar') or g[:5]=='glove' or m=='13__Calf';P=soften(P,I,0) if g in('sleeves','legs','torso','collar','gloveL','gloveR') else soften(P,I,{'sleeves':16,'legs':10,'torso':8,'collar':4,'belt':2}.get(g,3 if g[:5]=='glove' else 0)) if g not in('helmet','visor') else P
    part=('collar' if g=='collar' else 'cloth') if cloth else 'visor' if g=='visor' and m!='Blue_graphite' else 'helmet' if g in('helmet','visor','neck') else 'shoes'
    V=b.dq(P,w)
    if g[:5]=='glove':  # soft folds where the thumb and fingers bend; only in and out, so the picture stays put
        for _ in range(3):n_=normals_v(V,I);V=V+n_*((smooth1(V,I,8)-V)*n_).sum(1)[:,None]*.75
    N=normals(V,I,80 if cloth else 55 if part!='visor' else 60)
    if cloth:U=recolor.uv('glove' if g[:5]=='glove' else 'calf' if m=='13__Calf' else g,u)
    else:
        c=HEL.get(m,BLACK) if g in('helmet','visor') else BLACK if g=='neck' else SHOE.get(m,BLACK);U=None
    top4=np.argsort(-w,1)[:,:4];tw=np.take_along_axis(w,top4,1);tw=np.round(tw/tw.sum(1)[:,None]*255).astype(int);tw[:,0]+=255-tw.sum(1)
    f=I.ravel();row=[V[f],N.reshape(-1,3),top4[f],tw[f],U.reshape(-1,2) if cloth else np.tile(c,(len(f),1)),(shade(V[f],N.reshape(-1,3)) if cloth else np.ones(len(f)))];OUT.setdefault(part,[]).append(row)
# the neck of the suit is closed when the head is not drawn
g,m,P,u,I,w=[x for x in MESH if x[0]=='torso'][0];_,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();E={}
for t in q[I]:
    for a,c in((0,1),(1,2),(2,0)):E[(t[a],t[c])]=1
bd=[(a,c) for a,c in E if (c,a) not in E];rep={v:i for i,v in enumerate(q)};nb=[(a,c) for a,c in bd if min(P[rep[a]][1],P[rep[c]][1])>1.5 and abs(P[rep[a]][0])<.12]
print('neck edges',len(nb))
Ps=P;ch=IX['chest'];mid=np.mean([Ps[rep[a]] for a,_ in nb],0)-[0,.02,0];cw=w[[rep[nb[0][0]]]]*0;cw[0,ch]=1
Vb=b.dq(Ps,w);mv=b.dq(mid[None],cw)[0];up=b.G['chest']@np.array([0,1.,0])
rows=[[],[],[],[],[],[]]
for a,c in nb:
    for v,i in((Vb[rep[c]],rep[c]),(Vb[rep[a]],rep[a]),(mv,None)):
        W4=cw[0] if i is None else w[i];o=np.argsort(-W4)[:4];tw=np.round(W4[o]/W4[o].sum()*255).astype(int);tw[0]+=255-tw.sum()
        for l,x in zip(rows,(v,up,o,tw,(.5,.6),.6)):l.append(x)
OUT['cloth'].append([np.array(x) for x in rows])
data=[];at=0;parts=[]
def put(a,al=4):
    global at
    x=a.tobytes();x+=b'\0'*(-len(x)%al);o=at;data.append(x);at+=len(x);return o
for name,rows in OUT.items():
    V,N,B,W4,X,A_=[np.concatenate([r[i] for r in rows]) for i in range(6)];lo=V.min(0);size=np.ptp(V,0)
    Vq=np.round((V-lo)/size*65535).astype(int);Nq=np.round(N*127).astype(int);Xq=np.round(X*8191).astype(int);K_=np.concatenate([Vq,Nq,B,W4,Xq,np.round(A_*63).astype(int)[:,None]],1);u,inv=np.unique(K_,axis=0,return_inverse=True);inv=inv.ravel();n=len(u);t=inv.reshape(-1,3);t=t[(t[:,0]!=t[:,1])&(t[:,1]!=t[:,2])&(t[:,0]!=t[:,2])]
    # keep triangles that share corners together
    ord_=np.full(n,-1);k=0
    for i in t.ravel():
        if ord_[i]<0:ord_[i]=k;k+=1
    u2=np.zeros((k,u.shape[1]),int);ok=ord_>=0;u2[ord_[ok]]=u[ok];t=ord_[t];n=k;wide=n>65535
    d=dict(group=name,mat=name,lo=r3(lo),size=r3(size),verts=n,tris=len(t),wide=wide)
    d['pos']=put(np.hstack([u2[:,:3],np.zeros((n,1),int)]).astype('<u2'));d['nor']=put(np.hstack([u2[:,3:6],np.full((n,1),127)]).astype('i1'));d['bone']=put(u2[:,6:10].astype('u1'));d['weight']=put(u2[:,10:14].astype('u1'));x=u2[:,14:-1]/8191
    if name in('cloth','collar'):d['uv']=put(x.astype('<f4'));g_=np.round(u2[:,-1:]/63*255);d['col']=put(np.hstack([g_,g_,g_,np.full((n,1),255)]).astype('u1'))
    else:d['col']=put(np.hstack([np.round(x*255),np.full((n,1),255)]).astype('u1'))
    d['idx']=put(t.astype('<u4' if wide else '<u2'));parts.append(d);print(name,n,len(t))
pics=[]
for im,ql in((recolor.color,90),(recolor.bump,92)):f=io.BytesIO();im.save(f,'webp',quality=ql,method=6);x=f.getvalue();pics.append([put(np.frombuffer(x,'u1')),len(x)]);print('picture',len(x))
bones=[dict(name=n,parent=NAMES.index(PAR[n]) if PAR[n] else -1,at=r3(J[n]),q=q_(b.G[n]),p=r3(b.P[n])) for n in NAMES]
head=dict(parts=parts,images=pics,mats=dict(cloth=dict(map=0),collar=dict(map=0),shoes={},helmet={},visor={}),bones=bones)
head=json.dumps(head,separators=(',',':')).encode();head+=b' '*(-len(head)%4);out=gzip.compress(struct.pack('<I',len(head))+head+b''.join(data),9,mtime=0);open(sys.argv[1],'wb').write(out);print('bytes',len(out))
