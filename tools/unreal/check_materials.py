"""Runs unreal_materials.py without Unreal: every class and property it uses is looked up in Unreal's own list, and every block of sums goes through a real shader compiler. Linux; needs make_surfaces.py to have run.
    pip install unreal-stub slangpy && python tools/unreal/check_materials.py"""
import ctypes as C, glob, importlib.util, os, re, sys, tempfile, types
def package(name): return os.path.dirname(importlib.util.find_spec(name).origin)
F = package('unreal') + '/unreal.py'; L = C.CDLL(glob.glob(package('slangpy') + '/libslang-compiler.so*')[0])
for n, r in (('spCreateSession', C.c_void_p), ('spCreateCompileRequest', C.c_void_p), ('spGetDiagnosticOutput', C.c_char_p)): getattr(L, n).restype = r
session = C.c_void_p(L.spCreateSession(None)); failed = False
src=open(F,encoding='utf-8-sig').read();cls={}
for m in re.finditer(r'^class (\w+)\((\w+)\):\n(.*?)(?=^class |\Z)',src,re.S|re.M): cls[m[1]]=(m[2],m[3])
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
class Cls:
    def __init__(s,c): s.c=c
    def __call__(s): return Obj(s.c)
    def __getattr__(s,n):
        if n.startswith('__'): raise AttributeError
        if not has(s.c,n): bad.append(f'{s.c}.{n}')
        def f(*a):
            if n=='does_asset_exist': return False
            if n=='get_asset_tools': return Cls('AssetTools')
            if n=='create_asset': return Obj(a[2].c,a[0])
            if n=='create_material_expression': o=Obj(a[1].c);o.m=a[0].name;return o
            if n=='connect_material_expressions':
                a_,out,b,into=a
                if b.c=='MaterialExpressionCustom' and into not in [i.p['input_name'] for i in b.p['inputs']]: bad.append('input '+into)
                if b.c=='MaterialExpressionCustom': b.p.setdefault('kinds',{})[into]=(a_,out);
                return True
            if n=='recompile_material': return None
            if n=='connect_material_property':
                if a[1]=='return': code.append(a[0])
                return a[1]!='return' or True
            return True
        if 'CMOT' in n or n.isupper() or n.startswith(('TC_','SAMPLERTYPE','SSM_','MP_')): return s.c+'.'+n
        return f
u=types.ModuleType('unreal')
def ga(n):
    if n=='log': return lambda *a:None
    if n=='load_asset': return lambda p:Obj('Texture2D' if '/T_' in p else 'MaterialInstanceConstant',p)
    if n not in cls: bad.append('class '+n)
    return Cls(n)
u.__getattr__=ga;sys.modules['unreal']=u;sys.argv=[os.path.join(os.path.dirname(os.path.abspath(__file__)),'unreal_materials.py')];exec(compile(open(sys.argv[0]).read(),sys.argv[0],'exec'),{'__file__':os.path.abspath(sys.argv[0]),'__name__':'x'})
kind=lambda e,o:'float4' if o=='RGBA' else {'MaterialExpressionTextureCoordinate':'float2','MaterialExpressionWorldPosition':'float3','MaterialExpressionVertexNormalWS':'float3'}.get(e.c,'float')
for c in code:
    ins=', '.join(f'{kind(*c.p["kinds"][i.p["input_name"]])} {i.p["input_name"]}' for i in c.p['inputs']);body=f'float3 Custom({ins}, out float3 Normal, out float Rough, out float Spec, out float Shade, out float Metal)\n{{\n{c.p["code"]}\n}}\n'
    args=', '.join({'float':'a.x','float2':'a.xy','float3':'a.xyz','float4':'a'}[kind(*c.p["kinds"][i.p["input_name"]])] for i in c.p['inputs']);body+=f'float4 main(float4 a : TEXCOORD0) : SV_Target {{ float3 N; float R, S, H, M; float3 C = Custom({args}, N, R, S, H, M); return float4(C + N, R + S + H + M); }}'
    f=os.path.join(tempfile.mkdtemp(), c.m + '.hlsl'); open(f, 'w').write(body); a = [b'-lang', b'hlsl', b'-entry', b'main', b'-stage', b'fragment', b'-target', b'spirv', b'-profile', b'sm_6_6', b'-o', (f + '.spv').encode(), f.encode()]; q = C.c_void_p(L.spCreateCompileRequest(session)); wrong = L.spProcessCommandLineArguments(q, (C.c_char_p * len(a))(*a), len(a)) or L.spCompile(q); failed |= bool(wrong); print(c.m, 'compiles' if not wrong else 'FAILS\n' + (L.spGetDiagnosticOutput(q) or b'').decode()[:900])
print('names Unreal does not have:', sorted(set(bad)) or 'none'); sys.exit(1 if bad or failed else 0)
