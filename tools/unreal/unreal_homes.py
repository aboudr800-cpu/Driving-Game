"""Brings the three houses into the project: every model of houses/build_houses.py, what it is made of, and fire, water and glass. The game itself puts them on their lots (Game/RideHomes), because who lives where and what they have chosen is only known then. After build_houses.py write, unreal_materials.py and unreal_cars.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_homes.py" """
import importlib, json, os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
import ride_rooms; importlib.reload(ride_rooms)
from ride_rooms import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'Homes'); PLACE = '/Game/World/Homes'; INFO = json.load(open(os.path.join(FOLDER, 'home_parts.json'))); LOOKS = INFO['looks']
names = sorted(f[:-4] for f in os.listdir(FOLDER) if f.startswith('T_Ho') and f.endswith('.png')); pictures(FOLDER, PLACE + '/Pictures', [n for n in names if not newer(f'{PLACE}/Pictures/{n}', os.path.join(FOLDER, n + '.png'))]); T.update({n: unreal.load_asset(f'{PLACE}/Pictures/{n}') for n in names}); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Macro',)}); WAVES = '/Game/World/Stops/Pictures'; assets.does_asset_exist(WAVES + '/T_Wave_M') or pictures(os.path.join(ROOT, 'unreal', 'Import', 'StopParts'), WAVES, ['T_Wave_M']); T['T_Wave_M'] = unreal.load_asset(WAVES + '/T_Wave_M')  # the waves come with the gas stations

FOLIAGE = dict(two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); LEAF = ' Color *= 0.8 + 0.4 * Macro.x; Through = Color * 0.55;'
plain, both, leaf = surface('M_Home'), surface('M_HomeThin', two_sided=True), surface('M_HomeLeaf', LEAF, **FOLIAGE); cut = surface('M_HomeCut', LEAF + ' Hole = Map.w;', blend_mode=unreal.BlendMode.BLEND_MASKED, **FOLIAGE); bare = dict(Color=None, Normal=None, Rough=None, Spec=None, Shade=None, Metal=None)
# a wide low fire: tongues that rise, tear off and vanish; across it runs in heights of the flame, up from 0 to 1
m = Mat('M_HomeFire', used_with_nanite=False, two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE); m.give('At', m.node('TextureCoordinate')); m.give('Now', m.node('Time')); m.number('Shine', 1)
m.sums(f'float H = saturate(1.0 - At.y); float2 Q = float2(At.x * 3.1, H * 1.5 - Now * 1.15); float Sum = 0.0, Part = 0.55; for (int I = 0; I < 4; I++) {{ float2 C = floor(Q), F = frac(Q); F = F * F * (3.0 - 2.0 * F); float4 R = frac(sin(float4(dot(C, float2(127.1, 311.7)), dot(C + float2(1, 0), float2(127.1, 311.7)), dot(C + float2(0, 1), float2(127.1, 311.7)), dot(C + float2(1, 1), float2(127.1, 311.7)))) * 43758.5453); Sum += Part * lerp(lerp(R.x, R.y, F.x), lerp(R.z, R.w, F.x), F.y); Part *= 0.5; Q = Q * 2.07 + float2(3.7, -Now * 0.35); }} float Lip = Sum * (1.25 - H) - H * 0.55; float Body = smoothstep(0.10, 0.42, Lip) * smoothstep(0.0, 0.04, H); float3 Hot = lerp(float3(1.0, 0.16, 0.015), float3(1.0, 0.56, 0.18), smoothstep(0.16, 0.62, Lip)); Hot = lerp(float3(0.06, 0.14, 0.7), Hot, smoothstep(0.0, 0.10, H)); Glow = Hot * Body * Body * {8 * LEVEL / 3:.1f} * Shine; Color = 0.0;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR, **bare)); fire = m.m
m = Mat('M_HomeWater', shading_model=unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER, used_with_nanite=False)  # a pool with hardly any wind on it
for n, metres, vx, vy in (('Wide', 5.3, .012, .009), ('Near', 1.7, -.03, .024)): p = m.node('Panner', speed_x=vx, speed_y=vy); m.link(m.world('rg', metres), p, 'Coordinate'); m.picture(n, 'T_Wave_M', p)
m.sums('float2 A = (float2(Wide.x, Wide.y) - 0.5) * 0.05 + (float2(Near.x, Near.y) - 0.5) * 0.04; Color = 0; Normal = normalize(float3(A.x, A.y, 1.0)); Rough = 0.02; Spec = 0.255; Cover = 0.0;', dict(Cover=F1), dict(Cover=unreal.MaterialProperty.MP_OPACITY)); o = m.node('SingleLayerWaterMaterialOutput')
for n, v in (('ScatteringCoefficients', (.0002, .0008, .001)), ('AbsorptionCoefficients', (.0032, .0006, .0004))): m.link(m.node('Constant3Vector', constant=unreal.LinearColor(*v, 1)), o, n)
m.done(); water = m.m; pane = unreal.load_asset(f'{MATS}/M_CarGlass')

def look(n, q):
    if q['water']: return water
    if q['fire']: return fire
    if q['glass']: return instance('MI_Home_' + n, pane, PLACE + '/Materials', dict(Tint=.6 if n == 'PaneDim' else .02), dict(Colour=(.03, .034, .04) if n == 'PaneDim' else (.06, .066, .062)))
    if n == 'SheerCloth': return instance('MI_Home_' + n, pane, PLACE + '/Materials', dict(Tint=.42), dict(Colour=(1, .97, .9)))
    maps = {}; tile = (1 / q['size'][0], 1 / q['size'][1], 0)
    if q['picture']: maps['Map'] = T[f"T_Ho{q['surf']}_C"]
    if q.get('more'): maps['More'] = T[f"T_Ho{q['surf']}_M"]
    kind = cut if q.get('cut') else leaf if q['leaf'] else both if n in THIN else plain
    return instance('MI_Home_' + n, kind, PLACE + '/Materials', dict(Rough0=q['rough'], Metal0=q['metal'], Bump=q['bump'] if q.get('more') else 0, Own=1 if q['own'] else 0, Shine=q['glow'], Sheen=min(1, q['sheen'] * 1.4), Handled=.25 if q['metal'] else .12), dict(Colour=q['color'], TileC=tile, TileM=tile), maps)
THIN = {'Halo', 'Raked'}; skins = {n: look(n, q) for n, q in LOOKS.items()}; default = {f'@{p}': skins[next(iter(q.values()))] for p, q in INFO['wears'].items()}; done = 0  # what the owner has chosen comes from the game; until then the first one
with unreal.ScopedSlowTask(len(INFO['models']), 'The houses') as task:
    task.make_dialog(True)
    for x in INFO['models']:
        task.enter_progress_frame(1, x['file']); path, file = f"{PLACE}/{x['file']}", os.path.join(FOLDER, x['file'] + '.rmesh'); solid = not any(s[0] != '@' and (LOOKS[s]['glass'] or LOOKS[s]['water'] or LOOKS[s]['fire'] or s == 'SheerCloth') or s == '@curtains' for s in x['slots']) and x['triangles'] > 300
        if newer(path, file): mesh = unreal.load_asset(path)
        else: mesh = unreal.RideEditor.import_parts(file, path, False, solid); done += 1
        if dress(mesh, {**skins, **default}, x['slots']) or not newer(path, file): assets.save_loaded_asset(mesh)
shutil.copyfile(os.path.join(FOLDER, 'home_parts.txt'), os.path.join(ROOT, 'unreal', 'Data', 'home_parts.txt')); unreal.log(f"the houses: {len(INFO['models'])} models, {done} of them new, {len(skins)} materials")
