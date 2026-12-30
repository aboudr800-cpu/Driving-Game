"""Brings in the vehicles that drive on the roads, with a material that knows each one's paint, brake lights, signals and headlights (World/RideTraffic tells it). After city_parts.py, traffic_parts.py and unreal_city.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_traffic.py" [materials]"""
import importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'City'); PLACE = '/Game/World/City'; CARS = json.load(open(os.path.join(FOLDER, 'cars.json'))); LETTERS = CARS['letters']
names = [f'T_Car{k}_C' for k in CARS['pictures']]; todo = [n for n in names if not assets.does_asset_exist(f'{PLACE}/Pictures/{n}')]; T.update({n: unreal.load_asset(f'{PLACE}/Pictures/{n}') for n in names if n not in todo}); pictures(FOLDER, PLACE + '/Pictures', todo) if todo else None; T['T_Macro'] = unreal.load_asset(f'{TEXS}/T_Macro')

# Each one's numbers, as RideTraffic hands them over: paint (3), brake light, signal (-1 left, 1 right, 2 both), a number of its own. In a picture's alpha 1 is paint, 0 glass and a half neither.
def car(name, letters):
    m = Mat(name, **(dict(blend_mode=unreal.BlendMode.BLEND_MASKED) if letters else {})); m.map('Map', f'{PLACE}/Pictures/T_Car8_C', m.uv(1)); m.picture('Macro', 'T_Macro', m.world('rg', 1.9)); m.number('Lamp', 0); m.number('Own', 0); m.wet(); m.give('Lamps', m.node('CollectionParameter', collection=MPC, parameter_name='Lamps')); m.give('Place', m.node('LocalPosition')); m.give('Seconds', m.node('Time')); m.give('Eye', m.node('CameraVectorWS')); m.give('Face', m.node('VertexNormalWS'))
    for k, n in enumerate(('PaintR', 'PaintG', 'PaintB', 'Brake', 'Signal', 'Who')): m.give(n, m.node('PerInstanceCustomData', data_index=k, const_default_value=(.4, .4, .42, 0, 0, .5)[k]))
    m.sums(('Mask = Map.w - 0.5; ' if letters else '') + f'''float IsPaint = {0 if letters else 1} * smoothstep(0.6, 0.95, Map.w) * (1.0 - Lamp); float Glass = {0 if letters else 1} * max(Lamp, 1.0 - smoothstep(0.1, 0.4, Map.w)); float3 At = Place * 0.01;
float Dust = 0.08 + 0.20 * frac(Who * 17.3) * Macro.y; Color = Map.xyz * lerp(float3(1, 1, 1), float3(PaintR, PaintG, PaintB) * 1.15, IsPaint); Color = lerp(Color, float3(0.16, 0.13, 0.10), Dust * (1.0 - 0.8 * Glass)); Rough = lerp(lerp(0.72, 0.18 + 0.35 * Dust, IsPaint), 0.07, Glass); Rough = lerp(Rough, 0.12, Wet * 0.6); Spec = lerp(0.5, 0.65, max(IsPaint, Glass)); Metal = 0.0;
float Top = max(Map.x, max(Map.y, Map.z)); float Sat = (Top - min(Map.x, min(Map.y, Map.z))) / max(Top, 0.02); float Warm = Map.y / max(Map.x, 0.02); float Red = smoothstep(0.45, 0.7, Sat) * step(Map.z, Map.x) * smoothstep(0.02, 0.15, Top);
float Amber = Lamp * Red * smoothstep(0.1, 0.2, Warm); float Tail = Lamp * Red * (1.0 - smoothstep(0.1, 0.2, Warm)) * step(At.x, -0.8) + Own * (1.0 - Lamp) * step(0.3, At.z) * step(At.x, -0.8) * smoothstep(0.12, 0.4, Map.x - max(Map.y, Map.z)) * (1.0 - IsPaint); float White = Lamp * step(0.8, At.x) * step(At.z, 1.35) * (1.0 - smoothstep(0.3, 0.55, Sat)) * smoothstep(0.05, 0.3, Top);
float Blink = step(frac(Seconds * 1.45 + Who), 0.5); float Mine = Signal > 1.5 ? 1.0 : step(0.01, Signal * At.y); float Toward = pow(saturate(dot(normalize(Face), normalize(Eye))), 3.0);
Glow = Tail * (float3(1.0, 0.03, 0.015) * (110.0 + 900.0 * Brake) + float3(1.0, 0.16, 0.01) * 700.0 * Blink * Mine * step(0.35, abs(At.y)) * step(Amber, 0.01)) + Amber * float3(1.0, 0.3, 0.015) * (12.0 + 900.0 * Blink * Mine) + White * float3(1.0, 0.92, 0.80) * (120.0 + 2600.0 * Toward); Glow *= Lamps * {0 if letters else 1};''', dict(Glow=F3, **(dict(Mask=F1) if letters else {})), dict(Glow=P.MP_EMISSIVE_COLOR, **(dict(Mask=P.MP_OPACITY_MASK) if letters else {}))); return m.m
body, letters = car('M_TrafficCar', False), car('M_TrafficLetters', True); skins = {f'Car{k}': instance(f'MI_Drive{k}', letters if k == LETTERS else body, PLACE + '/Materials', dict(Lamp=1 if k < 2 else 0, Own=1 if k > LETTERS else 0), maps=dict(Map=T[f'T_Car{k}_C'])) for k in CARS['pictures']}
if sys.argv[1:] == ['materials']: unreal.log('materials made'); raise SystemExit
for x in CARS['moving']:
    f, path = x['file'], f"{PLACE}/{x['file']}"; a = os.path.join(ROOT, 'unreal', 'Content', *path.split('/')[2:]) + '.uasset'; file = os.path.join(FOLDER, f + '.rmesh')
    mesh = unreal.load_asset(path) if os.path.exists(a) and os.path.getmtime(a) > os.path.getmtime(file) else unreal.RideEditor.import_parts(file, path, False, True); lost = [s for s in x['slots'] if mesh.get_material(mesh.get_material_index(s)) != skins[s]]
    for s in lost: mesh.set_material(mesh.get_material_index(s), skins[s])
    if lost: assets.save_loaded_asset(mesh)
now = {x['file'] for x in CARS['moving']}  # axles a vehicle no longer has would still be drawn: RideTraffic takes them by number until one is missing
for path in assets.list_assets(PLACE, recursive=False):
    if path.rsplit('/', 1)[1].split('.')[0].startswith('SM_Axle_') and path.rsplit('/', 1)[1].split('.')[0] not in now: assets.delete_asset(path)
unreal.log(f"{len(CARS['moving'])} bodies and axles for the traffic")
