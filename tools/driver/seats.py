import json,sys;from seat import *
from multiprocessing import Pool
from scipy.spatial.transform import Rotation as Ro
q_=lambda G:[round(float(v),4) for v in Ro.from_matrix(G).as_quat()]
r3=lambda v:[round(float(x),4) for x in v]
def one(c):
    r,p,o=make(c);save(c,p);R=RIMS[c];x0=R['at'][0];d=dict(k=r['k'],floor=round(r['floor']+.008,3));L=0
    d['still']=[[*r3(p.P[n]),*q_(p.G[n])] for n in('pelvis','spine','chest','neck','head','clavL','clavR')]
    d['hands']=[[*r3(p.P['hand'+s]-R['at']),*q_(p.G['hand'+s])] for s in'LR'];d['fingers']=[[q_(p.L[f+k+s]) for f in'timrp' for k in'123'] for s in'LR']
    d['home']=ARM.get(c,{}).get('ph',(61,))[0]
    if c in PD.PART:
        rim=Rim(R);x=[fingers(p,c,sd,rim,o[sd]['sec']) for sd in 'LR'];d['reach']=[[[q_(l) for l in k] for k in a[0]] for a in x];r['reach']=[a[1] for a in x]
    d['rim']=[[round(float(t[0]-t[1]/2),4),round(float((t[2]+t[3])/2),4)] for t in R['tab']];d['spokes']=[s for s in R['spokes']]
    d['rest']=r3(np.array(REST[c])+[x0,0,0]);d['pedals']={};d['knees']=json.load(open('knees.json'))[c]
    for n,(a,b,pad,h) in PED[c].items():
        e=dict(pad=r3(np.array(pad)+[x0,0,0]),hinge=r3(h));
        if a:e['box']=[r3(np.array(a)+[x0,0,0]),r3(np.array(b)+[x0,0,0])]
        d['pedals'][n]=e
    return c,d,{k:v for k,v in r.items() if k in('gap','over','k','reach')}
if __name__=='__main__':
    with Pool(4) as q:X=q.map(one,CARS,chunksize=1)
    for c,_,r in X:print(c,r)
    json.dump({c:d for c,d,_ in X},open(sys.argv[1],'w'),separators=(',',':'))
