"""Inside Unreal: brings in what the hands hold and what stands in the shops (make_store.py), and the bare arms (make_people.py), as /Game/Store/SM_<thing> and /Game/People/SK_arms, with their materials. Part of unreal_all.py; or alone, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_store.py\""""
import importlib, json, os, sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'Store'); INTO = '/Game/Store'; INFO = json.load(open(os.path.join(FOLDER, 'store.json'))); SKINS = INFO['skins']; WHITE, FLAT = f'{TEXS}/T_White_C', f'{TEXS}/T_Flat_M'
pictures(FOLDER, INTO + '/Pictures', sorted({k[j] for k in SKINS.values() for j in ('map', 'more') if j in k})); T['T_Macro'] = unreal.load_asset(f'{TEXS}/T_Macro')
flat = dict(used_with_nanite=False); clear = dict(flat, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, two_sided=True)
# ---- plain things: paper, metal, skin of a banana. More: normal x and y, roughness, metal
m = Mat('M_StoreThing', two_sided=True, **flat); m.map('Map', WHITE); m.map('More', FLAT); m.colour('Colour', (1, 1, 1, 1)); [m.number(*v) for v in (('Rough0', .6), ('Metal0', 0), ('Own', 0), ('Bump', 1))]
m.sums('Color = Map.xyz * Colour; Normal = lerp(float3(0, 0, 1), S.Slant(More, 1.0), Own * Bump); Rough = saturate(Rough0 * lerp(1.0, More.z, Own)); Metal = Metal0 * lerp(1.0, More.w, Own);'); thing = m.m
m = Mat('M_StoreCut', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED, **flat); m.map('Map', WHITE); m.map('More', FLAT); m.colour('Colour', (1, 1, 1, 1)); [m.number(*v) for v in (('Rough0', .6), ('Metal0', 0), ('Own', 0))]; m.sums('Color = Map.xyz * Colour; Rough = saturate(Rough0 * lerp(1.0, More.z, Own)); Metal = Metal0 * lerp(1.0, More.w, Own); Hole = Map.w;', dict(Hole=F1), dict(Hole=P.MP_OPACITY_MASK)); hole = m.m
# ---- brown glass: what is behind it comes through brown, a sharp mirror at a glancing angle; cold ones out of the cooler are misted over with drops (Cold 0 to 1)
m = Mat('M_Bottle', **clear); m.away(); m.number('Cold', 0); at = m.uv(.35, .22); m.picture('Drops', 'T_Macro', at); m.sums('float Bead = smoothstep(0.62, 0.78, Drops.w * 0.6 + Drops.y * 0.4) * Cold; Color = lerp(float3(0.030, 0.0085, 0.0015), float3(0.35, 0.36, 0.37), Bead * 0.35); Rough = lerp(0.035, 0.30, saturate(Cold * 0.35 + Bead)); Spec = 0.6; float F = Away * Away; See = saturate(0.42 + 0.50 * F * F + 0.35 * Bead + 0.12 * Cold);', dict(See=F1), dict(See=P.MP_OPACITY, Shade=None)); bottle = m.m
m = Mat('M_BottleFar', **flat); m.sums('Color = float3(0.050, 0.014, 0.003); Rough = 0.09; Spec = 0.6;'); far = m.m
# ---- the beer in it: only what lies under the plane the game works out (Foot/Habits, Glass::Plane) is there; seen from above through the neck its back shows as the surface, with foam
m = Mat('M_Beer', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED, **flat); m.give('Place', m.node('LocalPosition')); m.give('Face', m.node('TwoSidedSign')); m.colour('Plane', (0, 0, 1, 1)); m.number('Level', 15.); m.number('Foam', 0); m.sums('float D = dot(Place, Plane) - Level; Hole = step(D, 0.0); float Top = Face < 0.0 ? 1.0 : 0.0; float Froth = saturate(max(Top * (0.25 + 0.75 * Foam), smoothstep(-1.2 * Foam - 0.05, 0.0, D) * Foam)); Color = lerp(float3(0.30, 0.095, 0.010), float3(0.80, 0.68, 0.46), Froth); Rough = lerp(0.03, 0.75, Froth); Glow = Color * 0.05 * (1.0 - Froth);', dict(Hole=F1, Glow=F3), dict(Hole=P.MP_OPACITY_MASK, Glow=P.MP_EMISSIVE_COLOR)); beer = m.m
# ---- fire: the ring that eats the paper, and a flame that leans and flickers. Both as bright as they are, so the picture's own exposure decides
m = Mat('M_Ember', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED, **flat); m.map('Map', WHITE); m.number('Ember', 0); m.give('Now', m.node('Time')); m.sums('Color = Map.xyz * 0.15; Hole = Map.w + 0.25; Rough = 1.0; float Live = 0.8 + 0.2 * sin(Now * 9.0 + Map.x * 30.0); Glow = Map.xyz * float3(1.0, 0.22, 0.035) * (120.0 + 2600.0 * Ember * Ember) * Ember * Live;', dict(Hole=F1, Glow=F3), dict(Hole=P.MP_OPACITY_MASK, Glow=P.MP_EMISSIVE_COLOR)); ember = m.m
m = Mat('M_Flame', two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, **flat); m.give('At', m.node('TextureCoordinate')); m.give('Now', m.node('Time')); m.number('Flame', 1); m.sums('float H = 1.0 - At.y; float Lean = (sin(Now * 7.3) * 0.05 + sin(Now * 17.0 + H * 6.0) * 0.035) * H * H; float X = (At.x - 0.5 - Lean) * 2.0; float Wide = 0.42 * pow(saturate(H * 5.0 + 0.12), 0.6) * pow(saturate(1.0 - H / max(0.05, Flame * (0.92 + 0.08 * sin(Now * 13.0)))), 0.75); float In = saturate((Wide - abs(X)) / max(0.02, Wide * 0.7)); float3 Hot = lerp(float3(0.10, 0.22, 1.0) * 0.5, lerp(float3(1.0, 0.42, 0.08), float3(1.0, 0.78, 0.38), In), smoothstep(0.02, 0.28, H)); Glow = Hot * In * In * 3800.0 * step(0.02, Flame); Color = 0.0;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR, Color=None, Normal=None, Rough=None, Spec=None, Shade=None, Metal=None)); flame = m.m
# ---- smoke: soft clouds that always face the eye; each knows how thick it is (its first number) and which part of the noise it shows (the second)
m = Mat('M_Smoke', **{**clear, 'translucency_lighting_mode': unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL}); m.give('At', m.node('TextureCoordinate')); m.give('Thick', m.node('PerInstanceCustomData', data_index=0, const_default_value=.5)); m.give('Pick', m.node('PerInstanceCustomData', data_index=1, const_default_value=0)); at = m.node('Multiply'); m.link(m.node('TextureCoordinate'), at, 'A'); m.link(m.node('Constant', r=.35), at, 'B'); e = m.node('Add'); m.link(at, e, 'A'); m.link(m.node('PerInstanceCustomData', data_index=1, const_default_value=0), e, 'B'); m.picture('Noise', 'T_Macro', e)
m.sums('float2 Q = (At - 0.5) * 2.0; float R = length(Q); float Soft = saturate(1.0 - R); Color = float3(0.62, 0.64, 0.68); Rough = 1.0; Spec = 0.0; See = saturate(Soft * Soft * (0.45 + 1.1 * Noise.x) * Thick);', dict(See=F1), dict(See=P.MP_OPACITY, Shade=None, Normal=None)); smoke = m.m
KIND = dict(Scan=thing, Cut=hole, Glass=bottle, Far=far, Beer=beer, Glow=ember, Flame=flame); made = {}
for n, k in SKINS.items():
    kind = k.get('kind')
    if kind in ('Glass', 'Far', 'Beer', 'Flame'): made[n] = KIND[kind]; continue
    maps = {j: T[k[i]] for j, i in (('Map', 'map'), ('More', 'more')) if i in k and not (kind == 'Glow' and j == 'More')}; made[n] = instance('MI_Store_' + n, KIND.get(kind, thing), INTO + '/Materials', {} if kind == 'Glow' else dict(Rough0=k.get('rough', .6), Metal0=k.get('metal', 0), Own=1. if 'more' in k else 0.), {} if kind == 'Glow' else dict(Colour=(1, 1, 1) if 'map' in k and not n.startswith('S_') else tuple(k.get('colour', (1, 1, 1))[:3])), maps)
for x in INFO['things']:
    mesh = unreal.RideEditor.import_parts(os.path.join(FOLDER, f"SM_{x['name']}.rmesh"), f"{INTO}/SM_{x['name']}", False)
    for s in x['slots']: mesh.set_material(mesh.get_material_index(s), made[s])
    assets.save_loaded_asset(mesh)

# ---- the bare arms: skin that light goes a little way into
PEOPLE = os.path.join(ROOT, 'unreal', 'Import', 'PeopleParts'); who = '/Game/People'
for b in json.load(open(os.path.join(PEOPLE, 'people.json'))):
    n = b['name']; src = os.path.join(PEOPLE, n); pictures(src, who + '/Pictures', sorted({k[j] for k in b['materials'] for j in 'CN' if k[j]})); path = f'{who}/SK_{n}'
    m = Mat('M_Skin', two_sided=False, used_with_skeletal_mesh=True, shading_model=unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE, **flat); m.map('Map', WHITE); m.map('Slopes', FLAT); m.colour('Tone', (.80, .72, .66, 1)); m.number('Rough0', .46); m.sums('Color = Map.xyz * Tone; Normal = normalize(float3(Slopes.x * 2 - 1, 1 - Slopes.y * 2, max(Slopes.z * 2 - 1, 0.05))); Rough = Rough0; Spec = 0.42; Shade = 1.0;'); skin = m.m
    t = unreal.AssetImportTask(); [t.set_editor_property(k, v) for k, v in dict(filename=os.path.join(src, f'SK_{n}.glb'), destination_path=who, automated=True, replace_existing=True, save=True).items()]; tools.import_asset_tasks([t]); got = [unreal.load_asset(str(p)) for p in t.get_editor_property('imported_object_paths')]; body = next((a for a in got if isinstance(a, unreal.SkeletalMesh)), None)
    if not body: unreal.log_warning(f'{n} came in without a skeleton: import SK_{n}.glb by hand into {who} as a Skeletal Mesh, and run this again'); continue
    if body.get_path_name().split('.')[0] != path and not assets.does_asset_exist(path): assets.rename_asset(body.get_path_name().split('.')[0], path); body = unreal.load_asset(path)
    slots = body.get_editor_property('materials')
    for i, s in enumerate(slots): k = b['materials'][min(i, len(b['materials']) - 1)]; s.set_editor_property('material_interface', instance(f'MI_{n}_{i}', skin, who + '/Materials', {}, {}, {j: T[k[c]] for j, c in (('Map', 'C'), ('Slopes', 'N')) if k[c]})); slots[i] = s
    body.set_editor_property('materials', slots); assets.save_loaded_asset(body)
unreal.log('made the store and the arms')
