"""Builds the cars inside Unreal from what car_parts.py made: their meshes, pictures, and materials of paint, glass, lamps, rubber and the rest. Run unreal_materials.py first (once), then in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_cars.py" gt2rs          (or several, or nothing for all nine)
A RideCar finds its car in /Game/Cars/<id> by its CarId."""
import glob, importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'CarParts'); WHITE, FLAT = f'{TEXS}/T_White_C', f'{TEXS}/T_Flat_M'; T['T_Macro'] = unreal.load_asset(f'{TEXS}/T_Macro')
PAINT = dict(gt2rs=(.0033, .0037, .0040))  # as in the target pictures: so dark that only what it mirrors draws the car. The others wear their first paint

# ---- the materials all cars share
def basis(name, normals=True, **props):
    m = Mat(name, **props); m.give('Place', m.node('LocalPosition')); m.colour('Colour', (.5, .5, .5, 1)); m.map('Map', WHITE)
    if normals: m.map('Slopes', FLAT)
    m.number('Bumps', 0); m.number('Metal0', 0); m.number('Rough0', .5); m.number('Dirt', .22); at = m.node('ComponentMask', r=True, g=True, b=False, a=False); m.link(m.ins[0][1], at); half = m.node('Constant2Vector', r=.0035, g=.0035); by = m.node('Multiply'); m.link(at, by, 'A'); m.link(half, by, 'B'); m.picture('Noise', 'T_Macro', by); m.wet(); return m
LEVEL = 'float Low = Place.z * 0.01; float3 Base = Map.xyz * Colour; Normal = normalize(lerp(float3(0, 0, 1), float3(Slopes.x * 2 - 1, 1 - Slopes.y * 2, max(Slopes.z * 2 - 1, 0.05)), Bumps));\n'  # their normal maps count upwards, Unreal's down
part = 'Color = S.CarPart(Base, Metal0, Rough0, Coat0, Low, Dirt, Noise, Wet, Metal, Rough, Coat, CoatRough);'; NO_COAT = 'float Coat; float CoatRough; ' + part.replace('Coat0', '0')  # where they are no outputs, they still have to be somewhere
coat = basis('M_CarCoat', two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_CLEAR_COAT); coat.number('Coat0', 1); coat.sums(LEVEL + part, dict(Coat=F1, CoatRough=F1)); unreal.RideEditor.varnish(coat.m, coat.block, 'Coat', 'CoatRough'); coat.done()
plain = basis('M_CarPart', two_sided=True); plain.sums(LEVEL + NO_COAT)
cut = basis('M_CarCut', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED); cut.sums(LEVEL + NO_COAT + ' Hole = Map.w;', dict(Hole=F1), dict(Hole=P.MP_OPACITY_MASK))
tyre = basis('M_CarTyre', two_sided=True); tyre.sums(LEVEL + 'Color = S.Tyre(Base, Noise, Wet, Rough);')
lamp = basis('M_CarLamp', normals=False, two_sided=True)
for n, k in (('Brake', 0), ('Lights', 1), ('Red', 2), ('Blue', 3)): lamp.give(n, lamp.node('ScalarParameter', parameter_name=n, default_value=0, use_custom_primitive_data=True, primitive_data_index=k))
for n in ('OnBrake', 'OnLights', 'OnRed', 'OnBlue'): lamp.number(n, 0)
lamp.colour('Shine', (1, 1, 1, 1)); lamp.sums('Color = Map.xyz * Colour * 0.6; Rough = 0.12; Glow = Map.xyz * Shine * (OnBrake * Brake + OnLights * Lights + OnRed * Red + OnBlue * Blue);', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR))
glass = basis('M_CarGlass', normals=False, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, used_with_nanite=False); glass.number('Tint', .4); glass.away()
glass.sums('float Low = Place.z * 0.01; Color = Map.xyz * Colour * 0.4; Rough = 0.02; Spec = 0.5; See = S.Pane(Tint * Map.w, 1.0 - saturate(Away), Low, Dirt, Noise);', dict(See=F1), dict(See=P.MP_OPACITY, Shade=None))
led = Mat('M_PoliceLed', two_sided=True, used_with_nanite=False); led.give('At', led.node('TextureCoordinate')); [led.give(n, led.node('PerInstanceCustomData', data_index=k, const_default_value=0)) for k, n in enumerate(('R0', 'G0', 'B0'))]  # one module of a police car's light bar: six lenses, dark chrome with a hint of glass while it is off
led.sums('float2 Q = frac(At * float2(3.0, 2.0)) - 0.5; float D = length(Q * float2(1.0, 1.05)); float Dot = 1.0 - smoothstep(0.34, 0.44, D); Color = lerp(float3(0.012, 0.012, 0.014), float3(0.20, 0.21, 0.22), Dot * (0.4 + 0.6 * smoothstep(0.30, 0.0, D))); Metal = 0.5; Rough = 0.12; Glow = float3(R0, G0, B0) * (9000.0 + 70000.0 * Dot);', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR))
MASTER = dict(Coat=coat, Part=plain, Cut=cut, Glass=glass, Lamp=lamp)

# ---- one car
def car(cid):
    src = os.path.join(FOLDER, cid); info = json.load(open(os.path.join(src, 'parts.json'))); into = f'/Game/Cars/{cid}'; pictures(src, into + '/Pictures', sorted({m[k] for m in info['materials'] for k in ('map', 'normal') if m[k]})); made = {}
    for m in info['materials']:  # the role in an instance's name tells RideCar what the garage may change
        colour = PAINT.get(cid, m['colour']) if m['role'] == 'paint' and not m['map'] else m['colour']; rubber = m['role'] == 'tyre' and m['kind'] in ('Part', 'Coat'); numbers = dict(Metal0=m['metal'], Rough0=m['rough'], Dirt=.05 if m['role'] in ('interior', 'screen') else .22, Bumps=1. if m['normal'] else 0.); colours = dict(Colour=colour)
        if m['kind'] == 'Coat' and not rubber: numbers['Coat0'] = m['coat'] or 1.
        if m['kind'] == 'Glass': numbers['Tint'] = min(m['opacity'], .16) if m['role'] == 'glass' else m['opacity']; [numbers.pop(k) for k in ('Bumps',)]
        if m['kind'] == 'Lamp': numbers.update(OnLights=dict(headlight=40000., taillight=1200., brakelight=900.).get(m['lamp'], 0.), OnBrake=9000. if m['lamp'] in ('taillight', 'brakelight') else 0., OnRed=30000. if m['lamp'] == 'copred' else 0., OnBlue=30000. if m['lamp'] == 'copblue' else 0.); numbers.pop('Bumps'); colours['Shine'] = (1., .94, .86) if m['lamp'] == 'headlight' else (.018, .10, 1.) if m['lamp'] == 'copblue' else (1., .025, .012)
        maps = {k: T[m[j]] for k, j in (('Map', 'map'), ('Slopes', 'normal')) if m[j] and not (k == 'Slopes' and m['kind'] in ('Glass', 'Lamp'))}; made[m['slot']] = instance(f"MI_{cid}_{m['role']}__{m['slot']}", (tyre if rubber else MASTER[m['kind']]).m, into + '/Materials', numbers, colours, maps)
    for p in info['parts']:
        mesh = unreal.RideEditor.import_parts(os.path.join(src, f"SM_{cid}_{p['name']}.rmesh"), f"{into}/SM_{cid}_{p['name']}", False)
        for s in p['slots']: mesh.set_material(mesh.get_material_index(s), made[s])
        if p['name'] == 'body':
            for name, at in (('LampL', info['lamps']['L']), ('LampR', info['lamps']['R']), ('Steering', info['steering']['at']), ('SteeringAxis', info['steering']['axis'])):
                k = unreal.new_object(unreal.StaticMeshSocket, mesh); k.set_editor_property('socket_name', name); k.set_editor_property('relative_location', unreal.Vector(*(v * 100 for v in at))); mesh.add_socket(k)
        assets.save_loaded_asset(mesh)
    unreal.log(f"made {info['name']}")
for cid in sys.argv[1:] or sorted(os.path.basename(os.path.dirname(p)) for p in glob.glob(FOLDER + '/*/parts.json')): car(cid)
