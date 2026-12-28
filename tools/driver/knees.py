import bpy;import json,sys;from seat import *;from clip import tree;from mathutils.bvhtree import BVHTree
from multiprocessing import Pool
LEG=[(P,I,w) for g,m,P,u,I,w in MESH if g=='legs'];SH={s:[(P,I,w) for g,m,P,u,I,w in MESH if g=='shoe'+s] for s in'LR'}
def one(c):
    r,p=fit(c,**PARAM[c]);B,N,M,at=tree(c);res={};hz=p.P['thighR'][2]
    for sd,balls in(('L',[REST[c]]+([PED[c]['clutch'][2]] if 'clutch' in PED[c] else [])),('R',[PED[c]['gas'][2]]+([PED[c]['brake'][2]] if c!='nascar' else []))):
        best=[]
        for o in(-.3,-.1,0,.1,.2,.3,.45,.65,.9):
            n=0;w_=[]
            for b in balls:
                foot(p,c,sd,b,r['floor'],o)
                for P,I,w in LEG:
                    V=p.lbs(P,w);k=((P[I][:,:,0].mean(1)>0)==(sd=='R'))&(V[I][:,:,2].mean(1)<hz-.12);i=I[k];ov=BVHTree.FromPolygons(V.tolist(),i.tolist()).overlap(B);bad={}
                    for a_,b_ in ov:
                        if M[b_][1]>V[i[a_]].mean(0)[1]-.03 or abs(M[b_][0]-V[i[a_]].mean(0)[0])>.0 and M[b_][1]>r['hip'][0]+.02:bad.setdefault(N[b_],set()).add(a_)
                    n+=sum(len(v) for v in bad.values());w_+=[(k_[1][:14],len(v)) for k_,v in bad.items()]
            best.append((n+abs(o-.3)*4,o,n,w_))
        best.sort(key=lambda v:v[0]);res[sd]=(best[0][1],best[0][2],best[0][3],[(b[1],b[2]) for b in sorted(best,key=lambda v:v[1])])
    return c,res
if __name__=='__main__':
    with Pool(4) as q:X=q.map(one,CARS,chunksize=1)
    for c,r in X:
        for s in'LR':print(c,s,*r[s])
    json.dump({c:[r['L'][0]*-1,r['R'][0]] for c,r in X},open('knees.json','w'))
