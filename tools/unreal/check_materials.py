"""Runs unreal_materials.py, unreal_wheels.py, unreal_cars.py, unreal_plants.py, unreal_ui.py and unreal_scene.py without Unreal: every class and property it uses is looked up in Unreal's own list, and every block of sums goes through a real shader compiler. Linux; needs make_surfaces.py to have run.
    pip install unreal-stub slangpy && python tools/unreal/check_materials.py"""
import ctypes as C, glob, importlib.util, os, re, sys, tempfile, types
def package(name): return os.path.dirname(importlib.util.find_spec(name).origin)
F = package('unreal') + '/unreal.py'; L = C.CDLL(glob.glob(package('slangpy') + '/libslang-compiler.so*')[0])
for n, r in (('spCreateSession', C.c_void_p), ('spCreateCompileRequest', C.c_void_p), ('spGetDiagnosticOutput', C.c_char_p)): getattr(L, n).restype = r
session = C.c_void_p(L.spCreateSession(None)); failed = False
src=open(F,encoding='utf-8-sig').read();cls={}
for m in re.finditer(r'^class (\w+)\((\w+)\):\n(.*?)(?=^class |\Z)',src,re.S|re.M): cls[m[1]]=(m[2],m[3])
cls['RideEditor']=('',''.join(f'    def {n}(' + chr(10) for n in ('import_parts','varnish','put_many','bake_crowd')))  # our own, in unreal/Source
cls['RideWorld']=('Actor','    def bake(\n - ``map_name`` ( - ``around_point`` ( - ``reach`` ('); cls['RideForest']=('Actor','    def make_litter(\n'+''.join(f' - ``{n}`` (' for n in ('map_name','old','tree','young','fern','rock'))); cls['RideCar']=('Pawn',''.join(f' - ``{n}`` (' for n in ('car_id','map_name','start_point'))); cls['RideModels']=('',' - ``meshes`` (')
def props(c):
    out=set()
    while c in cls: out|=set(re.findall(r'- ``(\w+)`` \(',cls[c][1]));c=cls[c][0]
    return out
def has(c,n):
    while c in cls:
        if re.search(r'^    (def %s\(|%s\b)'%(n,n),cls[c][1],re.M): return True
        c=cls[c][0]
    return False
bad=[];code=[]
class Obj:
    def __init__(s,c,name=''): s.c=c;s.p={};s.name=name
    def set_editor_property(s,k,v):
        if k not in props(s.c): bad.append(f'{s.c}.{k}')
        s.p[k]=v
    def get_name(s): return s.c
    def __getattr__(s,n):
        if n.startswith('__') or n in ('m',): raise AttributeError(n)
        if n in ('point_light_component','spot_light_component'): return Obj('PointLightComponent' if n[0]=='p' else 'SpotLightComponent')
        if n=='get_components_by_class': return lambda k:[]
        if n=='get_component_by_class': return lambda k:Obj(k.c)
        if n=='static_mesh_component': return Obj('StaticMeshComponent')
        if n=='get_path_name': return lambda:'/Temp/X.X'
        if n=='get_material' and s.c=='StaticMesh': return lambda *a: None
        if n=='get_editor_world': return lambda:Obj('World')
        if n=='get_all_level_actors': return lambda:[]
        if n=='spawn_actor_from_class': return lambda k,*a:Obj(k.c)
        if n=='get_editor_property': return lambda k:s.p.get(k,Obj('PostProcessSettings') if k=='settings' else [])
        if not has(s.c,n): bad.append(f'{s.c}.{n}')
        return lambda *a: 0
class Cls:
    def __init__(s,c): s.c=c
    def __call__(s, *a, **k): return Obj(s.c)
    def __getattr__(s,n):
        if n.startswith('__'): raise AttributeError
        if not has(s.c,n): bad.append(f'{s.c}.{n}')
        def f(*a,**k):
            if n in ('does_asset_exist','does_directory_exist'): return False
            if n=='import_parts': return Obj('StaticMesh')
            if n=='put_many': return Obj('Actor')
            if n=='get_asset_tools': return Cls('AssetTools')
            if n=='create_asset': return Obj(a[2].c,a[0])
            if n=='create_material_expression': o=Obj(a[1].c);o.m=a[0].name;(o.c=='MaterialExpressionCustom' and code.append(o));return o
            if n=='connect_material_expressions':
                a_,out,b,into=a
                if b.c=='MaterialExpressionCustom' and into not in [i.p['input_name'] for i in b.p['inputs']]: bad.append('input '+into)
                if b.c=='MaterialExpressionCustom': b.p.setdefault('kinds',{})[into]=(a_,out);
                return True
            if n in ('project_content_dir','convert_relative_path_to_full'): return '/tmp/'
            if n=='recompile_material': return None
            if n=='connect_material_property':
                return a[1]!='return' or True
            return True
        if 'CMOT' in n or n.isupper() or n.startswith(('TRANSFORM','TC_','SAMPLERTYPE','SSM_','MP_')): return s.c+'.'+n
        return f
u=types.ModuleType('unreal')
def ga(n):
    if n=='log': return lambda *a:None
    if n=='new_object': return lambda c,*a:Obj(c.c)
    if n=='get_editor_subsystem': return lambda c:Obj(c.c)
    if n in ('Vector4','Rotator','Color'): return lambda *a,**k:(n,a,tuple(k))
    if n=='Transform': return lambda at,*a:types.SimpleNamespace(translation=types.SimpleNamespace(x=at[0],y=at[1],z=at[2]))
    if n=='ScopedSlowTask': return lambda *a:__import__('contextlib').nullcontext(types.SimpleNamespace(make_dialog=lambda *a:0,should_cancel=lambda:False,enter_progress_frame=lambda *a:0))
    if n=='log_warning': return lambda *a:None
    if n=='StaticMesh': return Cls(n)
    if n=='LinearColor' or n=='Vector': return lambda *a:tuple(a)
    if n=='load_asset': return lambda p:Obj('Texture2D' if '/T_' in p else 'MaterialInstanceConstant',p)
    if n not in cls: bad.append('class '+n)
    return Cls(n)
u.__getattr__=ga;sys.modules['unreal']=u;here=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,here)
import builtins, io; real_open = open; builtins.open = lambda f, m='r', *a, **k: io.BytesIO(b'') if 'b' in m and 'w' not in m and str(f).endswith(('.png', '.jpg')) and not os.path.exists(f) else real_open(f, m, *a, **k)  # pictures that are not on this machine
for script, more in [x for x in (('unreal_materials.py',[]),('unreal_effects.py',[]),('unreal_weather.py',[]),('unreal_wheels.py',[]),('unreal_cars.py',[]),('unreal_plants.py',[]),('unreal_ui.py',[]),('unreal_phone.py',[]),('unreal_store.py',[]),('unreal_chassis.py',[]),('unreal_park.py',[]),('unreal_city.py',['world','materials']),('unreal_casino.py',[]),('unreal_homes.py',[]),('unreal_scene.py',[]),('unreal_scene.py',['evening'])) if len(sys.argv) < 2 or x[0] in ('unreal_materials.py', *sys.argv[1:])]:
    sys.argv=[os.path.join(here,script),*more]
    try: exec(compile(open(sys.argv[0],encoding='utf-8').read(),script,'exec'),{'__file__':sys.argv[0],'__name__':'x'})
    except SystemExit: pass  # it was only asked for its materials
kind=lambda e,o:'float4' if o=='RGBA' else 'float' if o=='A' else e.p['output_type'].split('CMOT_')[1].lower().replace('float1','float') if e.c=='MaterialExpressionCustom' else {'MaterialExpressionTextureCoordinate':'float2','MaterialExpressionWorldPosition':'float3','MaterialExpressionObjectPositionWS':'float3','MaterialExpressionVertexNormalWS':'float3','MaterialExpressionPerInstanceRandom':'float','MaterialExpressionLocalPosition':'float3','MaterialExpressionTransform':'float3','MaterialExpressionSceneColor':'float3','MaterialExpressionConstant3Vector':'float3','MaterialExpressionCameraVectorWS':'float3','MaterialExpressionTextureSampleParameterCube':'float3','MaterialExpressionVectorParameter':'float3','MaterialExpressionAppendVector':'float4'}.get(e.c,'float')
for c in code:
    given = [(kind(*c.p['kinds'][i.p['input_name']]), i.p['input_name']) for i in c.p['inputs']]; outs = [(o.p['output_type'].split('CMOT_')[1].lower().replace('float1', 'float'), o.p['output_name']) for o in c.p.get('additional_outputs',[])]; back = kind(c,''); a = {'float': 'a.x', 'float2': 'a.xy', 'float3': 'a.xyz', 'float4': 'a'}
    pics = [i.p['input_name'] for i in c.p['inputs'] if c.p['kinds'][i.p['input_name']][0].c in ('MaterialExpressionTextureObject', 'MaterialExpressionTextureObjectParameter')]; given = [(t, n) for t, n in given if n not in pics]  # whole pictures, which the sums read by themselves
    body = back + ' Custom(' + ', '.join([f'{t} {n}' for t, n in given] + [f'out {t} {n}' for t, n in outs]) + ')\n{\n' + c.p['code'] + '\n}\nfloat4 main(float4 a : TEXCOORD0) : SV_Target { ' + ' '.join(f'{t} o{k};' for k, (t, _) in enumerate(outs)) + ' ' + back + ' C0 = Custom(' + ', '.join([a[t] for t, _ in given] + [f'o{k}' for k in range(len(outs))]) + '); return ' + dict(float='C0.xxxx', float2='C0.xyxy', float3='float4(C0, 0)', float4='C0')[back] + ''.join(f' + o{k}{"" if t == "float" else ".xyzz"}' for k, (t, _) in enumerate(outs)) + '; }'
    body = '#define Texture2DSampleLevel(T, S, At, Mip) ((At).xyxy + (Mip))\n#define GetMaterialSharedSampler(A, B) AnySampler\nSamplerState AnySampler; struct FView { float MaterialTextureDerivativeMultiply, OneOverPreExposure; }; static FView View;\n' + ''.join(f'Texture2D {n}; SamplerState {n}Sampler;\n' for n in pics) + body; f=os.path.join(tempfile.mkdtemp(), c.m + '.hlsl'); open(f, 'w').write(body); a = [b'-lang', b'hlsl', b'-entry', b'main', b'-stage', b'fragment', b'-target', b'spirv', b'-profile', b'sm_6_6', b'-o', (f + '.spv').encode(), f.encode()]; q = C.c_void_p(L.spCreateCompileRequest(session)); wrong = L.spProcessCommandLineArguments(q, (C.c_char_p * len(a))(*a), len(a)) or L.spCompile(q); failed |= bool(wrong); print(c.m, c.p['description'] if c.p['description'] != c.m else '', 'compiles' if not wrong else 'FAILS\n' + (L.spGetDiagnosticOutput(q) or b'').decode()[:900])
print('names Unreal does not have:', sorted(set(bad)) or 'none'); sys.exit(1 if bad or failed else 0)
