# slim.py: turn the figure to face forward (game axes: x right, y up, z back), join its parts into a few groups and thin them out
import bpy,pickle,numpy as np,re,time
R=pickle.load(open('fig.pkl','rb'));e=[R[k][0].mean(0) for k in R if 'Sclera' in k[1]];e.sort(key=lambda v:v[0]);d=e[1]-e[0];a=np.arctan2(d[2],d[0]);mid=(e[0]+e[1])/2;print('yaw',np.degrees(a),'eyes',mid)
# put the middle of the hips at x=z=0
t=np.pi-a if 0 else np.pi+a;c,s=np.cos(t),np.sin(t);M=np.array([[c,0,s],[0,1,0],[-s,0,c]])
suit=np.concatenate([R[k][0] for k in R if '05___' in k[1]]);h=suit[(suit[:,1]>.95)&(suit[:,1]<1.05)];o=np.array([(h[:,0].min()+h[:,0].max())/2,0,(h[:,2].min()+h[:,2].max())/2])
G={}
def grp(n,m):
    if re.search('Groom|eye|teeth|tongue|Tear|liner_97',n):return None
    if n.startswith('skin'):return 'neck'
    if n.startswith('Glove'):return None if 'fleece' in m else 'glove'+('L' if 'Left' in n else 'R')
    if m.startswith(('03_','08_')):return None
    if m.startswith('06_'):return 'cuffs'
    if m.startswith('07_'):return 'sleeves'
    if m.startswith('01_'):return 'torso'
    if m.startswith('05_'):return 'legs'
    if n.startswith('Collar'):return 'collar'
    if n.startswith('Belt'):return 'belt'
    if 'GT13' in n:return None if 'cavity' in m or 'Under' in n else 'shoe'+('L' if n.startswith('Left') else 'R')
    if m=='Intake_wall':return 'dark'
    if m in('Blue_violet_iridium','Polycarbonate_edge') and n.startswith('Iridium') or n.startswith('Iridium'):return 'visor'
    if n.startswith('Pivot seats'):return None
    return 'helmet'
for k,(P,Nn,uv,I) in R.items():
    g=grp(*k)
    if not g or g in('cuffs','dark'):continue
    P=(P-o)@M.T
    if g=='neck':
        v=P[I].reshape(-1,3,3);I=I[(v[:,:,1]<1.72).all(1)]
    G.setdefault((g,k[1]),[]).append((P,uv,I))
want={'gloveL':15000,'gloveR':15000,'sleeves':15000,'cuffs':0,'torso':13000,'legs':16000,'collar':2500,'belt':1000,'shoeL':4000,'shoeR':4000,'visor':2200,'helmet':18000,'dark':2500,'neck':600}
want['cuffs']=2500;tot={};RAW={}
for (g,m),l in G.items():tot[g]=tot.get(g,0)+sum(len(x[2]) for x in l)
bpy.ops.wm.read_factory_settings(use_empty=True);out={}
for (g,m),l in G.items():
    t0=time.time();o_=0;Ps=[];U=[];Is=[]
    for P,uv,I in l:Ps.append(P);U.append(uv);Is.append(I+o_);o_+=len(P)
    P=np.concatenate(Ps);uv=np.concatenate(U);I=np.concatenate(Is);_,first,inv=np.unique(np.round(P*2e5).astype(np.int64),axis=0,return_index=True,return_inverse=True);J=inv.ravel()[I];ok=(J[:,0]!=J[:,1])&(J[:,1]!=J[:,2])&(J[:,0]!=J[:,2]);_,u1=np.unique(np.sort(J,1),axis=0,return_index=True);keep=np.zeros(len(J),bool);keep[u1]=1;keep&=ok;J=J[keep];I=I[keep];Q=P[first]
    if g in('torso','sleeves','legs','collar','gloveL','gloveR'):RAW[(g,m)]=(P,uv)
    n=max(40,int(want[g]*len(J)/tot[g]**1.0)) 
    me=bpy.data.meshes.new('x');me.from_pydata([],[],[]);me.vertices.add(len(Q));me.vertices.foreach_set('co',Q.astype('f4').ravel());me.loops.add(J.size);me.loops.foreach_set('vertex_index',J.ravel().astype('i4'));me.polygons.add(len(J));me.polygons.foreach_set('loop_start',np.arange(0,J.size,3,dtype='i4'));me.update();ul=me.uv_layers.new();ul.data.foreach_set('uv',uv[I.ravel()].astype('f4').ravel())
    ob=bpy.data.objects.new('x',me);bpy.context.scene.collection.objects.link(ob);md=ob.modifiers.new('d','DECIMATE');md.ratio=min(1,n/len(J));md.use_collapse_triangulate=True
    r=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh();p=np.zeros(len(r.vertices)*3,'f4');r.vertices.foreach_get('co',p);r.calc_loop_triangles();ix=np.zeros(len(r.loop_triangles)*3,'i4');r.loop_triangles.foreach_get('vertices',ix);lx=np.zeros(len(ix),'i4');r.loop_triangles.foreach_get('loops',lx);uu=np.zeros(len(r.loops)*2,'f4');r.uv_layers[0].data.foreach_get('uv',uu)
    out[(g,m)]=(p.reshape(-1,3),uu.reshape(-1,2)[lx].reshape(-1,3,2),ix.reshape(-1,3));print(g,m[:24],len(J),'->',len(ix)//3,round(time.time()-t0,1),flush=True);bpy.data.objects.remove(ob);bpy.data.meshes.remove(me)
X=np.load('straight.npy');out={k:(np.hstack([P,np.ones((len(P),1))])@X,U,I) for k,(P,U,I) in out.items()};pickle.dump(out,open('slim3.pkl','wb'));pickle.dump({k:(np.hstack([P,np.ones((len(P),1))])@X,U) for k,(P,U) in RAW.items()},open('raw.pkl','wb'));print(sum(len(v[2]) for v in out.values()))
