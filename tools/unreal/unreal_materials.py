"""Builds the materials of the road, its lines, the ground and what stands along the road, inside Unreal. Run make_surfaces.py first, then in the editor's Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_materials.py"
It may be run again after RideSurface.ush or the pictures change; the materials are made afresh, their instances and MPC_Ride are kept. The sums themselves are in unreal/Shaders/RideSurface.ush."""
import importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
INFO = json.load(open(os.path.join(PICTURES, 'surfaces.json')))
def mean(name): return 'float3(%s)' % ', '.join(f'{v:.5f}' for v in INFO[name]['mean'])
pictures(PICTURES, TEXS, [f'T_{s}_{k}' for s in ('Asphalt', 'Needles', 'Straw', 'Moss', 'Soil', 'Rock', 'Concrete', 'Stone') for k in 'CM'] + ['T_Macro', 'T_RoadWear', 'T_White_C', 'T_Flat_M'])

if 'Snow' not in [str(w.get_editor_property('parameter_name')) for w in MPC.get_editor_property('scalar_parameters')]:  # how much of the ground is white; Game/RideMood sets it
    w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Snow'); w.set_editor_property('default_value', 0.); MPC.set_editor_property('scalar_parameters', [*MPC.get_editor_property('scalar_parameters'), w]); assets.save_loaded_asset(MPC)
if 'Tubes' not in [str(w.get_editor_property('parameter_name')) for w in MPC.get_editor_property('scalar_parameters')]:  # what the tubes' light, thrown to and fro in a tunnel, leaves on its ceiling: set by RideMood, 0 by day
    w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Tubes'); w.set_editor_property('default_value', 0.); MPC.set_editor_property('scalar_parameters', [*MPC.get_editor_property('scalar_parameters'), w]); assets.save_loaded_asset(MPC)
if 'Rain' not in [str(w.get_editor_property('parameter_name')) for w in MPC.get_editor_property('scalar_parameters')]:  # how hard it rains right now, 0 to 1: rings on the road, drops on the paint of the cars
    w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Rain'); w.set_editor_property('default_value', 0.); MPC.set_editor_property('scalar_parameters', [*MPC.get_editor_property('scalar_parameters'), w]); assets.save_loaded_asset(MPC)
RINGS = '''if (Rain < 0.02) return float2(0, 0); float Dot = max(length(ddx(P)), length(ddy(P))); float Seen = smoothstep(0.012, 0.003, Dot); if (Seen <= 0.0) return float2(0, 0); float2 N = float2(0, 0);
for (int K = 0; K < 3; K++) { float Cell = 0.13 + 0.05 * K; float2 Q = P / Cell + float2(K * 17.3, K * 5.9); float2 I = floor(Q); I -= floor(I / 512.0) * 512.0; float H = frac(sin(dot(I, float2(127.1, 311.7)) + K * 7.0) * 43758.5453); float T = Now * (1.5 + 0.5 * H) + H * 9.0; float J = floor(T); float Age = T - J; J -= floor(J / 97.0) * 97.0; float3 G = frac(sin(float3(dot(I, float2(12.99, 78.23)), dot(I, float2(39.35, 11.14)), dot(I, float2(73.16, 52.24))) + J * 3.71) * 43758.5453);
if (G.z > Rain * 0.75) continue; float2 D = (frac(Q) - 0.28 - 0.44 * G.xy) * Cell; float L = length(D) + 0.00001; float Out = L - Age * 0.055 * (0.6 + 0.6 * H); N += D / L * sin(Out * 900.0) * exp(-Out * Out / 0.00006) * (1.0 - Age) * (1.0 - Age) * smoothstep(0.28 * Cell, 0.2 * Cell, L); }
return N * 0.55 * Seen;'''
def rings(m):  # where each drop falls on standing water a small ring runs out from it
    c = m.node('Custom', description='rings of the rain', output_type=F2, code=RINGS); l = []
    for n in ('P', 'Rain', 'Now'): i = unreal.CustomInput(); i.set_editor_property('input_name', n); l.append(i)
    c.set_editor_property('inputs', l); m.link(m.world('rg', 1), c, 'P'); m.link(m.node('CollectionParameter', collection=MPC, parameter_name='Rain'), c, 'Rain'); m.link(m.node('Time'), c, 'Now'); m.give('Rings', c)
def snow(m): m.give('Snow', m.node('CollectionParameter', collection=MPC, parameter_name='Snow'))

# ---- asphalt and paint
def asphalt(name, paint=None, edge=None, dust=.1, lane=1.85, plain=False):
    m = Mat(name); m.give('Uv', m.uv(1)); m.give('Beside', m.uv(1, pair=1)); m.picture('GrainC', 'T_Asphalt_C', m.uv(2)); m.picture('GrainM', 'T_Asphalt_M', m.uv(2)); m.picture('FarC', 'T_Asphalt_C', m.world('rg', 10.6)); m.picture('Wear', 'T_RoadWear', m.uv(8, 16)); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.wet(); snow(m)
    m.number('Age', .35); m.number('Lane', lane); m.number('Between', 0); m.number('Lanes', 1); at = 'Beside.x' if edge is None else f'{edge:.2f}'
    code = 'float Way = Beside.y; float Own = step(0.01, abs(Way)); float High_ = step(Way, -0.5); float L1 = lerp(Lane, lerp(Way, 3.2, High_), Own); float L2 = lerp(Between, 3.6 * High_, Own); float L3 = lerp(Lanes, lerp(1.0, 3.0, High_), Own);\n'  # on the big map every road says itself how it is driven
    code += f'Color = S.Asphalt({"100.0" if plain else "Uv.x"}, {at}, GrainC, GrainM, FarC, Wear, Macro, {mean("Asphalt")}, L1, L2, L3, Age, Wet, Normal, Rough, Spec, Shade, Spare);'
    if paint: code += f'\nColor = S.Paint(Color, float3({paint}), Beside.x, GrainC, Wear, Macro, {dust}, Age, Wet, Normal, Rough, Spec, Shade, Spare);'
    rings(m); code += '\nNormal = normalize(Normal + float3(Rings * smoothstep(0.34, 0.14, Rough), 0.0));'
    code += f'\nColor = S.Trodden(Color, Snow, {"100.0" if plain else "Uv.x"}, {at}, L1, L2, L3, GrainC.w, Macro, Normal, Rough, Spec, Shade);'
    m.sums(code); return m.m
road = [asphalt('M_Asphalt'), asphalt('M_White', '0.62, 0.60, 0.54', -.35, .5), asphalt('M_Yellow', '0.58, 0.30, 0.025', -3.)]; asphalt('M_Paving', plain=True)
for of, numbers in dict(canyon=dict(Lane=2.35, Age=.5), highway=dict(Lane=3.2, Between=3.6, Lanes=3, Age=.25)).items():  # RideWorld takes MI_<skin>_<map> where there is one
    for m, skin in zip(road, ('Asphalt', 'White', 'Yellow')):
        instance(f'MI_{skin}_{of}', m, numbers=numbers)

# ---- the ground. Its normals are the world's own, so that rock can be laid on from three sides
pictures(PICTURES, TEXS, ['T_Crag_C', 'T_Crag_M'])
def woods(m):
    m.give('Beside', m.uv(1, pair=1)); m.give('Up', m.node('VertexNormalWS')); m.give('Place', m.node('WorldPosition')); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.picture('Near', 'T_Macro', m.world('rg', 13.7)); m.picture('Wide', 'T_Macro', m.world('rg', (487, 431))); m.wet(); snow(m)  # Wide: for hills far away, where one would see the others repeat
    for s, size in (('Needles', 64 / 42), ('Straw', 2.), ('Moss', 2.), ('Soil', 3.2)):
        at = m.uv(size); [m.picture(s + k, f'T_{s}_{k}', at) for k in 'CM']
    [m.picture(n + k, f'T_{s}_{k}', m.world('rg', size)) for n, s, size in (('Big', 'Soil', 8.3), ('Small', 'Moss', 4.7)) for k in 'CM']
    for side, at in (('A', m.world('gb', 4., True)), ('B', m.uv(4.)), ('D', m.world('rb', 4., True))): [m.picture(f'Rock{k}{side}', f'T_Rock_{k}', at) for k in 'CM']
    for side, at in (('A', m.world('gb', 14.6, True)), ('B', m.world('rg', 14.6)), ('D', m.world('rb', 14.6, True))): [m.picture(f'Crag{k}{side}', f'T_Crag_{k}', at) for k in 'CM']  # the big cracks and ledges of a rock face, over the grain of its stone
    [m.picture('Far' + side, 'T_Crag_C', m.world(axes, size, True)) for side, axes, size in (('A', 'gb', (97., 71.)), ('D', 'rb', (89., 67.)))]; m.give('Depth', m.node('PixelDepth'))  # and what is left of it on a mountain a mile away
    return f'''float Off = S.Step3(110.0, 420.0, Depth * 0.01); float4 MacroF = lerp(Macro, Wide, Off); float4 NearF = lerp(Near, Wide.yzwx, Off); float3 G = normalize(Up); float3 Q = pow(abs(G), 4.0); Q = Q / (Q.x + Q.y + Q.z); float4 RockC = RockCA * Q.x + RockCB * Q.z + RockCD * Q.y; float4 RockM = RockMA * Q.x + RockMB * Q.z + RockMD * Q.y; float4 CragC = CragCA * Q.x + CragCB * Q.z + CragCD * Q.y; float4 CragM = CragMA * Q.x + CragMB * Q.z + CragMD * Q.y; S.Craggy(CragC, CragM, {mean('Crag')}, RockC, RockM); S.Afar(S.Step3(60.0, 420.0, Depth * 0.01), {mean('Rock')}, FarA * (Q.x + Q.z) + FarD * Q.y, {mean('Crag')}, RockC, RockM);
float Cliff = S.Step3(0.86, 0.64, G.z); Color = S.Land(Beside.y, G.z - 0.10 * S.Step3(0.94, 0.80, G.z), Beside.x, Place.z * 0.01, MacroF, NeedlesC, NeedlesM, StrawC, StrawM, MossC, MossM, SoilC, SoilM, RockC, RockM, {mean("Needles")}, {mean("Straw")}, {mean("Moss")}, {mean("Soil")}, {mean("Rock")}, Wet, Normal, Rough, Spec, Shade); float High = lerp(S.LumpsAt(BigC, SmallC), 0.5, Off); float High_ = lerp(High, 0.5 * RockC.w + 0.5 * CragC.w, Cliff); float3 Own = Color; float3 Bare = Normal; float Open = Shade; Color = S.Patches(Color, MacroF, NearF, High_); Color = S.Clumps(Color, High, BigM, SmallM, Normal, Shade); Color = lerp(Color, lerp(Own, Color / max(0.80, lerp(0.80, 1.34, High)), 0.35), Cliff); Normal = normalize(lerp(Normal, Bare, max(Cliff, Off))); Shade = lerp(Shade, Open, Cliff); /* all of that lies on the ground as seen from above: on a steep bank it would run down in streaks, and the rock there has its own */ Color = S.Canopy(Color, Depth * 0.01, Beside.y, Place.x * 0.01, Place.y * 0.01, Wide, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, G.z, High, MacroF, Normal, Rough, Spec, Shade);
float3 Tx = normalize(float3(1, 0, 0) - G * G.x); float3 Ty = normalize(float3(0, 1, 0) - G * G.y); Normal = normalize(Tx * Normal.x + Ty * Normal.y + G * Normal.z);'''
m = Mat('M_Land', world_normal=True); m.sums(woods(m))

# ---- the canyon's ground (canyon_surfaces.py makes its pictures)
if 'Strata' in INFO:
    pictures(PICTURES, TEXS, [f'T_{s}_{k}' for s in ('Strata', 'Crag', 'Dirt', 'Gravel', 'Scrub', 'Masonry') for k in 'CM'])
    def dry_land(m):
        m.give('Beside', m.uv(1, pair=1)); m.give('Up', m.node('VertexNormalWS')); m.give('Place', m.node('WorldPosition')); m.picture('Macro', 'T_Macro', m.world('rg', 97)); m.picture('Near', 'T_Macro', m.world('rg', 17.3)); m.picture('Wide', 'T_Macro', m.world('rg', (521, 463))); m.wet(); snow(m); each = lambda n: INFO[n]['size']
        for s in ('Dirt', 'Gravel', 'Scrub'): at = m.world('rg', each(s)); [m.picture(s + k, f'T_{s}_{k}', at) for k in 'CM']
        for s, big in (('Strata', 11.), ('Crag', 9.)):
            for side, axes in (('A', 'gb'), ('D', 'rb')): at = m.world(axes, big, True); [m.picture(f'{s}{k}{side}', f'T_{s}_{k}', at) for k in 'CM']
            at = m.world('rg', big); [m.picture(f'{s}{k}B', f'T_Crag_{k}', at) for k in 'CM']
        [m.picture('Far' + side, 'T_Strata_C', m.world(axes, size, True)) for side, axes, size in (('A', 'gb', (131., 47.)), ('D', 'rb', (113., 41.)))]; m.give('Depth', m.node('PixelDepth'))
        mix = lambda s: ' '.join(f'float4 {s}{k} = {s}{k}A * Q.x + {s}{k}B * Q.z + {s}{k}D * Q.y;' for k in 'CM')
        return f'''float3 G = normalize(Up); float3 Q = pow(abs(G), 4.0); Q = Q / (Q.x + Q.y + Q.z); {mix('Strata')} {mix('Crag')} float Far = S.Step3(50.0, 330.0, Depth * 0.01); float Off = S.Step3(130.0, 520.0, Depth * 0.01); float4 MacroF = lerp(Macro, Wide, Off); float4 NearF = lerp(Near, Wide.yzwx, Off); float4 Big = FarA * (Q.x + Q.z) + FarD * Q.y; S.Afar(Far, {mean('Strata')}, Big, {mean('Strata')}, StrataC, StrataM); S.Afar(Far, {mean('Crag')}, Big, {mean('Strata')}, CragC, CragM);
Color = S.Desert(Beside.y, G.z, Beside.x, Place.z * 0.01, MacroF, NearF, DirtC, DirtM, GravelC, GravelM, ScrubC, ScrubM, StrataC, StrataM, CragC, CragM, {mean('Dirt')}, {mean('Gravel')}, {mean('Scrub')}, {mean('Strata')}, {mean('Crag')}, Far, Wet, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, G.z, 0.6 * Near.w, MacroF, Normal, Rough, Spec, Shade);
float3 Tx = normalize(float3(1, 0, 0) - G * G.x); float3 Ty = normalize(float3(0, 1, 0) - G * G.y); Normal = normalize(Tx * Normal.x + Ty * Normal.y + G * Normal.z);'''
    m = Mat('MI_Land_canyon', world_normal=True); m.sums(dry_land(m))
    # where the canyon passes into greener country on the big map: both grounds, and which of them shows is in the land itself, with a ragged edge of patches as wide as a car park and as small as a hand
    m = Mat('MI_Land_between', world_normal=True); m.both(woods, dry_land, 'smoothstep(0.32, 0.68, Dry.x + 0.42 * (Macro.y - 0.5) + 0.20 * (Near.x - 0.5))', lambda m: (m.give('Dry', m.uv(1, pair=2)), m.picture('Macro', 'T_Macro', m.world('rg', 53)), m.picture('Near', 'T_Macro', m.world('rg', 6.1))))

# ---- what stands along the road
def built(name, scan, size, want, run, pores, outside=True):
    m = Mat(name); way = m.uv(size); down, along = m.node('ComponentMask', r=True, g=False, b=False, a=False), m.node('ComponentMask', r=False, g=True, b=False, a=False); at = m.node('AppendVector'); m.link(way, down); m.link(way, along); m.link(along, at, 'A'); m.link(down, at, 'B')  # a wall's places run down it first, then along it; the picture's stones lie along its first way
    [m.picture('Scan' + k, f'T_{scan}_{k}', at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.uv(13., 12.8)); m.wet(); lies = ''
    if outside: snow(m); m.give('Up', m.node('VertexNormalWS')); lies = ' Color = S.Lying(Color, Snow, Up.z, ScanC.w, Macro, Normal, Rough, Spec, Shade);'
    m.sums(f'Color = S.Built(ScanC, ScanM.yxzw, {mean(scan)}, float3({want}), Macro, {run}, {pores}, Wet, Normal, Rough, Spec, Shade);' + lies)
built('M_Stone', 'Stone', 2., '0.215, 0.185, 0.15', .7, .7);
m = Mat('M_Concrete'); at = m.uv(2.); [m.picture('Scan' + k, f'T_Concrete_{k}', at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 13.)); m.picture('Streak', 'T_Macro', m.uv(9., 64 / 58)); m.picture('Scuff', 'T_Macro', m.uv(.7, 6.4)); m.give('Along', m.uv(1)); m.give('Up', m.node('VertexNormalWS')); m.wet(); snow(m)
m.sums(f"Color = S.Cast(ScanC, ScanM, {mean('Concrete')}, float3(0.40, 0.39, 0.365), Macro, Streak, Scuff, Along.y, Up.z, Wet, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, Up.z, ScanC.w, Macro, Normal, Rough, Spec, Shade);")
for name, tiled in (('M_Lining', 0), ('MI_Lining_highway', 1)):
    m = Mat(name); at = m.uv(3.7, 3.2); [m.picture('Scan' + k, f'T_Concrete_{k}', at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.uv(11., 16.)); m.picture('Streak', 'T_Macro', m.uv(12., 64 / 49)); m.give('Along', m.uv(1)); m.wet(); m.give('Tubes', m.node('CollectionParameter', collection=MPC, parameter_name='Tubes'))
    m.sums(f"Color = S.Lining(ScanC, ScanM, {mean('Concrete')}, Macro, Streak, Along.x, Along.y, {tiled}.0, Wet, Normal, Rough, Spec, Shade); Glow = Color * float3(1.0, 0.93, 0.80) * Tubes * Shade * lerp(0.3, 1.0, S.Step3(1.5, 6.0, Along.x));", dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR))
m = Mat('M_Steel'); m.picture('Macro', 'T_Macro', m.world('rg', 9.)); m.picture('Wear', 'T_RoadWear', m.uv(8, 16)); m.wet(); m.sums('Color = S.Steel(Macro, Wear, Wet, Rough, Metal);')
# The needles, twigs and pebbles of RideLitter, which bring their own colours; damp with everything else.
m = Mat('M_Litter', two_sided=True); m.give('RedGreen', m.uv(1, pair=1)); m.give('Blue', m.uv(1, pair=2)); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.picture('Near', 'T_Macro', m.world('rg', 13.7)); [m.picture(n + k, f'T_{s}_{k}', m.world('rg', size)) for n, s, size in (('Big', 'Soil', 8.3), ('Small', 'Moss', 4.7)) for k in 'C']; m.wet(); snow(m); m.sums('Color = float3(RedGreen.x, RedGreen.y, Blue.x); Rough = 0.85; S.Soak(Wet, 0.45, 0.85, Color, Rough, Normal, Spec); Color = Color * 2.1; Rough = max(Rough, 0.7); Spec = Spec * 0.45; Color = S.Patches(Color, Macro, Near, S.LumpsAt(BigC, SmallC)); Color = S.Lying(Color, Snow, 1.0, 0.9, Macro, Normal, Rough, Spec, Shade);')
# Lightning: nothing but light, seen through mist and clouds as real ones are (what the mist takes away is in Lit, from Game/RideStorm).
m = Mat('M_Bolt', shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, used_with_nanite=False, used_with_instanced_static_meshes=True, use_translucency_vertex_fog=False); m.away(); m.number('Lit', 0); m.sums('float Core = saturate(1.0 - Away); Color = 0; Glow = lerp(float3(0.45, 0.55, 1.0), float3(1.0, 0.97, 1.0), Core) * (0.25 + Core * Core) * Lit * 9000.0;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR))
unreal.log('all materials made')
