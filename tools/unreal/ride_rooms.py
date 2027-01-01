"""What the scripts share that put rooms into Unreal, the casino and the houses: the one material nearly everything indoors wears, and how bright a lamp is."""
from ride_editor import *
LEVEL = 36.  # candela for a square metre of a glow of 1, and with it every lamp: the one number to turn if the room is too dark or too bright beside the evening outside
def newer(asset, file): a = os.path.join(ROOT, 'unreal', 'Content', *asset.split('/')[2:]) + '.uasset'; return os.path.exists(a) and os.path.getmtime(a) > os.path.getmtime(file)

def tiled(m, name): # the mesh's own metres, so many times for each picture
    a = m.node('TextureCoordinate'); b = m.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(1, 1, 0, 0)); k = m.node('ComponentMask', r=True, g=True, b=False, a=False); m.link(b, k); q = m.node('Multiply'); m.link(a, q, 'A'); m.link(k, q, 'B'); return q
def surface(name, code='', **props):
    m = Mat(name, **props); m.map('Map', f'{TEXS}/T_White_C', tiled(m, 'TileC')); m.map('More', f'{TEXS}/T_Rock_M', tiled(m, 'TileM')); m.picture('Macro', 'T_Macro', m.world('rg', 1.9)); m.colour('Colour', (1, 1, 1, 1)); [m.number(*v) for v in (('Rough0', .5), ('Metal0', 0), ('Bump', 0), ('Own', 0), ('Damp', 0), ('Shine', 0), ('Sheen', 0), ('Handled', .1))]; m.wet(); m.away(); more = {}
    base = f'Color = Map.xyz * Colour; Normal = S.Slant(More, Bump); Rough = saturate(lerp(Rough0, More.z * Rough0 * 2.0, Own) + (Macro.y - 0.5) * 0.5 * Handled); Shade = lerp(1.0, More.w, step(0.001, Bump)); Color = saturate(Color * (1.0 + Sheen * 1.1 * Away * Away) + Sheen * 0.03 * Away); Metal = Metal0; S.Soak(Wet * Damp, 0.12, 0.7, Color, Rough, Normal, Spec); Glow = Map.xyz * Colour * Shine * {LEVEL};'  # polished things are never equally polished everywhere; a cloth is lighter where one sees along it
    out, to = dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)
    if code: out['Through'] = F3; to['Through'] = P.MP_SUBSURFACE_COLOR
    if 'Hole =' in code: out['Hole'] = F1; to['Hole'] = P.MP_OPACITY_MASK
    m.sums(base + code, out, to); return m.m
