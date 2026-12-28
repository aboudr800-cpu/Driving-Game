from car import *;import sys
import pickle
out={}
for c in CARS:
    h,o=load(c);ax=np.array(h['steering']['axis'],float);ax/=np.linalg.norm(ax);at=np.array(h['steering']['at']);T=soup(o,['steering'])
    if ax[2]<0:ax=-ax  # towards the driver
    side=np.cross([0,1,0],ax);side/=np.linalg.norm(side);up=np.cross(ax,side)
    # sample points on the surface
    a=np.linalg.norm(np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]),axis=1);r=np.random.default_rng(1);k=r.choice(len(T),400000,p=a/a.sum());u=r.random((400000,2));u=np.where(u.sum(1)[:,None]>1,1-u,u);P=T[k,0]+u[:,:1]*(T[k,1]-T[k,0])+u[:,1:]*(T[k,2]-T[k,0])
    x,y,z=P@side,P@up,P@ax;R=np.hypot(x,y);ph=np.degrees(np.arctan2(-x,y))%360 # from the top, counter-clockwise as the driver sees it
    tab=[]
    for d in range(0,360,5):
        s=np.abs((ph-d+180)%360-180)<1.5;rr,zz=R[s],z[s];o1=np.percentile(rr,99.7);q=rr>o1-.055
        # tube: grow inwards from the outer edge until a gap or 45 mm
        w=np.sort(rr[q]);g=np.where(np.diff(w)>.004)[0];lo=w[g[-1]+1] if len(g) else w[0];m=rr>=max(lo,o1-.02);tab.append((o1,o1-max(lo,o1-.055),zz[m].min(),zz[m].max()))
    tab=np.array(tab);md=np.median(tab[:,1:],0);bad=(tab[:,3]-tab[:,2])>1.3*(md[2]-md[1]);tab[bad,2:]=md[1:];wide=tab[:,1]>1.3*md[0];sp=[int(d) for d in np.where(wide)[0]*5];tab[wide,1]=md[0];out[c]=dict(at=at,ax=ax,side=side,up=up,tab=tab,spokes=sp,eye=np.array(EYE[c]))
    print(c,sp,'at',at.round(3),'tilt',round(np.degrees(np.arcsin(ax[1])),1),'eye',EYE[c]);print('  R ',' '.join(f'{v*1e3:.0f}' for v in tab[::3,0]));print('  w ',' '.join(f'{v*1e3:.0f}' for v in tab[::3,1]));print('  z ',' '.join(f'{a*1e3:.0f}:{b*1e3:.0f}' for a,b in tab[::3,2:]))
pickle.dump(out,open('rims.pkl','wb'))
