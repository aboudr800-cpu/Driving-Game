# smooth the thinned cloth, then read the picture places again from the full model at the new spots
import pickle,numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
def soften(P,I,n,l=.5):
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();k=q.max()+1;e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];e=e[e[:,0]!=e[:,1]];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(k,k)).tocsr();both=A.multiply(A.T)>0;edge=np.zeros(k,bool);z=coo_matrix(A-A.multiply(both));edge[z.row]=edge[z.col]=True
    A=((A+A.T)>0).astype(float);D=np.asarray(A.sum(1)).ravel();x=np.zeros((k,3));np.add.at(x,q,P);x/=np.bincount(q,minlength=k)[:,None]
    for i in range(n):
        for f in(l,-l*1.04):d=(A@x)/np.maximum(D,1)[:,None]-x;d[edge]*=.0;x=x+f*d
    return x[q]
from skel import J
def even(P,I,k,n):  # plain smoothing, as strong at each corner as k says; the open edge only moves along itself
    _,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();m=q.max()+1;e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];e=e[e[:,0]!=e[:,1]];A=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(m,m)).tocsr();A.data[:]=1;O=(A-A.multiply(A.T)).tocoo();O.eliminate_zeros();b=np.zeros(m,bool);b[O.row]=b[O.col]=1
    E=coo_matrix((np.ones(len(O.row)),(O.row,O.col)),(m,m)).tocsr();E=((E+E.T)>0).astype(float);A=((A+A.T)>0).astype(float);D=np.asarray(A.sum(1)).ravel();De=np.maximum(np.asarray(E.sum(1)).ravel(),1);x=np.zeros((m,3));np.add.at(x,q,P);x/=np.bincount(q,minlength=m)[:,None];w=np.zeros(m);w[q]=k
    for _ in range(n):d=np.where(b[:,None],(E@x)/De[:,None],(A@x)/np.maximum(D,1)[:,None])-x;x=x+.6*d*w[:,None]
    return x[q]
def along(P):
    s=np.where(P[:,0]>0,1,-1)[:,None];a,b=J['farmR'],J['handR'];d=(b-a)/np.linalg.norm(b-a);return (P*np.concatenate([s,s*0+1,s*0+1],1)-a)@d
st=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1))
def axis():
    a,b=J['farmR'],J['handR'];d=(b-a)/np.linalg.norm(b-a);return a,d
def ring(P,t,ts):  # middle and size of the sleeve or glove along the forearm (right side)
    a,d=axis();q=P-a-np.outer((P-a)@d,d);c=[];r=[]
    for x in ts:
        w=np.exp(-((t-x)/.007)**2);w=w*(abs(t-x)<.02);
        if w.sum()<1:c.append([np.nan]*3);r.append(np.nan);continue
        k=w>1e-3;o=(q[k].max(0)+q[k].min(0))/2;c.append(o);r.append((np.linalg.norm(q[k]-o,axis=1)*w[k]).sum()/w[k].sum())
    c=np.array(c);r=np.array(r);ok=~np.isnan(r)
    for v in(c[:,0],c[:,1],c[:,2],r):v[:]=np.interp(ts,ts[ok],v[ok])
    return c,r
def full(P,t,I):  # the glove's opening is slanted: pull it down to one even edge well inside the sleeve
    a,d=axis();sg=np.where(P[:,0]>0,1,-1);X=P*np.stack([sg,sg*0+1,sg*0+1],1);_,q=np.unique(np.round(P*2e4).astype(int),axis=0,return_inverse=True);q=q.ravel();e=q[np.concatenate([I[:,[0,1]],I[:,[1,2]],I[:,[2,0]]])];n=q.max()+1;key=np.sort(e,1);u,c=np.unique(key[:,0]*n+key[:,1],return_counts=True);b=np.zeros(n,bool);k=u[c==1];b[k//n]=1;b[k%n]=1;b=b[q]&(t<.37)
    u1=np.cross(d,[0,1,0]);u1/=np.linalg.norm(u1);u2=np.cross(d,u1);o=X-a-np.outer((X-a)@d,d)-REF['g'][0];th=np.arctan2(o@u2,o@u1);G=np.linspace(-np.pi,np.pi,49);lo=[]
    for x in G:
        dd=np.abs((th[b]-x+np.pi)%(2*np.pi)-np.pi);w=np.exp(-(dd/.16)**2)+1e-9;lo.append((w*t[b]).sum()/w.sum())
    print('edge',np.round(lo[::6],3));l=np.interp(th,G,lo);top=.365;E_=.228+.012*np.cos(th-1);t2=np.where(t<top,top-(top-t)*(top-E_)/(top-l),t);t2=np.where(b,E_,np.maximum(t2,E_));X=X+np.outer(t2-t,d);return X*np.stack([sg,sg*0+1,sg*0+1],1)
U1=lambda d:(lambda u:u/np.linalg.norm(u))(np.cross(d,[0,1,0]))
G_=np.linspace(-np.pi,np.pi,73)
def outline(P,x,mid):  # how far the cloth stands off the middle line, all the way round, at one place along the arm
    a,d=axis();t=along(P);m=(abs(t-x)<.012)&(P[:,0]>0);o=P[m]-a-np.outer(t[m],d)-mid;u=U1(d);v=np.cross(d,u);th=np.arctan2(o@v,o@u);r=np.linalg.norm(o,axis=1);w=np.exp(-(((G_[:,None]-th+np.pi)%(2*np.pi)-np.pi)/.22)**2)+1e-12;return (w*r).sum(1)/w.sum(1)
def wrist(P,t,g):  # sleeve and glove share one outline from forearm to hand; the glove lies just inside
    a,d=axis();sg=np.where(P[:,0]>0,1,-1);M=np.stack([sg,sg*0+1,sg*0+1],1);X=P*M;f=st(.19,.35,t)[:,None];mid=REF['s'][0]*(1-f)+REF['g'][0]*f;al=a+np.outer((X-a)@d,d);o=X-al-mid;u=U1(d);v=np.cross(d,u);x,y=o@u,o@v;th=np.arctan2(y,x);r=np.interp(th,G_,REF['so'])*(1-f[:,0])+np.interp(th,G_,REF['go'])*f[:,0]
    waist=1-.13*np.exp(-((t-.31)/.04)**2);r=r*waist*((1.05+.012*(1-st(.22,.27,t))-.05*st(.29,.35,t)) if g[:5]=='glove' else 1-.05*st(.205,.235,t));n=al+mid+(u*np.cos(th)[:,None]+v*np.sin(th)[:,None])*r[:,None];w=(1-st(.32,.352,t)) if g[:5]=='glove' else st(.17,.20,t);X=X+(n-X)*w[:,None];return X*M
R=pickle.load(open('slim3.pkl','rb'));W=pickle.load(open('raw.pkl','rb'))
REF={}
for n_,k_,x_ in(('s','sleeves',.18),('g','gloveR',.35)):
    P_,_,I_=[v for k,v in R.items() if k[0]==k_ and k in W][0];q_=np.unique(I_);P_=P_[q_];P_=P_[P_[:,0]>0];c_,r_=ring(P_,along(P_),np.array([x_]));REF[n_]=(c_[0],r_[0])
for n_,k_,x_ in(('s','sleeves',.185),('g','gloveR',.35)):
    P_=[v for k,v in R.items() if k[0]==k_ and k in W][0][0];REF[n_+'o']=outline(P_,x_,REF[n_][0])
print({k:np.round(v,3) for k,v in REF.items() if k in('so','go')})
N={'sleeves':30,'legs':10,'torso':8,'collar':4,'gloveL':4,'gloveR':4}
for k,(Po,Uo) in W.items():
    P,U,I=R[k];q=np.unique(I);m=np.full(len(P),-1);m[q]=np.arange(len(q));P=P[q];I=m[I];Q=soften(P,I,N[k[0]]);t=along(P);g=k[0]
    if g[:5]=='glove':Q=even(Q,I,1-st(.325,.365,t),60);Q=even(Q,I,.35*np.ones(len(Q)),4)
    if g=='sleeves':Q=even(Q,I,.25+.75*st(.16,.23,t),14);Q=even(Q,I,st(.19,.24,t),40)
    if g=='sleeves' or g[:5]=='glove':Q=full(Q,t,I) if g[:5]=='glove' else Q;a_,d_=axis();sg=np.where(Q[:,0]>0,1,-1)[:,None];D_=np.concatenate([sg*d_[0],sg*0+d_[1],sg*0+d_[2]],1);t=along(Q);Q=Q+D_*((np.minimum(t,.287)-t) if g=='sleeves' else 0*t)[:,None];t=along(Q);Q=wrist(Q,t,g);Q=even(Q,I,.3*((t>.2)&(t<.35)),3)
    f=I.ravel();u=U.reshape(-1,2);x=Q[f];x0=P[f]
    s=.12;T=cKDTree(np.hstack([Po,Uo*s]));out=u.copy();key,first,inv=np.unique(np.round(np.hstack([x0*1e5,u*2e4])).astype(int),axis=0,return_index=True,return_inverse=True);inv=inv.ravel();xs,us=x[first],u[first]
    for it in range(2):
        d,j=T.query(np.hstack([xs,us*s]),k=14);w=np.exp(-(d/(d[:,6:7]+1e-9))**2)[:,:,None];A=np.concatenate([Po[j]-xs[:,None],np.full(j.shape+(1,),.002)],2);Aw=A*w;G=np.einsum('nki,nkj->nij',Aw,A)+np.eye(4)*1e-12+np.diag([1e-9]*3+[0]);B=np.einsum('nki,nkj->nij',Aw,Uo[j]);c=np.linalg.solve(G,B);v=c[:,3]*.002;ok=(np.linalg.norm(v-us,axis=1)<.03)[:,None];us=np.where(ok,v,us)
    print(k[0],len(Po),len(P),'moved',np.percentile(np.linalg.norm(us-u[first],axis=1),[50,95,100]).round(4));R[k]=(Q,us[inv].reshape(-1,3,2),I)
def level(P,U,I,s=.12,k=26):  # the picture lies evenly on the cloth: every corner's place follows from all those around it
    f=I.ravel();u=U.reshape(-1,2);x=P[f];key,first,inv=np.unique(np.round(np.hstack([x*2e4,u*2e3])).astype(int),axis=0,return_index=True,return_inverse=True);inv=inv.ravel();xs,us=x[first],u[first].copy()
    for it in range(3):
        d,j=cKDTree(np.hstack([xs,us*s])).query(np.hstack([xs,us*s]),k=k);w=np.exp(-(d/(d[:,k//2:k//2+1]+1e-9))**2)[:,:,None];A=np.concatenate([xs[j]-xs[:,None],np.full(j.shape+(1,),.002)],2);Aw=A*w;G=np.einsum('nki,nkj->nij',Aw,A)+np.diag([1e-8]*3+[0]);c=np.linalg.solve(G,np.einsum('nki,nkj->nij',Aw,us[j]));v=c[:,3]*.002;us=np.where((np.linalg.norm(v-us,axis=1)<.02)[:,None],v,us)
    print('level',np.percentile(np.linalg.norm(us-u[first],axis=1),[50,95,100]).round(4));return us[inv].reshape(-1,3,2)
for k in R:
    if k[0] in N and k[0]!='collar':P,U,I=R[k][:3];print(k);R[k]=(P,level(P,U,I,*((.5,40) if k[0][:5]=='glove' else (.12,70) if k[0]=='torso' else (.12,30))),I)
pickle.dump(R,open('slim4.pkl','wb'))
