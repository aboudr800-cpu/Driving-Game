"""Inside Unreal: the materials of rims, brakes and tires (M_Rim, M_RimPart, M_Tire, M_RimSpin) and the skins of the tires. RideWheels.cpp puts them on the wheels it builds. After unreal_materials.py; part of unreal_all.py."""
import importlib, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
WHITE, FLAT = f'{TEXS}/T_White_C', f'{TEXS}/T_Flat_M'; T['T_Macro'] = unreal.load_asset(f'{TEXS}/T_Macro'); SKINS = os.path.join(ROOT, 'unreal', 'Import', 'Tires'); pictures(SKINS, '/Game/World/Tires', sorted(f[:-4] for f in os.listdir(SKINS) if f.endswith('.png')))
for n in [f[:-4] for f in os.listdir(SKINS) if f.endswith('.png')]: T[n].set_editor_property('never_stream', True); assets.save_loaded_asset(T[n])  # the wheels are built while the game runs, so the engine cannot know how finely their pictures are looked at, and shows a coarse one: the letters become a smear
def own(m, name, code, kind, **ins): # a few sums of its own in the material
    c = m.node('Custom', description=name, output_type=kind, code=code); l = []
    for n in ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); l.append(i)
    c.set_editor_property('inputs', l); [m.link(e, c, n) for n, e in ins.items()]; return c
def base(name, coated):
    m = Mat(name, two_sided=False, used_with_nanite=False, **(dict(shading_model=unreal.MaterialShadingModel.MSM_CLEAR_COAT) if coated else {})); m.give('Is', m.uv(1, pair=1)); place = m.node('LocalPosition'); half = m.node('ComponentMask', r=True, g=False, b=True, a=False); m.link(place, half); by = m.node('Multiply'); s = m.node('Constant2Vector', r=.02, g=.02); m.link(half, by, 'A'); m.link(s, by, 'B'); m.picture('Noise', 'T_Macro', by); m.wet(); m.number('Dirt', .12); return m, place
for name in ('M_Rim', 'M_RimPart'):
    m, place = base(name, True); m.colour('Colour', (.6, .6, .62, 1)); m.colour('DeepColour', (.03, .03, .03, 1)); d = m.node('VectorParameter', parameter_name='DeepIs', default_value=unreal.LinearColor(1., .1, 1., .02)); m.give('DeepIs', d, 'RGB'); m.give('DeepHaze', d, 'A')
    for k, v in dict(Metal0=1, Rough0=.25, Coat0=1, Haze=.03, Grain=0, Candy=0, Machined=0).items(): m.number(k, v)
    m.number('Turned', 1); m.number('Edge', 25); m.give('At', place); m.give('Dot', own(m, 'how wide a pixel is', 'return max(length(ddx(Place)), length(ddy(Place)));', F1, Place=place))
    m.away(); code = 'float3 C0 = Colour; float M0 = Metal0; float R0 = Rough0; float V0 = Coat0; float Cut = Is.x; Coat = 0; CoatRough = 0.03;\n'
    if name == 'M_RimPart': m.give('MetalRough', m.uv(1, pair=2)); m.give('RedGreen', m.uv(1, pair=3)); m.give('BlueCoat', m.uv(1, pair=4)); code += 'if (RedGreen.x >= 0) { C0 = float3(RedGreen.x, RedGreen.y, BlueCoat.x); M0 = MetalRough.x; R0 = MetalRough.y; V0 = BlueCoat.y; }\n'
    m.sums(code + 'Color = S.Rim(C0, M0, R0, V0, Haze, Grain, Candy, Machined, DeepColour, float4(DeepIs, DeepHaze), Cut, Is.y, 1.0 - saturate(Away), S.Brush(At, Turned, Edge, Dot), 0.35, Dirt, Noise, Wet, Metal, Rough, Coat, CoatRough, Shade);', dict(Coat=F1, CoatRough=F1), done=False); m.varnish(); m.done()
m, place = base('M_Tire', False)
sheet = m.node('TextureObjectParameter', parameter_name='Letters', texture=unreal.load_asset(FLAT), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); where = m.node('VectorParameter', parameter_name='SizeAt', default_value=unreal.LinearColor(0, 0, 0, 0)); four_ = m.node('AppendVector'); m.link(where, four_, 'A', 'RGB'); lib.connect_material_expressions(where, 'A', four_, 'B')
m.give('Mark', own(m, 'the size on the wall', '''if (At.z <= 0) return float3(0, 0, 0); float2 P = float2(0.5 + (frac(Uv.x) - At.x) / At.z, 0.5 - (Uv.y - At.y) / At.w); if (any(P != saturate(P))) return float3(0, 0, 0);
float2 X = ddx(Uv) / At.zw, Y = ddy(Uv) / At.zw; float2 E = max(float2(1.3 / 1024.0, 1.3 / 96.0), 0.7 * max(abs(X), abs(Y))); 
#define S_(O) Letters.SampleGrad(LettersSampler, P + O, X, Y).r
float2 Mm = float2(At.z * 974.0, At.z * 974.0 * 96.0 / 1024.0) * E * 2.0; return float3(S_(0), (S_(float2(E.x, 0)) - S_(float2(-E.x, 0))) / Mm.x, (S_(float2(0, -E.y)) - S_(float2(0, E.y))) / Mm.y);''', F3, Letters=sheet, At=four_, Uv=m.uv(1, pair=0)))
m.map('SkinC', WHITE); m.map('SkinN', FLAT); m.map('SkinM', FLAT); [m.map('Fast' + k, WHITE if k == 'C' else FLAT) for k in 'CNM']; m.number('HasFast', 0); m.give('Smear', m.node('ScalarParameter', parameter_name='Smear', default_value=0, use_custom_primitive_data=True, primitive_data_index=19)); m.sums('float Quick = saturate(Smear) * HasFast; SkinC = lerp(SkinC, FastC, Quick); SkinN = lerp(SkinN, FastN, Quick); SkinM = lerp(SkinM, FastM, Quick); Mark *= 1.0 - Quick; float Bare = 1.0 - saturate(max(SkinC.x, max(SkinC.y, SkinC.z)) * 4.0 - 0.6); Color = S.Rubber(SkinC * (1.0 - 0.32 * Bare), float4(SkinM.x, lerp(SkinM.y, 1.0, 0.35), SkinM.zw), 0.35, Dirt, Noise, Wet, Rough, Shade); Spec = 0.35; Normal = normalize(float3(SkinN.x * 2 - 1, SkinN.y * 2 - 1, max(SkinN.z * 2 - 1, 0.05))); Normal = normalize(Normal + float3(-clamp(Mark.y * 0.5, -1.6, 1.6), -clamp(Mark.z * 0.5, -1.6, 1.6), 0.0)); Rough = Rough - 0.08 * Mark.x;', done=False)
data = {f'P{k}': m.node('ScalarParameter', parameter_name=f'P{k}', default_value=0, use_custom_primitive_data=True, primitive_data_index=k) for k in range(24)}; four = lambda k: 'float4(' + ', '.join(f'P{k * 4 + i}' for i in range(4)) + ')'
move = own(m, 'how the tire gives way', 'struct FRideWheel\n{\n#define OUT(T) out T\n#define INOUT(T) inout T\n' + SUMS + '\n#undef OUT\n#undef INOUT\n};\nFRideWheel S; return S.TyreMove(Place * 0.01, ' + ', '.join(four(k) for k in range(6)) + ') * 100.0;', F3, Place=place, **data)
out = m.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD); m.link(move, out)
if not lib.connect_material_property(out, '', P.MP_WORLD_POSITION_OFFSET): raise RuntimeError('M_Tire: the move has no place')
m.done()

# Spokes that turn fast (Wheels/WheelBlur.h, World/RideSpin.cpp): a sheet as thick as there is metal at each distance from the hub. Its two pictures hold the wheel smeared by .02, .04 ... .32 of a turn and by a whole one, each below the last, and that three times: Layer is for one flank of the spokes, for their fronts, for the other flank. Arc and Shows come from the car, or with each axle of the traffic.
m = Mat('M_RimSpin', two_sided=False, used_with_nanite=False, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); said = {}
for k, n in enumerate(('Arc', 'Shows')): one = m.node('ScalarParameter', parameter_name=n, default_value=0, use_custom_primitive_data=True, primitive_data_index=k); other = m.node('PerInstanceCustomData', data_index=6 + k, const_default_value=0.); both = m.node('Max'); m.link(one, both, 'A'); m.link(other, both, 'B'); said[n] = both
LEVEL = 'float L = Arc <= 0.02 ? 0.0 : Arc < 0.32 ? log2(Arc / 0.02) : 4.0 + saturate((Arc - 0.32) / 0.68); '; place = m.node('TextureCoordinate', coordinate_index=0)
for k in (0, 1):
    at = own(m, 'which smear', LEVEL + f'float K = min(floor(L) + {k}.0, 5.0); return float2(Uv.x, (floor(Layer.x + 0.5) * 6.0 + K + clamp(Uv.y, 0.0079, 0.9921)) / 18.0);', F2, Uv=place, Arc=said['Arc'], Layer=m.uv(1, pair=1)); e = m.node('TextureSampleParameter2D', parameter_name='Map', texture=unreal.load_asset(WHITE), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR); m.link(at, e); m.give(f'Map{k}', e, 'RGBA'); e = m.node('TextureSampleParameter2D', parameter_name='Kinds', texture=unreal.load_asset(FLAT), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); m.link(at, e); m.give(f'Kind{k}', e, 'RGBA')
m.give('Arc', said['Arc']); m.give('Shows', said['Shows']); m.number('Dyed', 0); m.colour('Dye', (1, 1, 1, 1)); m.number('DyeMetal', 1); m.number('DyeRough', .2)
m.sums(LEVEL + """float T = L >= 5.0 ? 1.0 : frac(L); float4 A = lerp(Map0, Map1, T); float3 C = (Map0.xyz * Map0.w * (1.0 - T) + Map1.xyz * Map1.w * T) / max(A.w, 0.004); float4 Q = lerp(Kind0, Kind1, T);
Color = lerp(C, Dye * lerp(0.6, 1.0, saturate(dot(C, float3(0.6, 0.6, 0.6)))), Dyed); Metal = lerp(Q.w, DyeMetal, Dyed); Rough = lerp(Q.z, max(Q.z, DyeRough), Dyed); Spec = 0.5;
float2 N = (Q.xy - 0.5) * 2.0; Normal = normalize(float3(N, sqrt(saturate(1.0 - dot(N, N))) + 0.05)); Hole = A.w * Shows;""", dict(Hole=F1), dict(Shade=None, Hole=P.MP_OPACITY))
