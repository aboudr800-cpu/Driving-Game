"""Inside Unreal: the materials of rims, brakes and tires (M_Rim, M_RimPart, M_Tire) and the skins of the tires. RideWheels.cpp puts them on the wheels it builds. After unreal_materials.py; part of unreal_all.py."""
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
    turned = m.node('ScalarParameter', parameter_name='Turned', default_value=1); m.picture('Lines', 'T_Macro', own(m, 'which way the tool went', 'float2 P = Place.xz; float R = length(P); float A = atan2(P.y, P.x) / 6.2831853; return Turned > 0.5 ? float2(A * 2.0, R * 0.9 + Place.y * 0.6) : float2(R * 0.06, A * 24.0);', F2, Place=place, Turned=turned))
    m.away(); code = 'float3 C0 = Colour; float M0 = Metal0; float R0 = Rough0; float V0 = Coat0; float Cut = Is.x; Coat = 0; CoatRough = 0.03;\n'
    if name == 'M_RimPart': m.give('MetalRough', m.uv(1, pair=2)); m.give('RedGreen', m.uv(1, pair=3)); m.give('BlueCoat', m.uv(1, pair=4)); code += 'if (RedGreen.x >= 0) { C0 = float3(RedGreen.x, RedGreen.y, BlueCoat.x); M0 = MetalRough.x; R0 = MetalRough.y; V0 = BlueCoat.y; }\n'
    m.sums(code + 'Color = S.Rim(C0, M0, R0, V0, Haze, Grain, Candy, Machined, DeepColour, float4(DeepIs, DeepHaze), Cut, Is.y, 1.0 - saturate(Away), Lines, 0.35, Dirt, Noise, Wet, Metal, Rough, Coat, CoatRough, Shade);', dict(Coat=F1, CoatRough=F1)); unreal.RideEditor.varnish(m.m, m.block, 'Coat', 'CoatRough'); m.done()
m, place = base('M_Tire', False)
sheet = m.node('TextureObjectParameter', parameter_name='Letters', texture=unreal.load_asset(FLAT), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); where = m.node('VectorParameter', parameter_name='SizeAt', default_value=unreal.LinearColor(0, 0, 0, 0)); four_ = m.node('AppendVector'); m.link(where, four_, 'A', 'RGB'); lib.connect_material_expressions(where, 'A', four_, 'B')
m.give('Mark', own(m, 'the size on the wall', '''if (At.z <= 0) return float3(0, 0, 0); float2 P = float2(0.5 + (frac(Uv.x) - At.x) / At.z, 0.5 - (Uv.y - At.y) / At.w); if (any(P != saturate(P))) return float3(0, 0, 0);
float2 X = ddx(Uv) / At.zw, Y = ddy(Uv) / At.zw; float2 E = max(float2(1.3 / 1024.0, 1.3 / 96.0), 0.7 * max(abs(X), abs(Y))); 
#define S_(O) Letters.SampleGrad(LettersSampler, P + O, X, Y).r
float2 Mm = float2(At.z * 974.0, At.z * 974.0 * 96.0 / 1024.0) * E * 2.0; return float3(S_(0), (S_(float2(E.x, 0)) - S_(float2(-E.x, 0))) / Mm.x, (S_(float2(0, -E.y)) - S_(float2(0, E.y))) / Mm.y);''', F3, Letters=sheet, At=four_, Uv=m.uv(1, pair=0)))
m.map('SkinC', WHITE); m.map('SkinN', FLAT); m.map('SkinM', FLAT); m.sums('float Bare = 1.0 - saturate(max(SkinC.x, max(SkinC.y, SkinC.z)) * 4.0 - 0.6); Color = S.Rubber(SkinC * (1.0 + 0.45 * Bare), float4(SkinM.x, lerp(SkinM.y, 1.0, 0.35), SkinM.zw), 0.35, Dirt * 1.6, Noise, Wet, Rough, Shade); Spec = 0.4; Normal = normalize(float3(SkinN.x * 2 - 1, SkinN.y * 2 - 1, max(SkinN.z * 2 - 1, 0.05))); Normal = normalize(Normal + float3(-clamp(Mark.y * 0.5, -1.6, 1.6), -clamp(Mark.z * 0.5, -1.6, 1.6), 0.0)); Rough = Rough - 0.08 * Mark.x;')
data = {f'P{k}': m.node('ScalarParameter', parameter_name=f'P{k}', default_value=0, use_custom_primitive_data=True, primitive_data_index=k) for k in range(24)}; four = lambda k: 'float4(' + ', '.join(f'P{k * 4 + i}' for i in range(4)) + ')'
move = own(m, 'how the tire gives way', 'struct FRideWheel\n{\n#define OUT(T) out T\n#define INOUT(T) inout T\n' + SUMS + '\n#undef OUT\n#undef INOUT\n};\nFRideWheel S; return S.TyreMove(Place * 0.01, ' + ', '.join(four(k) for k in range(6)) + ') * 100.0;', F3, Place=place, **data)
out = m.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD); m.link(move, out)
if not lib.connect_material_property(out, '', P.MP_WORLD_POSITION_OFFSET): raise RuntimeError('M_Tire: the move has no place')
m.done()
