import bpy,pickle,numpy as np,time,mathutils
from skel import *
R=pickle.load(open('slim4.pkl','rb'))
def get(gs):
    P=[];I=[];o=0
    for (a,m),(p,u,i) in R.items():
        if a in gs:P.append(p);I.append(i+o);o+=len(p)
    return np.concatenate(P),np.concatenate(I)
bpy.ops.wm.read_factory_settings(use_empty=True);V=bpy.context
def run(name,gs,vox,bones):
    t=time.time();P,I=get(gs);u,inv=np.unique(I,return_inverse=True);P=P[u];I=inv.reshape(-1,3)
    me=bpy.data.meshes.new(name);me.from_pydata([(p[0],-p[2],p[1]) for p in P.tolist()],[],I.tolist());ob=bpy.data.objects.new(name,me);V.scene.collection.objects.link(ob);V.view_layer.objects.active=ob;ob.select_set(True)
    if name=='body':
        so=ob.modifiers.new('s','SOLIDIFY');so.thickness=.02;so.offset=-1;bpy.ops.object.modifier_apply(modifier='s')
    else:
        import bmesh;bm=bmesh.new();bm.from_mesh(me);bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5);bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary],sides=0);bmesh.ops.triangulate(bm,faces=bm.faces);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);print('open',sum(e.is_boundary for e in bm.edges),'odd',sum(not e.is_manifold for e in bm.edges),'vol',bm.calc_volume());bm.to_mesh(me);bm.free()
    md=ob.modifiers.new('r','REMESH');md.mode='VOXEL';md.voxel_size=vox;bpy.ops.object.modifier_apply(modifier='r')
    ar=bpy.data.armatures.new('a');ao=bpy.data.objects.new('a',ar);V.scene.collection.objects.link(ao);V.view_layer.objects.active=ao;bpy.ops.object.mode_set(mode='EDIT')
    g=lambda v:mathutils.Vector((v[0],-v[2],v[1]))
    for b in bones:e=ar.edit_bones.new(b);e.head=g(J[b]);e.tail=g(END[b])
    bpy.ops.object.mode_set(mode='OBJECT');bpy.ops.object.select_all(action='DESELECT');ob.select_set(True);ao.select_set(True);V.view_layer.objects.active=ao;bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    v=np.zeros(len(ob.data.vertices)*3);ob.data.vertices.foreach_get('co',v);v=v.reshape(-1,3);v=np.stack([v[:,0],v[:,2],-v[:,1]],1);W=np.zeros((len(v),len(NAMES)));gi={x.index:NAMES.index(x.name) for x in ob.vertex_groups if x.name in NAMES}
    for i,q in enumerate(ob.data.vertices):
        for w in q.groups:W[i,gi[w.group]]=w.weight
    print(name,len(v),'none:',(W.sum(1)<.01).mean().round(3),round(time.time()-t,1),flush=True);bpy.ops.object.select_all(action='DESELECT');return v,W
fing=[a+n for a in('t','i','m','r','p') for n in '123']
body=[b for b in NAMES if b[:-1] not in fing]
out={'body':run('body',['torso','sleeves','legs','cuffs','collar','gloveL','gloveR','shoeL','shoeR'],.013,body)}
for s in 'RL':out['glove'+s]=run('glove'+s,['glove'+s],.0028,[b+s for b in ['farm','hand']+fing])
pickle.dump(out,open('w.pkl','wb'))
