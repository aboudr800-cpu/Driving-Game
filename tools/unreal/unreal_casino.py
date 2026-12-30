"""Puts the casino into the highway's level: its materials, its house with everything in it, and its lamps. After casino_surfaces.py, casino_pictures.mjs, casino_parts.py write, unreal_materials.py, unreal_cars.py and unreal_scene.py ... highway, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_casino.py" [parts]        parts: only the meshes and materials, without the level
The dealers, the cards and the chips are put there by the game (Game/RideCasino). What stands where comes from casino_parts.json, the place on the map from Data/casino.json."""
import importlib, json, math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'Casino'); PLACE = '/Game/World/Casino'; INFO = json.load(open(os.path.join(FOLDER, 'casino_parts.json'))); LOOKS = INFO['looks']; actors, levels = (unreal.get_editor_subsystem(k) for k in (unreal.EditorActorSubsystem, unreal.LevelEditorSubsystem))
LEVEL = 36.  # candela for a square metre of a glow of 1, and with it every lamp: the one number to turn if the room is too dark or too bright beside the evening outside
def newer(asset, file): a = os.path.join(ROOT, 'unreal', 'Content', *asset.split('/')[2:]) + '.uasset'; return os.path.exists(a) and os.path.getmtime(a) > os.path.getmtime(file)
names = sorted(f[:-4] for f in os.listdir(FOLDER) if f.startswith('T_Ca') and f.endswith('.png')); fresh = [n for n in names if not newer(f'{PLACE}/Pictures/{n}', os.path.join(FOLDER, n + '.png'))]; pictures(FOLDER, PLACE + '/Pictures', fresh); T.update({n: unreal.load_asset(f'{PLACE}/Pictures/{n}') for n in names}); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Macro',)})

def tiled(m, name): # the mesh's own metres, so many times for each picture
    a = m.node('TextureCoordinate'); b = m.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(1, 1, 0, 0)); k = m.node('ComponentMask', r=True, g=True, b=False, a=False); m.link(b, k); q = m.node('Multiply'); m.link(a, q, 'A'); m.link(k, q, 'B'); return q
def surface(name, code='', **props):
    m = Mat(name, **props); m.map('Map', f'{TEXS}/T_White_C', tiled(m, 'TileC')); m.map('More', f'{TEXS}/T_Rock_M', tiled(m, 'TileM')); m.picture('Macro', 'T_Macro', m.world('rg', 1.9)); m.colour('Colour', (1, 1, 1, 1)); [m.number(*v) for v in (('Rough0', .5), ('Metal0', 0), ('Bump', 0), ('Own', 0), ('Damp', 0), ('Shine', 0), ('Sheen', 0), ('Handled', .1))]; m.wet(); m.away(); more = {}
    base = f'Color = Map.xyz * Colour; Normal = S.Slant(More, Bump); Rough = saturate(lerp(Rough0, More.z * Rough0 * 2.0, Own) + (Macro.y - 0.5) * 0.5 * Handled); Shade = lerp(1.0, More.w, step(0.001, Bump)); Color = saturate(Color * (1.0 + Sheen * 1.1 * Away * Away) + Sheen * 0.03 * Away); Metal = Metal0; S.Soak(Wet * Damp, 0.12, 0.7, Color, Rough, Normal, Spec); Glow = Map.xyz * Colour * Shine * {LEVEL};'  # polished things are never equally polished everywhere; a cloth is lighter where one sees along it
    out, to = dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)
    if code: out['Through'] = F3; to['Through'] = P.MP_SUBSURFACE_COLOR
    m.sums(base + code, out, to); return m.m
plain = surface('M_Casino'); leaf = surface('M_CasinoLeaf', ' Color *= 0.75 + 0.5 * Macro.x; Through = Color * 0.6;', two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
def printed(name, tex, where, rough, shine=0): # a card or a chip: which one it is comes with every single one of them
    m = Mat(name, used_with_nanite=False); c = m.node('Custom', description='which', output_type=F2, code='float I = floor(N + 0.5); ' + where); l = []
    for n in ('Uv', 'N'): i = unreal.CustomInput(); i.set_editor_property('input_name', n); l.append(i)
    c.set_editor_property('inputs', l); m.link(m.node('TextureCoordinate'), c, 'Uv'); m.link(m.node('PerInstanceCustomData', data_index=0, const_default_value=0), c, 'N'); m.picture('Print', tex, c); m.away(); m.sums(f'Color = Print.xyz; Rough = {rough}; Spec = 0.5; Glow = Print.xyz * {shine * LEVEL};', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)) if shine else m.sums(f'Color = Print.xyz; Rough = {rough}; Spec = 0.5;'); return m.m
own = dict(CardFace=printed('M_CasinoCardFace', 'T_CaArt_cards_C', 'return (float2(fmod(I, 9.0), floor(I / 9.0)) + Uv) / float2(9.0, 6.0);', .34), CardBack=printed('M_CasinoCardBack', 'T_CaArt_cards_C', 'I = 52.0 + 0.0 * N; return (float2(fmod(I, 9.0), floor(I / 9.0)) + Uv) / float2(9.0, 6.0);', .34), ChipFace=printed('M_CasinoChipFace', 'T_CaArt_chips_C', 'return float2((fmod(I, 5.0) + Uv.x) / 5.0, (floor(I / 5.0) + Uv.y) * 512.0 / 1344.0);', .44), ChipRing=printed('M_CasinoChipRing', 'T_CaArt_chips_C', 'return float2(Uv.x, (1024.0 + 32.0 * (I + Uv.y)) / 1344.0);', .46),
    Reels=printed('M_CasinoReels', 'T_CaArt_slot_reels_C', 'float K = floor(N / 22.0); return float2((K + Uv.x) / 3.0, (N - 22.0 * K + 0.5) / 22.0 + Uv.y - 1.0);', .35, .55), Tile=printed('M_CasinoTile', 'T_CaArt_tiles_C', 'return (float2(fmod(I, 8.0), floor(I / 8.0)) + Uv) / float2(8.0, 12.0);', .4, 3.))  # N: which reel and which place of its strip is on the line
WET = ('Stone', 'Granite')
def look(n, q):
    if n in own: return own[n]
    if q['glass']: return instance('MI_Casino_' + n, unreal.load_asset(f'{MATS}/M_CarGlass'), PLACE + '/Materials', dict(Tint=.02), dict(Colour=(.06, .065, .062)))
    maps = {}; one = (1., 1.); tile = (1 / q['size'][0], 1 / q['size'][1])
    if q['art']: maps['Map'] = T[f"T_CaArt_{q['art']}_C"]
    elif q['picture']: maps['Map'] = T[f"T_Ca{q['surf']}_C"]
    if q['surf']: maps['More'] = T[f"T_Ca{q['surf']}_M"]
    metal = q['metal']; return instance('MI_Casino_' + n, leaf if q['leaf'] else plain, PLACE + '/Materials', dict(Rough0=q['rough'], Metal0=metal, Bump=q['bump'] if q['surf'] else 0, Own=1 if q['own'] else 0, Damp=1 if n in WET else 0, Shine=q['glow'], Sheen=q['sheen'], Handled=.25 if metal else .12), dict(Colour=q['color'], TileC=(*(one if q['art'] else tile), 0), TileM=(*tile, 0)), maps)
skins = {n: look(n, q) for n, q in LOOKS.items() if any(n in x['slots'] for x in INFO['models'])}; SMALL = ('SM_CaOneCard', 'SM_CaOneChip', 'SM_CaBall', 'SM_CaButton', 'SM_CaOneReel', 'SM_CaOneTile', 'SM_CaOneDie', 'SM_CaOnOff', 'SM_CaTray'); meshes = {}
for x in INFO['models']:
    path, file = f"{PLACE}/{x['file']}", os.path.join(FOLDER, x['file'] + '.rmesh'); solid = 'Pane' not in x['slots'] and x['file'] not in SMALL; mesh = unreal.load_asset(path) if newer(path, file) else unreal.RideEditor.import_parts(file, path, False, solid); dress(mesh, skins, x['slots']); assets.save_loaded_asset(mesh); meshes[x['file'][5:]] = mesh
if 'parts' in sys.argv[1:]: unreal.log(f'{len(meshes)} parts of the casino are ready')
else:
    levels.load_level('/Game/Maps/Highway'); AT = json.load(open(os.path.join(ROOT, 'unreal', 'Data', 'casino.json'))); [actors.destroy_actor(a) for a in actors.get_all_level_actors() if 'RideCasino' in [str(t) for t in a.tags]]
    def world(x, y, z): c, s = math.cos(AT['yaw']), math.sin(AT['yaw']); return AT['x'] + x * c + z * s, AT['y'] + y, AT['z'] - x * s + z * c  # as Net/House has it
    def put(kind, x, y, z): X, Y, Z = world(x, y, z); return unreal.Vector(X * 100, Z * 100, Y * 100)
    for name, x, y, z, turn, tag in INFO['things']:
        a_ = AT['yaw'] + turn; a = actors.spawn_actor_from_class(unreal.StaticMeshActor, put(name, x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=math.degrees(math.atan2(-math.cos(a_), -math.sin(a_))))); a.set_actor_label('Casino' + name); a.set_folder_path('Casino'); a.tags = ['RideCasino'] + ([tag] if tag else []); c = a.static_mesh_component; c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_static_mesh(meshes[name])  # what is solid is in highway.ride and casino.txt
        if tag: c.set_mobility(unreal.ComponentMobility.MOVABLE)  # the doors and the wheel, which the game moves
    KIND = dict(spot=(unreal.SpotLight, unreal.SpotLightComponent), point=(unreal.PointLight, unreal.PointLightComponent), area=(unreal.RectLight, unreal.RectLightComponent))
    for q in INFO['lamps']:
        x, y, z = q['at']; way = (0, 0, 0)
        if q['aim']: p, t = world(x, y, z), world(*q['aim']); d = [b - a for a, b in zip(p, t)]; l = math.hypot(*d); way = (math.degrees(math.asin(d[1] / l)), math.degrees(math.atan2(d[2], d[0])) if math.hypot(d[0], d[2]) > 1e-6 else math.degrees(math.atan2(math.sin(-AT['yaw']), math.cos(-AT['yaw']))))
        a = actors.spawn_actor_from_class(KIND[q['kind']][0], put('', x, y, z), unreal.Rotator(roll=0, pitch=way[0], yaw=way[1])); a.set_actor_label('CasinoLamp'); a.set_folder_path('Casino/Lamps'); a.tags = ['RideCasino']; c = a.get_component_by_class(KIND[q['kind']][1]); c.set_mobility(unreal.ComponentMobility.MOVABLE)
        s = dict(intensity_units=unreal.LightUnits.CANDELAS, intensity=q['power'] * LEVEL / (math.pi if q['kind'] == 'area' else 4 * math.pi), attenuation_radius=q['far'] * 100, light_color=unreal.Color(r=255, g=int(255 * q['color'][1] ** (1 / 2.2)), b=int(255 * q['color'][2] ** (1 / 2.2))), cast_shadows=q['shadow'], max_draw_distance=26000. if q['out'] else 6500., max_distance_fade_range=5000. if q['out'] else 1500., volumetric_scattering_intensity=.4 if q['out'] else .1)
        if q['kind'] == 'spot': s |= dict(outer_cone_angle=q['cone'] / 2, inner_cone_angle=q['cone'] / 6, source_radius=q['size'] * 100)
        elif q['kind'] == 'point': s |= dict(source_radius=q['size'] * 100)
        else: s |= dict(source_width=(q['long'] or q['size']) * 100 if q['long'] else q['size'] * 100, source_height=q['size'] * 100, barn_door_angle=88., barn_door_length=1.)
        for n, v in s.items(): c.set_editor_property(n, v)
    levels.save_current_level(); unreal.log(f"the casino: {len(INFO['things'])} things, {len(INFO['lamps'])} lamps")
