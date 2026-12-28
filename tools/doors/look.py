"""A first look at the M4 with its driver's door open:  python tools/doors/look.py <degrees> <name> <views, such as q,in,edge,f>   (python with bpy, scipy, pillow; pictures land in the folder it is run from)
The door is already in pieces of its own in the model; `door()` says which. Only the mirror and the trim along the window hang together with the pillars and are cut free. See tools/GETTING_OUT.md."""
import os,sys,json,struct,gzip,io,math,numpy as np,bpy
from PIL import Image; from mathutils import Vector
from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
ang=float(sys.argv[1]); out=sys.argv[2]; views=sys.argv[3].split(','); 
b=gzip.decompress(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/models/m4.bin'),'rb').read()); n=struct.unpack('<I',b[:4])[0]; h=json.loads(b[4:4+n]); o=4+n; swap=lambda v:np.stack([v[...,0],-v[...,2],v[...,1]],-1)
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; imgs={}
def pic(i,srgb=True):
    if i not in imgs:
        a,l=h['images'][i][:2]; im=Image.open(io.BytesIO(b[o+a:o+a+l])); f=f'im{i}.png'; im.convert('RGBA').save(f); imgs[i]=bpy.data.images.load(__import__('os').path.abspath(f)); imgs[i].colorspace_settings.name='sRGB' if srgb else 'Non-Color'
    return imgs[i]
def mat(name,paint=(.02,.055,.22)):
    d=h['mats'].get(name,{}); m=bpy.data.materials.new(name); m.use_nodes=True; m.use_backface_culling=False; N,L=m.node_tree.nodes,m.node_tree.links; B=N['Principled BSDF']; c=d.get('color') or [.2,.2,.2]; B.inputs['Base Color'].default_value=(*c[:3],1); B.inputs['Roughness'].default_value=d.get('rough',.6); B.inputs['Metallic'].default_value=d.get('metal',0)
    if d.get('role')=='paint': B.inputs['Base Color'].default_value=(*paint,1); B.inputs['Metallic'].default_value=.45; B.inputs['Roughness'].default_value=.35; B.inputs['Coat Weight'].default_value=1
    elif d.get('map') is not None:
        t=N.new('ShaderNodeTexImage'); t.image=pic(d['map']); L.new(t.outputs[0],B.inputs['Base Color'])
        if d.get('alpha') or d.get('cut'): L.new(t.outputs[1],B.inputs['Alpha'])
    if d.get('role') in('glass','lens') or 'glass' in name.lower(): B.inputs['Base Color'].default_value=(.05,.06,.07,1); B.inputs['Alpha'].default_value=.28; B.inputs['Roughness'].default_value=.02
    return m
mats={}; H=np.array([-.845,0,-.745]); C,Sn=math.cos(math.radians(ang)),math.sin(math.radians(ang))
def swing(P): # opens outwards about an upright line at the front edge
    q=P-H; return np.stack([q[:,0]*C-q[:,2]*Sn,q[:,1],q[:,0]*Sn+q[:,2]*C],1)+H
def spin(N): return np.stack([N[:,0]*C-N[:,2]*Sn,N[:,1],N[:,0]*Sn+N[:,2]*C],1)
def door(p,lo,hi,t):
    if p['group'] in('mirror0',): return True
    if p['group']=='window' : return True
    if hi[0]>-.555 or lo[2]<-.80 or hi[2]>.69: return False
    if lo[1]<.31 and hi[1]<.45: return False
    c=(lo+hi)/2; m=p['mat']
    if m=='BadgeA_Material1' and hi[1]<.4: return False
    if hi[1]<.375: return False
    if c[0]>-.64 and hi[0]>-.6 and c[1]<.85: return False
    if m in('LightA_Material1','glasswindshiled') : return True
    if m=='EngineA_Material1' or m=='GrilleNoAlpha8A_Material1': return False
    if m=='Coloured_Material_004' and hi[0]>-.70 and lo[2]>.30: return False # belt, buckle, guide
    if m=='InteriorA_Material1' and lo[0]>-.665: return False
    if m=='PaintTNR_Material_004' and hi[2]<-.67 and t<200: return False # hinge halves on the body
    return True
moved=[]
for i,p in enumerate(h['parts']):
    if p['group'] in('kit','wing') : continue
    k=p['verts']; V=np.array(p['lo'])+np.frombuffer(b,'<u2',k*4,o+p['pos']).reshape(-1,4)[:,:3]/65535*np.array(p['size']); F=np.frombuffer(b,'<u4' if p['wide'] else '<u2',p['tris']*3,o+p['idx']).reshape(-1,3).astype(int); Nn=np.frombuffer(b,'i1',k*4,o+p['nor']).reshape(-1,4)[:,:3]/127.
    if p['group'] in('wheelF','wheelR','caliperF','caliperR','steering'):
        base=np.array(h[{'wheelF':'front','caliperF':'front','wheelR':'rear','caliperR':'rear'}.get(p['group'],'steering')].get('at',[0,0,0]) if p['group']=='steering' else [0,0,0],float); V=V+base
        if p['group']!='steering': continue
    _,w=np.unique(np.round(V*5e3).astype(int),axis=0,return_inverse=True); w=w.ravel(); m=w.max()+1; f=w[F]; e=np.concatenate([f[:,[0,1]],f[:,[1,2]]]); lab=connected_components(coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(m,m)),False)[1]; Lb=lab[f[:,0]]; Q=np.zeros((m,3)); Q[w]=V; D=np.zeros(len(F),bool)
    lo=np.full((lab.max()+1,3),9.); hi=-lo; np.minimum.at(lo,lab,Q); np.maximum.at(hi,lab,Q); cnt=np.bincount(Lb,minlength=lab.max()+1); near=np.where((hi[:,0]<-.45)&(cnt>0))[0]; is_=np.array([l for l in near if door(p,lo[l],hi[l],cnt[l])],int); D=np.isin(Lb,is_)
    if p['mat']=='Coloured_Material_004' and p['group']=='body': # mirror and window trim are one piece with the pillars: cut free by hand
        ZR=.632; T=V[F]; strip=(T[...,1]>.9).all(1)&(T[...,1]<1.012).all(1)&(T[...,0]<-.735).all(1)&(T[...,2].min(1)<ZR); cross=strip&(T[...,2].max(1)>ZR+1e-4); newF=[];X=[V];XN=[Nn];XU=[np.frombuffer(b,'<f4',k*2,o+p['uv']).reshape(-1,2)];K=k
        for t in np.where(cross)[0]:
            q=F[t]; ins=V[q,2]<ZR; r=int(np.where(ins==(ins.sum()==1))[0][0]); i0,i1,i2=q[r],q[(r+1)%3],q[(r+2)%3]
            def cut(u,v): f_=(ZR-V[u,2])/(V[v,2]-V[u,2]); return V[u]+(V[v]-V[u])*f_,Nn[u]+(Nn[v]-Nn[u])*f_,XU[0][u]+(XU[0][v]-XU[0][u])*f_
            for a_ in(cut(i0,i1),cut(i0,i2)): X.append(a_[0][None]);XN.append(a_[1][None]);XU.append(a_[2][None])
            A,B_=K,K+1; K+=2; one=ins.sum()==1; newF+=[((i0,A,B_),one),((A,i1,i2),not one),((A,i2,B_),not one)]
        mir=((T[...,0]<-.735)&(T[...,1]>.885)&(T[...,1]<1.12)&(T[...,2]<-.27)&(T[...,2]>-.64)).all(1); D=D|mir|(strip&~cross); keep=~cross; F=np.concatenate([F[keep],np.array([f_ for f_,_ in newF],int).reshape(-1,3)]); D=np.concatenate([D[keep],np.array([m_ for _,m_ in newF],bool)]); V=np.concatenate(X); Nn=np.concatenate(XN); UVX=np.concatenate(XU)
    moved.append((p['mat'],p['group'],int(D.sum())))
    uv=np.frombuffer(b,'<f4',k*2,o+p['uv']).reshape(-1,2) if 'uv' in p else None
    if uv is not None and len(uv)!=len(V): uv=UVX
    for sel,mv in((~D,False),(D,True)):
        if not sel.any(): continue
        G=F[sel]; used,inv=np.unique(G,return_inverse=True); G=inv.reshape(-1,3); P=V[used]; NN=Nn[used]
        if mv: P=swing(P); NN=spin(NN)
        me=bpy.data.meshes.new(p['mat']); me.from_pydata(swap(P).tolist(),[],G.tolist()); me.polygons.foreach_set('use_smooth',[True]*len(G)); 
        if uv is not None: u=me.uv_layers.new(name='uv'); t=uv[used][G.ravel()].copy(); t[:,1]=1-t[:,1]; u.data.foreach_set('uv',t.ravel())
        NN=NN/(np.linalg.norm(NN,axis=1,keepdims=True)+1e-9); me.normals_split_custom_set(swap(NN)[G.ravel()].tolist()); mt=mats.setdefault(p['mat'],None) or mat(p['mat']); mats[p['mat']]=mt; me.materials.append(mt); ob=bpy.data.objects.new(p['mat'],me); sc.collection.objects.link(ob)
print([m for m in moved if m[2]])
g=bpy.data.meshes.new('g'); g.from_pydata([(-9,-9,0),(9,-9,0),(9,9,0),(-9,9,0)],[],[(0,1,2,3)]); gm=bpy.data.materials.new('g'); gm.use_nodes=True; gm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.11,.115,.125,1); g.materials.append(gm); sc.collection.objects.link(bpy.data.objects.new('g',g))
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.62,.72,.9,1); w.node_tree.nodes['Background'].inputs[1].default_value=.7
def look(ob,to): ob.rotation_euler=(Vector(swap(np.array(to,float)).tolist())-ob.location).to_track_quat('-Z','Y').to_euler()
for at,to,size,e in(((-4,3.6,-2.5),(-.8,.6,0),2.,330),((-2,3.8,3.5),(-.8,.6,0),2.5,200)):
    l=bpy.data.lights.new('l','AREA'); l.size=size; l.energy=e; x=bpy.data.objects.new('l',l); x.location=swap(np.array(at,float)).tolist(); look(x,to); sc.collection.objects.link(x)
VS={'q':((-4.0,1.55,1.9),(-.7,.66,-.05),40),'in':((-2.35,1.35,1.55),(-.75,.62,-.15),46),'f':((-3.2,1.5,-3.0),(-.9,.66,0),42),'jamb':((-1.75,1.1,-.35),(-.72,.55,-.1),62),'edge':((-2.0,1.0,.9),(-1.1,.62,-.3),42),'top':((-2.1,3.0,.6),(-.9,.5,-.1),42)}
sc.render.engine='CYCLES'; sc.cycles.samples=14; sc.cycles.use_denoising=True; sc.render.resolution_x,sc.render.resolution_y=1000,640; sc.view_settings.view_transform='AgX'; ims=[]
for v in views:
    e,t,f=VS[v]; cam=bpy.data.cameras.new(v); cam.angle=math.radians(f); cam.clip_start=.02; x=bpy.data.objects.new(v,cam); x.location=swap(np.array(e,float)).tolist(); look(x,t); sc.collection.objects.link(x); sc.camera=x; sc.render.filepath=__import__('os').path.abspath(f'{out}-{v}.png'); bpy.ops.render.render(write_still=True); ims.append(Image.open(f'{out}-{v}.png').convert('RGB'))
W=2 if len(ims)>1 else 1; sh=Image.new('RGB',(1000*W,640*((len(ims)+W-1)//W))); [sh.paste(m,(i%W*1000,i//W*640)) for i,m in enumerate(ims)]; sh.save(out+'.png')
