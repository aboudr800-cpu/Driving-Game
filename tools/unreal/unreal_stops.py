"""Puts the stops of the forest or the canyon (canyon_stops.json) into the level: their buildings and things, with their materials. After forest_stops.py and stop_parts.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_stops.py" <forest_stops.json> [land]        land: also makes the squares of land and road again that the stops changed"""
import importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'StopParts'); PLACE = '/Game/World/Stops'; INFO = json.load(open(os.path.join(FOLDER, 'parts.json'))); LIST = json.load(open(sys.argv[1])); actors, levels = (unreal.get_editor_subsystem(k) for k in (unreal.EditorActorSubsystem, unreal.LevelEditorSubsystem))
def made(asset, *files):
    """Is the asset newer than what it is made from? Then it need not be made again."""
    a = os.path.join(ROOT, 'unreal', 'Content', *asset.split('/')[2:]) + '.uasset'; return os.path.exists(a) and all(os.path.getmtime(a) > os.path.getmtime(f) for f in files)
def bring(names):
    todo = [n for n in names if not made(f'{PLACE}/Pictures/{n}', os.path.join(FOLDER, n + '.png'))]; T.update({n: unreal.load_asset(f'{PLACE}/Pictures/{n}') for n in names if n not in todo}); pictures(FOLDER, PLACE + '/Pictures', todo) if todo else None
MAP = next((m for m in ('Canyon', 'World') if m.lower() in os.path.basename(sys.argv[1]).lower()), 'Forest'); DRY = MAP == 'Canyon'; WATER = {'Canyon': ['Sea'], 'Forest': ['Lake']}.get(MAP, [])  # the big map's sea and lakes come with its city
levels.load_level('/Game/Maps/' + MAP); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Macro', 'T_Rock_C', 'T_Rock_M', 'T_Asphalt_C', 'T_Asphalt_M')}); mean = 'float3(%s)' % ', '.join(f'{v:.5f}' for v in json.load(open(os.path.join(PICTURES, 'surfaces.json')))['Rock']['mean'])
LOOKS = json.load(open(os.path.join(FOLDER, 'looks.json'))); bring([f'T_{s}_{k}' for s in INFO['skins'] for k in 'CM'] + ['T_Wave_M'])
m = Mat('M_Block'); at = m.uv(1.3); [m.picture('Scan' + k, 'T_Rock_' + k, at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 13.)); m.wet(); m.snowy(); m.sums(f'Color = S.Built(ScanC, ScanM, {mean}, float3(0.20, 0.19, 0.17), Macro, 0.5, 0.7, Wet, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade);'); block = m.m
if DRY or MAP == 'World':  # walls of the canyon's own stone
    T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Crag_C', 'T_Crag_M')}); m = Mat('M_BlockDry'); at = m.uv(1.9); [m.picture('Scan' + k, 'T_Crag_' + k, at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 13.)); m.wet(); m.snowy(); m.sums(f'Color = S.Built(ScanC, ScanM, float3(0.23186, 0.14508, 0.08329), float3(0.30, 0.20, 0.13), Macro, 0.15, 0.6, Wet, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade);'); dry = m.m
wood = unreal.load_asset(f'{MATS}/M_Bark'); skins = {s: instance('MI_Stop_' + s, wood, PLACE + '/Materials', dict(Mossy=.35 if s in ('Shakes', 'Log') else .12), maps=dict(Map=T[f'T_{s}_C'], More=T[f'T_{s}_M'])) for s in INFO['skins'] if not s.startswith(('Sign', 'Lit', 'G_'))}
for s in [s for s in INFO['skins'] if s.startswith('Sign')]:  # painted boards: varnish keeps the rain out, so they stay bright
    m = Mat('M_' + s); [m.picture('Scan' + k, f'T_{s}_{k}', m.uv(1)) for k in 'CM']; m.sums('Color = float3(ScanC.x, ScanC.y, ScanC.z) * 0.95; Normal = S.Slant(ScanM, 1.0); Rough = 0.62; Spec = 0.35; Shade = ScanM.w;'); skins[s] = m.m
LEVEL = 20.  # what a glow of 1 is in candela for a square metre
m = Mat('M_Thing'); m.map('Map', f'{TEXS}/T_White_C'); m.map('More', f'{TEXS}/T_Rock_M'); m.picture('Macro', 'T_Macro', m.world('rg', 2.6)); m.colour('Colour', (1, 1, 1, 1)); m.colour('Shine', (0, 0, 0, 1)); [m.number(*v) for v in (('Rough0', .5), ('Metal0', 0), ('Bump', 0), ('Damp', 1), ('Worn', .3), ('Own', 0), ('Always', 0))]; m.wet(); m.give('Lamps', m.node('CollectionParameter', collection=MPC, parameter_name='Lamps'))  # paint, metal and plastic, some with a picture, some with a light of their own
m.snowy(); m.sums(f'Color = Map.xyz * Colour * lerp(1.0, 0.72 + 0.5 * Macro.x, Worn); Normal = S.Slant(More, Bump); Rough = saturate(lerp(Rough0, More.z * Rough0 * 2.0, Own) + (Macro.y - 0.5) * 0.3 * Worn); Shade = lerp(1.0, More.w, Own); S.Soak(Wet * Damp, 0.12, 0.7, Color, Rough, Normal, Spec); Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade); Metal = Metal0; Glow = Map.xyz * Shine * lerp(Lamps, 1.0, Always) * {LEVEL};', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)); thing = m.m; INSIDE = ('goods', 'packs', 'tiles', 'inwall', 'inwhite', 'indark', 'lit', 'glow', 'cool', 'blue', 'CashRegister_01', 'lamplit')
for n, q in LOOKS.items(): skins['G_' + n] = instance('MI_Stop_G_' + n, thing, PLACE + '/Materials', dict(Rough0=q['rough'], Metal0=q['metal'], Bump=q.get('bump', .8 if q.get('pictures') else 0), Damp=0 if n in INSIDE or q.get('room') else 1, Worn=q.get('worn', 0 if n in INSIDE else .35), Own=q.get('own', 0), Always=q.get('always', 0)), dict(Colour=q['color'], Shine=[v * (.4 if n in INSIDE and n not in ('glow', 'cool', 'blue') else 1) for v in q['glow']])  # rooms seen through glass: at full glow they burn out white beside a dull day
        , dict(Map=T[f'T_G_{n}_C'], More=T[f'T_G_{n}_M']) if q.get('pictures') else {})
for s in [s for s in INFO['skins'] if s.startswith('Lit')]: skins[s] = instance('MI_Stop_' + s, thing, PLACE + '/Materials', dict(Rough0=.3, Worn=0), dict(Colour=(.7, .7, .7), Shine=(.85, .85, .85)), dict(Map=T[f'T_{s}_C']))
m = Mat('M_Water', shading_model=unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER, used_with_nanite=False)  # a dark mountain lake with a light wind on it
for n, metres, vx, vy in (('Wide', 31., .006, .004), ('Mid', 9.3, -.011, .017), ('Near', 2.7, .045, .03)): p = m.node('Panner', speed_x=vx, speed_y=vy); m.link(m.world('rg', metres), p, 'Coordinate'); m.picture(n, 'T_Wave_M', p)
m.give('Far', m.node('PixelDepth')); m.sums('float K = saturate(1.0 - Far / 26000.0); float2 A = (float2(Wide.x, Wide.y) - 0.5) * 0.05 + (float2(Mid.x, Mid.y) - 0.5) * 0.075 * (0.35 + 0.65 * K) + (float2(Near.x, Near.y) - 0.5) * 0.10 * K * K; A *= 0.45 + 0.9 * Wide.w; Color = 0; Normal = normalize(float3(A.x, A.y, 1.0)); Rough = lerp(0.12, 0.035, K); Spec = 0.255; Cover = 0.0;', dict(Cover=F1), dict(Cover=unreal.MaterialProperty.MP_OPACITY))
o = m.node('SingleLayerWaterMaterialOutput'); per = .01  # for each centimetre
for n, v in (('ScatteringCoefficients', (.0035, .0085, .0075)), ('AbsorptionCoefficients', (.62, .24, .21))): m.link(m.node('Constant3Vector', constant=unreal.LinearColor(*[q * per for q in v], 1)), o, n)
m.done(); water = m.m
m = Mat('M_Lot'); at = m.uv(1.3); m.picture('GrainC', 'T_Asphalt_C', at); m.picture('GrainM', 'T_Asphalt_M', at); m.picture('Macro', 'T_Macro', m.world('rg', 5.)); m.number('Tar', 0); m.wet()  # paint on the parking bays, worn through to the stones; tar over the joints
m.snowy(); m.sums('float W = saturate((GrainC.w * 0.8 + Macro.y * 0.9 + Macro.z * 0.5 - 0.62) * 3.0) * 0.85; Color = lerp(lerp(float3(0.045, 0.044, 0.043), float3(0.46, 0.45, 0.41), W), float3(0.012, 0.012, 0.013), Tar); Normal = S.Slant(GrainM, 0.7 * (1.0 - 0.6 * Tar)); Rough = lerp(0.8, 0.5, Tar); S.Soak(Wet, 0.7, 0.8, Color, Rough, Normal, Spec); Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade);'); lot = m.m
skins['Paint'] = lot; skins['Water'] = water; skins['Tar'] = instance('MI_Stop_Tar', lot, PLACE + '/Materials', dict(Tar=1)); skins['Stone'] = block; skins['Pane'] = instance('MI_Stop_Pane', unreal.load_asset(f'{MATS}/M_CarGlass'), PLACE + '/Materials', dict(Tint=.025), dict(Colour=(.06, .065, .062))); meshes = {}  # clean glass: a cooler's door has four faces of it, and any grey in them is a veil
for x in INFO['models'] + [dict(file='SM_' + w, slots=['Water']) for w in WATER]:
    glass = x['slots'] in (['Pane'], ['Water'])
    if made(f"{PLACE}/{x['file']}", os.path.join(FOLDER, x['file'] + '.rmesh')):
        mesh = meshes[x['file'][3:]] = unreal.load_asset(f"{PLACE}/{x['file']}"); lost = [q for q in x['slots'] if mesh.get_material(mesh.get_material_index(q)) != skins[q]]
        for q in lost: mesh.set_material(mesh.get_material_index(q), skins[q])
        if lost: assets.save_loaded_asset(mesh)
        continue
    mesh = unreal.RideEditor.import_parts(os.path.join(FOLDER, x['file'] + '.rmesh'), f"{PLACE}/{x['file']}", False, not glass)
    for s in x['slots']: mesh.set_material(mesh.get_material_index(s), skins[s])
    assets.save_loaded_asset(mesh); meshes[x['file'][3:]] = mesh
for a in actors.get_all_level_actors():
    if 'RideStop' in [str(t) for t in a.tags]: actors.destroy_actor(a)
for n in {v[0] for v in LIST['things'] if '/' in v[0]}: meshes[n] = unreal.load_asset('/Game/World/Models/' + n)  # rocks and trees the forest has already
for name, x, y, z, turn, size in LIST['things'] + [[w, 0, 0, 0, 0, 1] for w in WATER]:
    if name not in meshes: raise RuntimeError('there is no ' + name)
    for part in (name, name + 'Glass', *(m for m in meshes if m.startswith(name + '_'))):
        if part not in meshes: continue
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * 100, z * 100, y * 100), unreal.Rotator(roll=0, pitch=0, yaw=turn)); a.set_actor_scale3d(unreal.Vector(size, size, size)); a.set_actor_label(part); a.set_folder_path('Stops'); a.tags = ['RideStop']; c = a.static_mesh_component; c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_static_mesh(meshes[part]); at = meshes[part].get_material_index('Stone') if DRY or MAP == 'World' and x < -5800 and z > -600 else -1; c.set_material(at, dry) if at >= 0 else None
for x, y, z, power, far, warm in LIST['lamps']:  # small warm lights; they throw no shadows, and far away they are not worked out at all
    a = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x * 100, z * 100, y * 100)); a.set_actor_label('StopLamp'); a.set_folder_path('Stops/Lamps'); a.tags = ['RideStop']; c = a.point_light_component; c.set_mobility(unreal.ComponentMobility.MOVABLE)
    for k, v in dict(intensity_units=unreal.LightUnits.CANDELAS, intensity=150. * power, attenuation_radius=far * 100, use_temperature=True, temperature=2900. if warm else 5200., cast_shadows=False, source_radius=9., max_draw_distance=16000., max_distance_fade_range=4000., volumetric_scattering_intensity=.6).items(): c.set_editor_property(k, v)
have = {a.get_actor_label(): a for a in actors.get_all_level_actors()}; V = lambda k: [unreal.Vector(*v) for v in LIST[k]]
have['Forest'].set_editor_property('clearings', V('clear')); have['Forest'].set_editor_property('views', V('views')); have['Forest'].set_editor_property('air', [unreal.Vector4(*v) for v in LIST['air']])
if sys.argv[2:] == ['land']:
    land = have['Land']; land.set_editor_property('patch', True)
    for point in LIST['points']: land.set_editor_property('around_point', point); land.set_editor_property('reach', 130.); land.bake()
levels.save_current_level(); unreal.log(f"{len(LIST['things'])} things stand at the stops of {MAP}")
