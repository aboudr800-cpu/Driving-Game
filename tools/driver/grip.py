from pose import *
from scipy.optimize import minimize
GL=PLAIN  # fingers close with the unshaped hand
F=['i','m','r','p'];TH=[118,86,.066,.18,.2];SW=[.12,.06,0,-.06];TIGHT=[0];AH=[.004];LOG={};QUICK=[0];TIP=[np.radians(195)]
def hand(sd):
    a=lambda n:J[n+sd];w=ny(a('i1')-a('p1'));d=(a('i1')+a('m1')+a('r1')+a('p1'))/4-a('hand');d=ny(d-w*(d@w));n=np.cross(d,w)*(1 if sd=='R' else -1)
    if n@np.array([-1 if sd=='R' else 1,0,0])<0:n=-n
    return d,w,n
class Rim:
    """The part of a wheel one holds: an oval ring. at: car place of the hub; turn: how far the wheel is turned (left positive)."""
    def __init__(s,r,scale=1):
        s.at,s.ax,s.side,s.up,s.tab=r['at'],r['ax'],r['side'],r['up'],r['tab']
    def sec(s,ph):
        i=(ph%360)/5;a=int(i)%72;t=i-int(i);v=s.tab[a]*(1-t)+s.tab[(a+1)%72]*t;b=(v[3]-v[2])/2
        w=v[1];return v[0]-w/2,w/2,(v[2]+v[3])/2,b
    def frame(s,ph):
        p=np.radians(ph);e=s.up*np.cos(p)-s.side*np.sin(p);t=-s.up*np.sin(p)-s.side*np.cos(p);return e,t
    def sd(s,P,sec):
        Rc,a,zc,b=sec;q=P-s.at;z=q@s.ax;rad=np.linalg.norm(q-z[:,None]*s.ax,axis=1);x=(rad-Rc);y=z-zc;f=np.sqrt((x/a)**2+(y/b)**2)+1e-9;return (f-1)*np.hypot(x,y)/f
def place(pose,rim,sd,ph,al,de,ahead=None,gap=.0006):
    """Hand bone frame (G,P) so the palm lies on the rim; also returns the section."""
    d,w,n=hand(sd);e,t=rim.frame(ph);sec=rim.sec(ph);ahead=AH[0] if ahead is None else ahead
    T=t*(1 if sd=='R' else -1);N=-(e*np.cos(al)+rim.ax*np.sin(al));B0=np.stack([d,w,n],1)
    k=1 if np.linalg.det(B0)>0 else -1;D=np.cross(T,N)*k
    Ro_=rot(N,de*(1 if sd=='R' else -1));T2=Ro_@T;D2=Ro_@D;G=np.stack([D2,T2,N],1)@B0.T
    c=rim.at+e*sec[0]+rim.ax*sec[2];mc=(J['i1'+sd]+J['m1'+sd]+J['r1'+sd]+J['p1'+sd])/4-J['hand'+sd]
    P,W=GL['glove'+sd];palm=P[(W[:,IX['hand'+sd]]>.6)]-J['hand'+sd]
    h=.06
    for _ in range(6):
        o=c-N*h+D2*ahead-G@mc*pose.k;q=palm@G.T*pose.k+o;m=np.sort(rim.sd(q,sec))[:4].mean();h-=(m-gap)
    return G,o,sec
def close(pose,rim,sd,sec,start=None,ph=61):
    """Curl every finger until it lies on the rim. The hand must be placed."""
    P,W=GL['glove'+sd];e_,t_=rim.frame(ph if sd=='L' else -ph);T_=t_*(1 if sd=='R' else -1);d,w,n=hand(sd);ax=w*(1 if np.cross(w,d)@n>0 else -1);out={}
    for f in F+([] if QUICK[0] else ['t']):
        b=[f+k+sd for k in '123'];ids=[IX[x] for x in b];m=W[:,ids].sum(1)>.5;Q=P[m][::4 if QUICK[0] else 1];Wq=W[m][::4 if QUICK[0] else 1];own=Wq[:,ids].argmax(1)
        sw=(SW[F.index(f)] if f!='t' else 0)*(1 if sd=='R' else -1)
        def setp(a):
            if f=='t':pose.L[b[0]]=rot(ax,a[0])@rot(n,a[1])@rot(d,a[2]);pose.L[b[1]]=rot(tax,a[3]);pose.L[b[2]]=rot(tax,a[4])
            else:
                for i in range(3):pose.L[b[i]]=(rot(n,sw)@rot(ax,a[i])) if i==0 else rot(ax,a[i])
            pose.solve()
        if f=='t':
            td=ny(J['t3'+sd]-J['t1'+sd]);tax=ny(np.cross(td,n)) ;tax=tax if np.cross(tax,td)@n>0 else -tax
        def cost(a):
            setp(a);s=rim.sd(pose.lbs(Q,Wq),sec)-.0008;c=0
            for i in range(3):
                v=np.sort(s[own==i]);
                if f=='t' and i==0:continue
                c+=(np.maximum(v[:4].mean(),0)*1e3)**2*(1 if i else .3)+(0 if f=='t' else TIGHT[0]*(np.maximum(v[:max(4,len(v)//3)].mean(),0)*1e3)**2)
            c+=((np.minimum(s+.0002,0)*1e3)**2).sum()*.4
            if f=='t':  # over the front of the rim, its tip on the inner side
                M=lambda b_,q:pose.P[b_]+pose.G[b_]@(q-J[b_])*pose.k-rim.at
                for q,want,wt in((M(b[2],(J[b[2]]+END[b[2]])/2),np.radians(TH[0]),1.),(M(b[2],J[b[2]]),np.radians(TH[1]),.4)):
                    z=q@rim.ax;r_=q-z*rim.ax;psi=np.arctan2(z-sec[2],np.linalg.norm(r_)-sec[0]);c+=wt*70*((psi if psi>-.9 else psi+2*np.pi)-want)**2
                    c+=wt*((q@T_-TH[2])*1e3)**2*.006
                c+=1.5*(a[1]**2+a[2]**2)+2*a[0]**2+160*(np.minimum(a[3],0)**2+np.minimum(a[4],0)**2)+2*(a[3]-a[4])**2+40*(np.maximum(np.abs(np.array(a)-[0,0,0,TH[3],TH[3]])-[.9,.8,.7,TH[4],TH[4]],0)**2).sum()
            else:
                q=pose.P[b[2]]+pose.G[b[2]]@(END[b[2]]-J[b[2]])*pose.k-rim.at;z=q@rim.ax;r_=q-z*rim.ax;psi=np.arctan2(z-sec[2],np.linalg.norm(r_)-sec[0]);psi=psi+2*np.pi if psi<np.pi/2 else psi;c+=25*max(0,psi-TIP[0])**2
                c+=1.5*(a[1]-a[0]-.1)**2+2*(a[2]-.55*a[1])**2+60*(np.minimum(np.array(a),0)**2).sum()+60*max(0,a[2]-1.2)**2+40*(np.maximum(np.array(a)-[1.3,1.75,1.2],0)**2).sum()
            return c
        if f!='t':  # joint by joint: each part of the finger folds until it lies on the rim, as a real hand closes
            L_=[J[b[1]],J[b[2]],END[b[2]]];far=np.zeros(len(Q),bool)
            for i in range(3):
                v=L_[i]-J[b[i]];x=(Q-J[b[i]])@v/(v@v);far|=(own==i)&(x>.4 if i==0 else x>.15)
            cen=J['i2'+sd];mid=[far&(own==i) for i in range(3)];WANT=np.array([.75,1.15,.75])
            def cf(a):
                setp(a);g_=rim.sd(pose.lbs(Q,Wq),sec);c=0
                for i in range(3):c+=(np.sort(g_[mid[i]])[:2 if QUICK[0] else 6].mean()*1e3-.3)**2*[.6,1,1][i]
                c+=(np.minimum(g_+.0008,0)**2).sum()*1e6*(.6 if QUICK[0] else .15);a=np.array(a);c+=(((a-WANT)*[2.,2.2,2.5])**2).sum()+80*(np.maximum(a-[1.5,1.8,1.15],0)**2+np.maximum([-.1,.2,.15]-a,0)**2).sum();return c
            bst=None
            for x0 in ([start[f]] if start else [[.5,1.1,.7],[.95,1.0,.6]]):
                r=minimize(cf,x0,method='Nelder-Mead',options=dict(maxiter=150,xatol=.004,fatol=.02,initial_simplex=np.array([x0]+[np.array(x0)+.25*np.eye(3)[i] for i in range(3)])))
                if bst is None or r.fun<bst.fun:bst=r
            aa=bst.x;setp(aa);g_=rim.sd(pose.lbs(Q,Wq),sec)*1e3;LOG[f]=(round(bst.fun,1),[round(np.sort(g_[m_])[:2 if QUICK[0] else 6].mean(),1) for m_ in mid])
            setp(aa);out[f]=np.array(aa);continue
        best=None
        for x0 in ([start[f]] if start else [[0,0,0,.2,.2],[.5,.3,0,.2,.2],[-.5,-.3,0,.2,.2],[.3,-.5,.3,.2,.2]] if f=='t' else [[.75,.9,.5],[1.1,1.35,.8],[.7,1.5,.9]]):
            r=minimize(cost,x0,method='Nelder-Mead',options=dict(maxiter=230,xatol=.004,fatol=.02,initial_simplex=np.array([x0]+[np.array(x0)+.25*np.eye(len(x0))[i] for i in range(len(x0))])))
            if best is None or r.fun<best.fun:best=r
        r=best;setp(r.x);out[f]=r.x
    return out
