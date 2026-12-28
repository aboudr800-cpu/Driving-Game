# only the paddle fingers of the right hand again; the left one is its mirror image (addlegs.py)
import json,sys;from seat import *
from multiprocessing import Pool
from scipy.spatial.transform import Rotation as Ro
def one(c):
    r,p=fit(c,**PARAM[c]);o=arms(p,c,**ARM.get(c,{}));x,t=fingers(p,c,'R',Rim(RIMS[c]),o['R']['sec']);return c,[[[round(float(v),4) for v in Ro.from_matrix(l).as_quat()] for l in k] for k in x],t
if __name__=='__main__':
    d=json.load(open(sys.argv[1]))
    with Pool(4) as q:
        for c,x,t in q.imap(one,list(PD.PART)):d[c]['reach']=[x,x];print(c,t,flush=True)
    json.dump(d,open(sys.argv[1],'w'),separators=(',',':'))
