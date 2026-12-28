# pulls the helmeted figure out of the upload: one array set per (part, material), in metres
import json,struct,numpy as np,pickle
f=open('d.glb','rb');h=f.read(20);n=struct.unpack('<I',h[12:16])[0];j=json.loads(f.read(n));base=20+n+8
mm=np.memmap('d.glb',np.uint8,'r');A=j['accessors'];V=j['bufferViews'];N=j['nodes']
T={5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4',5120:'i1',5122:'<i2'};K={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
def acc(i):
    a=A[i];v=V[a['bufferView']];d=np.dtype(T[a['componentType']]);k=K[a['type']];o=base+v.get('byteOffset',0)+a.get('byteOffset',0);st=v.get('byteStride') or d.itemsize*k
    r=np.lib.stride_tricks.as_strided(mm[o:o+st*(a['count']-1)+d.itemsize*k],(a['count'],d.itemsize*k),(st,1));x=np.ascontiguousarray(r).view(d).reshape(-1,k)
    return x.astype('f4')/np.iinfo(d).max if a.get('normalized') else x
from importlib.machinery import SourceFileLoader
def mat(x):
    if 'matrix' in x:return np.array(x['matrix']).reshape(4,4).T
    m=np.eye(4);X,Y,Z,W=x.get('rotation',[0,0,0,1])
    m[:3,:3]=np.array([[1-2*(Y*Y+Z*Z),2*(X*Y-Z*W),2*(X*Z+Y*W)],[2*(X*Y+Z*W),1-2*(X*X+Z*Z),2*(Y*Z-X*W)],[2*(X*Z-Y*W),2*(Y*Z+X*W),1-2*(X*X+Y*Y)]])*np.array(x.get('scale',[1,1,1]));m[:3,3]=x.get('translation',[0,0,0]);return m
out={}
def go(i,m,par):
    x=N[i];m=m@mat(x)
    if 'mesh' in x:
        for p in j['meshes'][x['mesh']]['primitives']:
            at=p['attributes'];P=acc(at['POSITION'])@m[:3,:3].T+m[:3,3]
            if P[:,0].mean()<0:continue
            q=np.linalg.inv(m[:3,:3]);nn=acc(at['NORMAL'])@q;nn/=np.linalg.norm(nn,axis=1)[:,None]+1e-9
            uv=acc(at['TEXCOORD_0']).astype('f4') if 'TEXCOORD_0' in at else np.zeros((len(P),2),'f4');I=acc(p['indices']).reshape(-1,3).astype(np.int64)
            out.setdefault((par.encode('ascii','ignore').decode(),j['materials'][p['material']]['name']),[]).append((P.astype('f4'),nn.astype('f4'),uv,I))
    for c in x.get('children',[]):go(c,m,x.get('name','?'))
for r in j['scenes'][0]['nodes']:go(r,np.eye(4),'')
R={}
for k,l in out.items():
    o=0;I=[]
    for p in l:I.append(p[3]+o);o+=len(p[0])
    R[k]=[np.concatenate([p[c] for p in l]) for c in range(3)]+[np.concatenate(I)]
pickle.dump(R,open('fig.pkl','wb'));print(len(R),sum(len(v[3]) for v in R.values()))
import os;os.makedirs('tex',exist_ok=True)
for i,t in enumerate(j['textures']):
    im=j['images'][t['source']];v=V[im['bufferView']];o=base+v.get('byteOffset',0);open(f'tex/{i}'+('.png' if 'png' in im['mimeType'] else '.jpg'),'wb').write(mm[o:o+v['byteLength']].tobytes())
