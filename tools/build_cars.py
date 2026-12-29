"""Turns the downloaded car models (see CREDITS.md) into the small files in src/models. Run inside Blender's Python:
    python -I tools/build_cars.py m4|svj|trackhawk|mclaren|gt2rs|nismo|rx7|nascar|gtd|viper|charger|explorer model.glb out.bin
Output: gzip of [uint32 header length][JSON header][data]. Units are metres; the nose points to -Z, and the
origin is on the ground halfway between the axles. Groups: body, steering, wing, kit, and the left side's
wheelF, wheelR, caliperF and caliperR.
"""
import bpy, bmesh, mathutils, gzip, io, json, math, struct, sys
import numpy as np
from collections import defaultdict
from PIL import Image
import os

car, src, out = sys.argv[-3:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
raw = open(src, 'rb').read(); n = struct.unpack('<I', raw[12:16])[0]; gltf = json.loads(raw[20:20 + n]); blob = raw[28 + n:]

CONF = {
    'm4': dict(wheelbase=2.857, rim=.26, edge=.1, roles={'PaintTNR_Material_004': 'paint', 'glasswindshiled': 'glass', 'glass': 'lens', 'red_glass': 'brake', 'wmit_red': 'brake', 'main': 'rim'},
               ratio={'Object_142': .12, 'Object_173': .12, 'Object_147': .3, 'Object_158': .3, 'Object_145': .3, 'Object_156': .3, 'Object_149': .6, 'Object_160': .6}, drop=('Object_176',),
               # The file has mirror-like settings on everything, so these say what each part is really made of.
               fix={'InteriorA_Material1': dict(metal=0, rough=.6, grain=1), 'Coloured_Material_004': dict(metal=.25, rough=.38), 'Carbon1_Material1': dict(metal=0, rough=.4, coat=1), 'EngineA_Material1': dict(metal=.2, rough=.5),
                    'BadgeA_Material1': dict(metal=.3, rough=.3), 'LightA_Material1': dict(metal=.4, rough=.3), 'Base_Material1.001': dict(metal=0, rough=.5), 'Base_Material1': dict(metal=0, rough=.4), 'dark': dict(metal=0, rough=.7),
                    'ManufacturerPlateA_Material1': dict(alpha=1, metal=0, rough=.4), 'sidetyre': dict(color=[.014, .014, .015], metal=0, rough=.88),
                    **{f'GrilleNoAlpha{i}A_Material1': dict(color=[.02, .02, .022], metal=.2, rough=.5) for i in range(5, 10)}}),
    'svj': dict(wheelbase=2.7, edge=.16, roles={'carpaint': 'paint', 'GLASS2': 'glass', 'Lights.002_0': 'brake', 'SVJLOGO_64': 'brake', 'SVJLOGO_75': 'rim', 'PAINTLEATHER': 'trim', 'Custom_Trim1.001': 'trim', 'CSR2_InteriorA.003': 'trim', 'SVJLOGO_24': 'trim'},
                ratio={'spokes': .07, 'bolts_outer': .03, 'bolts_center': .4, 'rim.0': .3, 'Circle': .15}, fix={},
                # Loose extras (cameras, phones, stickers, the stowed roof), doubled glass, and the painted-on dials that the game draws itself.
                drop=('go_', 'gopro', 'iphone', 'Vehicle Mobile', 'vehicle-reg', 'airbag', '1800', 'alasystem', '10-car', 'interior_nav.002', 'IND_RPM', 'Led_', 'RPM_BLUE', 'hibeam', 'leftArrow', 'rightArrow', 'Roof_', 'GlassWIND.001',
                      'DoorLF_Window_GlassI', 'DoorRF_Window_GlassI', 'interior_e_SUB0.002', 'RIM_LR.001', 'Object_36', 'Object_6.', 'intercom')),
    # The file is drawn at 1/39 size. Its cabin is one mesh, so the steering wheel, the screen and the dials are picked out by where they are.
    'trackhawk': dict(wheelbase=2.915, size=39.3, edge=.12, ratio={}, drop=('WindowInside',),
                      roles={'Paint_Material': 'paint', 'Window_Material': 'glass', 'RED_GLASS': 'brake', 'Wheel': 'rim'},
                      fix={'InteriorA_Material': dict(metal=0, rough=.62, grain=1), 'Coloured_Material': dict(metal=.25, rough=.4), 'EngineA_Material': dict(metal=.2, rough=.5), 'LightA_Material': dict(metal=.4, rough=.3), 'Base_Material': dict(metal=0, rough=.6),
                           'BadgeA_Material': dict(metal=.3, rough=.3), 'Tyre': dict(metal=0, rough=.88), 'Wheel': dict(metal=.5, rough=.3), 'Disc': dict(metal=.8, rough=.32)}),
    # Nothing in this file has a useful name, so its parts are picked out by number and place. It is right-hand drive: everything but
    # the wheels is turned into its mirror image, and lettering is then turned back.
    'mclaren': dict(wheelbase=2.67, edge=.12, ratio={}, drop=(), roles={'ext_black_39': 'paint', 'ext_black_44': 'glass', 'glass_head_light': 'lens', 'glass_head_light_2': 'lens', 'glass_rear_light_01': 'brake', 'ext_black_9': 'brake', 'ext_black_34': 'rim', 'ext_black_13': 'trim'},
                    fix={'ext_black': dict(color=[.017, .017, .018], metal=0, rough=.66, grain=1), 'ext_black_39.001': dict(color=[.012, .012, .013], metal=0, rough=.32, coat=1), 'ext_black_39.002': dict(color=[.013, .013, .014], metal=0, rough=.4, coat=1),
                         'door_black': dict(color=[.012, .012, .013], metal=0, rough=.5), 'fengxi_black': dict(color=[.01, .01, .011], metal=0, rough=.7), 'black_plastic': dict(color=[.02, .02, .021], metal=0, rough=.5), 'black_p_2': dict(color=[.012, .012, .013], metal=0, rough=.6),
                         'black_hook': dict(color=[.012, .012, .013], metal=0, rough=.6), 'black_luosi': dict(color=[.03, .03, .03], metal=.6, rough=.5), 'rain_wap': dict(color=[.014, .014, .015], metal=0, rough=.5), 'paiqi': dict(color=[.16, .15, .14], metal=1, rough=.34),
                         'paiqi_inside': dict(color=[.012, .011, .011], metal=.4, rough=.9), 'ext_black_36': dict(color=[.85, .13, .02], metal=0, rough=.35, coat=1), 'ext_black_34': dict(color=[.62, .63, .65], metal=.92, rough=.26), 'ext_black_33': dict(metal=0, rough=.9), 'ext_black_32': dict(metal=.45, rough=.5),
                         'head_light_shell': dict(color=[.06, .06, .065], metal=.7, rough=.22), 'head_light_big_group': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.2, 1.25, 1.35]), 'head_light_small_group': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.2, 1.25, 1.35]),
                         'rear_light_black_shell': dict(color=[.012, .012, .013], metal=.2, rough=.3), 'silver': dict(color=[.5, .5, .52], metal=.9, rough=.25), 'material': dict(color=[.5, .02, .01], metal=0, rough=.3), 'mirror': dict(color=[.8, .8, .8], metal=1, rough=0), 'ext_black_28': dict(color=[.02, .02, .02], metal=0, rough=.2)}),
    # Drawn a little over three times too big. Its cabin is a few big meshes of loose pieces, picked out by where they are; every metal setting is made up.
    'gt2rs': dict(wheelbase=2.453, edge=.12, ratio={'Object_43': .3, 'Object_58': .3, 'Object_15': .5}, drop=(), roles={'Paint': 'paint', 'GlassMtl': 'glass', 'Achterlichten': 'brake', 'Rims.FL': 'rim', 'color2': 'trim', 'color2_o': 'trim'},
                  fix={'interior': dict(metal=0, rough=.62, grain=1), 'interior_o': dict(metal=0, rough=.6), 'color2': dict(metal=0, rough=.75, grain=1), 'color2_o': dict(metal=0, rough=.75), 'Alcantara': dict(color=[.012, .012, .013], metal=0, rough=.85, grain=1),
                       'Coloured': dict(color=[.016, .016, .017], metal=0, rough=.5), 'Base': dict(color=[.005, .005, .006], metal=0, rough=.6), 'Carbon1': dict(metal=0, rough=.38, coat=1), 'Carbon1M': dict(metal=0, rough=.45, coat=1), 'Carbon2': dict(metal=0, rough=.38, coat=1),
                       'wire_141007058': dict(metal=.2, rough=.3), **{f'Grille{i}A': dict(metal=.1, rough=.6) for i in range(1, 5)}, 'GlassDarkMtl': dict(rough=.1), 'GlassRedMtl': dict(color=[.22, .004, .004], alpha=.45, metal=0, rough=.05), 'Achterlichten': dict(color=[.3, .004, .003], metal=0, rough=.3),
                       'Lights': dict(metal=.3, rough=.25), 'Angle_eye': dict(color=[.8, .82, .85], metal=0, rough=.3, glow=[1.2, 1.25, 1.35]), 'Angle_eye_binnen': dict(color=[.008, .008, .009], metal=.2, rough=.35), 'knipperlichten': dict(color=[.5, .13, .02], metal=0, rough=.3, glow=[0, 0, 0]),
                       'Achterlicht_wit': dict(color=[.6, .6, .62], metal=0, rough=.25, glow=[0, 0, 0]), 'kentekenlicht': dict(color=[.7, .7, .7], metal=0, rough=.3, glow=[.6, .58, .5]), 'Wheel1A': dict(metal=0, rough=.88), 'brakes': dict(metal=.8, rough=.32), 'Rims.FL': dict(color=[.012, .012, .013], metal=.6, rough=.25, coat=1),
                       'paint1Mtl': dict(metal=0, rough=.3, coat=1), 'ColouredMtl': dict(metal=0, rough=.7)}),
    'nismo': dict(wheelbase=2.72, edge=.12, ratio={}, drop=('',), roles={}, fix={}),  # see nismo.py
    # By the maker of the Lamborghini's model, and as thorough: only its thickest meshes are thinned out. Its black panels are a paint of their own. The needles,
    # the glass over the dials and the old radio go: the game draws the dials, and a touchscreen fills the radio's place and the pocket under it.
    'rx7': dict(wheelbase=2.425, edge=.12, roles={'paint_2': 'paint', 'ext_glass_tint': 'glass', 'ext_glass': 'lens', 'ext_glass_rear_tinted': 'lens', 'ext_headlights_glass': 'lens', 'tailight': 'brake', 'VS_RIM_ALUM': 'rim'},
                ratio={'Object_36': .22, 'Object_40': .4, 'Object_318': .35, 'Object_254': .4, 'Object_350': .5, 'Object_60': .5, 'Object_74': .5, 'Object_158': .5, 'Object_224': .5, 'Object_84': .75, 'Object_172': .5, 'Object_246': .6, 'Object_126': .6, 'Object_302': .4},
                drop=('-',),
                fix={'ext_smooth_plastic': dict(color=[.014, .014, .015], metal=0, rough=.6, grain=1), 'ext_glossy_plastic': dict(color=[.011, .011, .012], metal=0, rough=.42), 'int_smooth_plastic': dict(color=[.013, .013, .014], metal=0, rough=.62), 'int_rough_plastic': dict(color=[.016, .016, .017], metal=0, rough=.7, grain=1),
                     'paint': dict(color=[.006, .006, .007], metal=0, rough=.12, coat=1), 'black': dict(color=[.008, .008, .008], metal=0, rough=.85), 'plastics': dict(color=[.012, .012, .013], metal=0, rough=.45), 'carbonblack': dict(color=[.022, .022, .024], metal=.3, rough=.32, coat=1), 'int_veil': dict(color=[.01, .01, .011], metal=0, rough=.7),
                     'VS_RIM_ALUM': dict(color=[.74, .75, .77], metal=1, rough=.16), 'VS_RIM_CHROME': dict(color=[.84, .85, .87], metal=1, rough=.05), 'VS_RIM_PLASTIC': dict(color=[.02, .02, .021], metal=0, rough=.4), 'ext_tyres': dict(metal=0, rough=.88), 'ext_ap_caliper': dict(color=[.55, .008, .01], metal=.15, rough=.35, coat=1),
                     'ext_ap_disc_front': dict(metal=.8, rough=.32), 'ext_ap_disc_rear': dict(metal=.8, rough=.32), 'ext_ap_disc_hub': dict(metal=.6, rough=.35), 'material': dict(color=[.6, .6, .61], metal=1, rough=.22), 'ext_metal': dict(color=[.1, .1, .11], metal=.7, rough=.4), 'ext_vs_nuts': dict(color=[.02, .02, .021], metal=.4, rough=.35),
                     'headlight_L': dict(color=[.8, .82, .85], metal=.4, rough=.12, glow=[1.2, 1.25, 1.35]), 'headlight_R': dict(color=[.8, .82, .85], metal=.4, rough=.12, glow=[1.2, 1.25, 1.35]), 'ext_vs_headlights_chrome': dict(color=[.5, .5, .52], metal=1, rough=.12), 'tailight': dict(color=[.3, .004, .003], metal=0, rough=.25, glow=[0, 0, 0]),
                     'ext_indicator_glass': dict(color=[.6, .13, .01], metal=0, rough=.2), 'ext_reflector': dict(color=[.3, .006, .005], metal=0, rough=.2), 'ext_reverse_lights': dict(color=[.7, .7, .72], metal=.4, rough=.15), 'int_belt': dict(color=[.02, .02, .021], metal=0, rough=.8), 'int_carpet_pattern': dict(color=[.012, .012, .013], metal=0, rough=.95),
                     'int_speaker': dict(metal=0, rough=.85), 'int_indicators': dict(color=[.06, .06, .06], metal=0, rough=.5), 'int_dash_warning_symbols': dict(color=[.08, .08, .08], metal=0, rough=.5), 'int_storage_cover': dict(color=[.014, .014, .015], metal=0, rough=.6), 'INT_N2O_Paint': dict(color=[.004, .02, .42], metal=.3, rough=.3, coat=1), 'INT_N2O_Alu': dict(color=[.5, .5, .52], metal=1, rough=.32), 'WiperA': dict(color=[.012, .012, .013], metal=0, rough=.5), 'WiperB': dict(color=[.012, .012, .013], metal=0, rough=.5), 'Bezel': dict(color=[.012, .012, .013], metal=0, rough=.3)}),
    # A stock car: one big picture of the livery covers the body, lamps and grille alike, so the pieces are told apart by where they lie on it. Nose the other way round in the file.
    'nascar': dict(wheelbase=2.794, edge=.12, ratio={'Wheel_cap': .3}, drop=('GroundShadow', 'Wheel_003', 'Wheel_004', '2014_Nascar_wheel_010', '2014_Nascar_wheel_011', 'Wheel_cap_007', 'Wheel_cap_008'),
                   roles={'paint': 'paint', 'Glass': 'glass', 'Tail': 'brake', 'Wheel': 'rim', 'Fin': 'lens'},
                   fix={'paint': dict(metal=0, rough=.3, coat=1), 'Tail': dict(metal=0, rough=.2, coat=1, glow=[0, 0, 0]), 'Head': dict(metal=0, rough=.15, coat=1, glow=[.5, .52, .56]), 'Grille': dict(metal=0, rough=.5), 'Trim': dict(metal=0, rough=.4), 'Blade': dict(color=[.012, .012, .013], metal=0, rough=.45), 'Banner': dict(metal=0, rough=.3),
                        'Wheel': dict(metal=.35, rough=.42), 'Hub': dict(metal=.6, rough=.35), 'Disc': dict(color=[.3, .3, .31], metal=.9, rough=.35), 'Calliper': dict(color=[.05, .05, .053], metal=.3, rough=.4, coat=1), 'Tyre': dict(metal=0, rough=.9), 'Inside_frame_baked': dict(metal=0, rough=.55), 'black_trim': dict(color=[.012, .012, .013], metal=0, rough=.85, grain=1),
                        'Carbon_Fiber': dict(color=[.02, .02, .021], metal=0, rough=.4, coat=1), 'Carbon_Fiber_0': dict(color=[.16, .16, .165], metal=.8, rough=.35), 'Carbon_Fiber_1': dict(color=[.05, .05, .052], metal=.6, rough=.45), 'Material_4096_0': dict(color=[.02, .02, .021], metal=0, rough=.7), 'Pipe': dict(metal=.85, rough=.35), 'WiperA': dict(color=[.012, .012, .013], metal=0, rough=.5),
                        'Bezel': dict(color=[.012, .012, .013], metal=0, rough=.3), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=0)}),
    # Every part of this one is sorted by number. Most of its metal settings are made up, and everything without a picture is plain white.
    'gtd': dict(wheelbase=2.72, edge=.12, ratio={}, drop=('-',), roles={'paint': 'paint', 'glass': 'glass', 'Tail': 'brake', 'Rim': 'rim'},
                skip={*range(458, 493), 620, 622, 624, 626, 628},
                fix={'Carbon': dict(color=[.012, .012, .013], metal=0, rough=.32, coat=1), 'CarbonIn': dict(metal=0, rough=.35, coat=1), 'Black': dict(color=[.012, .012, .013], metal=0, rough=.55, grain=1), 'Gloss': dict(color=[.008, .008, .009], metal=0, rough=.2, coat=1), 'Trim': dict(color=[.014, .014, .015], metal=0, rough=.62, grain=1),
                     'Satin': dict(color=[.15, .15, .155], metal=.9, rough=.38), 'Metal': dict(color=[.22, .22, .23], metal=.8, rough=.45), 'Pipe': dict(color=[.5, .47, .43], metal=1, rough=.28), 'Paddle': dict(color=[.42, .42, .43], metal=1, rough=.34), 'Mark': dict(color=[.7, .7, .7], metal=0, rough=.6), 'Back': dict(color=[.012, .012, .013], metal=0, rough=.6),
                     'Rim': dict(color=[.02, .02, .022], metal=.6, rough=.28), 'Nut': dict(color=[.03, .03, .032], metal=.7, rough=.35), 'Tyre': dict(metal=0, rough=.88), 'Hat': dict(metal=.5, rough=.45), 'Cap': dict(metal=.3, rough=.4), 'Disc': dict(metal=.8, rough=.32), 'Calliper': dict(color=[.02, .02, .022], metal=.15, rough=.35, coat=1),
                     'Pony': dict(color=[.46, .47, .49], metal=.9, rough=.3), 'Airbag': dict(color=[.3, .3, .31], metal=0, rough=.55), 'Badge': dict(color=[.45, .45, .47], metal=1, rough=.22), 'Tail': dict(color=[.3, .004, .003], metal=0, rough=.25, glow=[0, 0, 0]), 'TailGlass': dict(color=[.16, .004, .004], alpha=.5, metal=0, rough=.04),
                     'SideMark': dict(color=[.6, .13, .01], metal=0, rough=.2), 'DRL': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.3, 1.35, 1.45]), 'Beam': dict(metal=.2, rough=.08, coat=1, glow=[1.6, 1.65, 1.8]), 'Shell': dict(metal=.4, rough=.25), 'Reverse': dict(metal=.4, rough=.15), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=0),
                     'Wiper': dict(color=[.012, .012, .013], metal=0, rough=.5), 'WiperA': dict(color=[.012, .012, .013], metal=0, rough=.5), 'WiperB': dict(color=[.012, .012, .013], metal=0, rough=.5), 'Material.031': dict(color=[.03, .03, .031], metal=0, rough=.75, grain=1), 'Material.022': dict(metal=0, rough=.62), 'Material.025': dict(metal=0, rough=.7), 'Material.011': dict(metal=0, rough=.85),
                     'Material.010': dict(metal=0, rough=.45), 'Material.005': dict(metal=0, rough=.9), 'Material.009': dict(metal=0, rough=.95), 'Material.002': dict(metal=0, rough=.58), 'Material.016': dict(metal=.4, rough=.4), 'Material.039': dict(metal=0, rough=.85), 'Material.012': dict(metal=0, rough=.6)}),
    # The police cars. Their liveries are pictures, so they keep more of their size than the rest; the modules of the light bar are sorted by side: red on the left, blue on the right.
    'viper': dict(wheelbase=2.51, size=200, edge=.12, ratio={}, drop=('-',), roles={'material_17': 'paint', 'winsows': 'glass', 'Tail': 'brake', 'material': 'rim'},
                  fix={'rubber': dict(metal=0, rough=.6), 'chrome_S': dict(metal=.7, rough=.25), 'chassis': dict(metal=.2, rough=.6), 'internal': dict(metal=0, rough=.62, glow=[0, 0, 0]), 'copProp': dict(metal=0, rough=.55), 'carbon': dict(metal=0, rough=.35, coat=1), 'plate': dict(metal=0, rough=.4), 'badges': dict(metal=.6, rough=.3), 'material': dict(metal=.55, rough=.3),
                       'Tire': dict(color=[.012, .012, .013], metal=0, rough=.88), 'Caliper': dict(metal=.2, rough=.4), 'disk': dict(metal=.8, rough=.3), 'glass_surr': dict(color=[.006, .006, .007], metal=0, rough=.15), 'mirror': dict(color=[.8, .8, .8], metal=1, rough=.03), 'Tail': dict(color=[.3, .004, .003], metal=0, rough=.25, glow=[0, 0, 0]), 'TailGlass': dict(color=[.16, .004, .004], alpha=.5, metal=0, rough=.04),
                       'SideMark': dict(color=[.6, .13, .01], metal=0, rough=.2), 'Light': dict(metal=.4, rough=.25, glow=[.25, .26, .28]), 'DRL': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.3, 1.35, 1.45]), 'CopRed': dict(color=[.2, .01, .01], metal=0, rough=.2), 'CopBlue': dict(color=[.01, .02, .2], metal=0, rough=.2)}),
    # A hundred materials, most of them one flat colour each: those that look alike become one.
    'charger': dict(wheelbase=3.058, edge=.2, ratio={'bonnet.004': .12, 'PART_17': .2, 'PART_12': .5, 'PART_18': .5, 'chassis_': .35, 'steeringwheel': .35, 'WHEEL_PART': .5, 'wipers': .4, 'exhaust': .5, 'boot_SUB1': .5, 'bodyshell_SUB8': .4, 'bumper_f.010': .5, 'bumper_f.003': .5, 'glass_light': .5, 'light_rear_glass': .5, 'door_lf_SUB': .5, 'door_rf_SUB': .5, 'door_lr_SUB': .5, 'door_rr_SUB': .5, 'CALIPER': .4}, drop=('-',), roles={'CAR_PAINT': 'paint', 'glass': 'glass', 'Tail': 'brake', 'Rim': 'rim'},
                    fix={'Plastic': dict(color=[.012, .012, .013], metal=0, rough=.5), 'Gloss': dict(color=[.006, .006, .007], metal=0, rough=.12, coat=1), 'Chrome': dict(color=[.42, .42, .43], metal=1, rough=.22), 'Cabin': dict(color=[.016, .016, .017], metal=0, rough=.75), 'Seat': dict(color=[.045, .045, .047], metal=0, rough=.7), 'Red': dict(color=[.25, .008, .008], metal=0, rough=.4),
                         'Rim': dict(color=[.02, .02, .021], metal=.5, rough=.4), 'Cap': dict(color=[.3, .3, .31], metal=1, rough=.25), 'Tyre': dict(metal=0, rough=.9), 'Disc': dict(metal=.7, rough=.35), 'Calliper': dict(color=[.05, .05, .053], metal=.5, rough=.4), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=.03), 'emergrx': dict(metal=0, rough=.3), 'material_88': dict(metal=.3, rough=.25), 'Material.004': dict(metal=0, rough=.5),
                         'Tail': dict(color=[.3, .004, .003], metal=0, rough=.25, glow=[0, 0, 0]), 'TailGlass': dict(color=[.16, .004, .004], alpha=.5, metal=0, rough=.04), 'SideMark': dict(color=[.6, .13, .01], metal=0, rough=.2), 'DRL': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.3, 1.35, 1.45]), 'Beam': dict(color=[.8, .82, .85], metal=.3, rough=.12, glow=[.6, .62, .66]), 'Reverse': dict(color=[.6, .6, .62], metal=.3, rough=.2),
                         'CopRed': dict(color=[.2, .01, .01], metal=0, rough=.2), 'CopBlue': dict(color=[.01, .02, .2], metal=0, rough=.2)}),
    # The Explorer comes in one plain colour and with no writing on it: `livery` below paints it. Its glow cards are left out, the game has its own.
    'explorer': dict(wheelbase=3.025, edge=.2, ratio={'Object_12': .4, 'Object_163': .35, 'Object_115': .08, 'Object_370': .08, 'Object_178': .4, 'Object_232': .5, 'Object_313': .15, 'Object_316': .15, 'Object_352': .4, 'Object_208': .4, 'Object_205': .5, 'Object_475': .4, 'Object_469': .4, 'Object_175': .4, 'Object_172': .6, 'Object_157': .3, 'Object_160': .5, 'Object_274': .4, 'Object_349': .5,
                     **{f'Object_{n}': .45 for n in (408, 420, 432, 444)}}, drop=('-',), roles={'paint': 'paint', 'glass': 'glass', 'Tail': 'brake', 'Rim': 'rim'}, skip={211, *range(481, 500), *range(507, 566)},
                     fix={'paint': dict(color=[1, 1, 1], metal=0, rough=.3, coat=1), 'Plastic': dict(color=[.012, .012, .013], metal=0, rough=.55), 'Cabin': dict(color=[.016, .016, .017], metal=0, rough=.75), 'Seat': dict(color=[.03, .03, .032], metal=0, rough=.75), 'Under': dict(color=[.01, .01, .01], metal=0, rough=.9), 'Chrome': dict(color=[.55, .55, .56], metal=1, rough=.18), 'Mirror': dict(color=[.8, .8, .8], metal=1, rough=.03), 'Steel': dict(color=[.3, .3, .31], metal=1, rough=.3),
                          'Rim': dict(color=[.02, .02, .021], metal=.5, rough=.35), 'Cap': dict(color=[.5, .5, .51], metal=1, rough=.25), 'Tyre': dict(color=[.014, .014, .015], metal=0, rough=.9), 'Disc': dict(color=[.3, .3, .31], metal=.8, rough=.35), 'Calliper': dict(color=[.05, .05, .053], metal=.5, rough=.4), 'glass': dict(color=[.01, .01, .012], alpha=.6, metal=0, rough=.04), 'lens': dict(color=[1, 1, 1], alpha=.12, metal=0, rough=.03),
                          'Tail': dict(color=[.3, .004, .003], metal=0, rough=.25, glow=[0, 0, 0]), 'TailGlass': dict(color=[.16, .004, .004], alpha=.5, metal=0, rough=.04), 'Red': dict(color=[.3, .006, .005], metal=0, rough=.15), 'SideMark': dict(color=[.6, .13, .01], metal=0, rough=.2), 'DRL': dict(color=[.8, .82, .85], metal=0, rough=.2, glow=[1.3, 1.35, 1.45]), 'Beam': dict(color=[.8, .82, .85], metal=.3, rough=.12, glow=[.6, .62, .66]), 'Reverse': dict(color=[.6, .6, .62], metal=.3, rough=.2),
                          'CopRed': dict(color=[.2, .01, .01], metal=0, rough=.2), 'CopBlue': dict(color=[.01, .02, .2], metal=0, rough=.2)}),
}[car]
if car == 'rx7': CONF['skip'] = {346, 44, 136, 138, 250, 324, 28, 54, 72, 128, 328, 102, 314, 310, 152, 76, 58, 114, 120, 130, 268, 273, 298}
WHEEL = ('bolts_', 'center_cap', 'interior_cap', 'rim.0', 'spokes', 'Circle', 'nipel', 'wheels_', 'tyre', 'a_tyre', 'hub_')
short = lambda n: n.split('2021')[-1].split('2018')[-1].replace('_Wheel1A_3D_3DWheel1A_Material', 'Wheel')

def label(o): return o.name if car != 'svj' else o.parent.name  # the readable names are one level up in the SVJ file

rolls = lambda n: 927 <= int(n[7:]) <= 945 or 1680 <= int(n[7:]) <= 1836  # the McLaren's wheels, discs and calipers
READS = -1
def letters(o, P, U, N):
    """Turns writing the right way round again after the car was made into its mirror image, one sticker at a time."""
    m = short(o.data.materials[0].name)
    if m == 'silver': P = P.copy(); P[..., 0] = P[..., 0].min() + P[..., 0].max() - P[..., 0]; return P[:, ::-1], U[:, ::-1], N[:, ::-1]
    if o.name == 'Object_610':  # the names on the floor mats are cut-out shapes, one name on each side
        P = P.copy()
        for k in (P[..., 0].mean(1) < 0, P[..., 0].mean(1) >= 0): x = P[k][..., 0]; P[k, :, 0] = x.min() + x.max() - x
        return P[:, ::-1], U[:, ::-1], N[:, ::-1]
    if m not in ('ext_black_5', 'ext_black_14', 'ext_black_10', 'ext_black_17', 'ext_black_26', 'ext_black_24', 'ext_black_41', 'ext_black_3', 'logo'): return P, U, N
    U = U.copy(); lab = pieces(P); a, b = U[:, 1] - U[:, 0], U[:, 2] - U[:, 0]; c = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); hand = np.sign(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) * (c * N.mean(1)).sum(1)
    for l in np.unique(lab):  # Blender counts v upwards, so a picture that reads properly runs the same way round as its surface
        k = lab == l
        if hand[k].sum() * READS >= 0: continue
        p, u = P[k].reshape(-1, 3), U[k].reshape(-1, 2); along = p[:, int(np.ptp(p[:, 1]) > np.ptp(p[:, 0]))]; along = along - along.mean(); c = np.abs((u - u.mean(0)).T @ along) / (u.std(0) + 1e-9); i = int(c[1] > c[0]); U[k, :, i] = u[:, i].min() + u[:, i].max() - U[k, :, i]
    return P, U, N

def tris(o):
    """World-space triangles of one object: positions, normals and UVs per corner."""
    ratio = next((r for k, r in CONF['ratio'].items() if label(o).startswith(k)), 1); me = o.data
    if ratio < 1:  # weld, thin out, and work the shading out again
        bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-5 / max(o.matrix_world.to_scale())); bm.to_mesh(me); bm.free()
        for a in ('custom_normal', 'sharp_face', 'sharp_edge'):
            if a in me.attributes: me.attributes.remove(me.attributes[a])
        m = o.modifiers.new('d', 'DECIMATE'); m.ratio = ratio; me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(38))
    me.calc_loop_triangles(); T = len(me.loop_triangles); L = np.empty(T * 3, int); me.loop_triangles.foreach_get('loops', L)
    V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V); V = V.reshape(-1, 3)
    vi = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', vi); N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get('vector', N); N = N.reshape(-1, 3)
    M = np.array(o.matrix_world); M[:3] *= CONF.get('size', 1); R = M[:3, :3]
    P = V[vi[L]] @ R.T + M[:3, 3]; N = N[L] @ np.linalg.inv(R); N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12
    U = np.zeros((len(me.loops), 2))
    if me.uv_layers: u = np.empty(len(me.loops) * 2); me.uv_layers[0].uv.foreach_get('vector', u); U = u.reshape(-1, 2)
    P, N, U = P.reshape(-1, 3, 3), N.reshape(-1, 3, 3), U[L].reshape(-1, 3, 2)
    if car == 'mclaren' and not rolls(o.name): P[..., 0] *= -1; N[..., 0] *= -1; P, N, U = P[:, ::-1], N[:, ::-1], U[:, ::-1]; P, U, N = letters(o, P, U, N)
    if car == 'nascar': P[..., :2] *= -1; N[..., :2] *= -1
    if np.linalg.det(R) < 0: P, N, U = P[:, ::-1], N[:, ::-1], U[:, ::-1]
    return P, N, U

def pieces(P):
    """Connected pieces of a triangle soup: a label for each triangle."""
    _, k = np.unique(np.round(P.reshape(-1, 3), 5), axis=0, return_inverse=True); k = k.reshape(-1, 3); lab = np.arange(k.max() + 1)
    while True:
        m = lab[k].min(1); new = lab.copy()
        for j in range(3): np.minimum.at(new, k[:, j], m)
        new = new[new]
        if (new == lab).all(): return lab[k[:, 0]]
        lab = new

G = defaultdict(list); raws = []  # (group, material) -> triangles
for o in [o for o in bpy.context.scene.objects if o.type == 'MESH']:
    n = label(o); up = o.parent.parent.name if o.parent and o.parent.parent else ''
    if n.startswith(CONF['drop']) or up.startswith('RIM_LR.001'): continue
    if int(n[7:] or 0 if n.startswith('Object_') and n[7:].isdigit() else 0) in CONF.get('skip', ()):
        if n == 'Object_298': radio = tris(o)[0]
        continue
    if car == 'svj' and n.startswith(WHEEL) and (o.matrix_world @ mathutils.Vector(o.bound_box[0])).x < 0: continue  # the right side is a mirror image
    mat = short(o.data.materials[0].name); raws.append((n, mat[:-4] if car in ('trackhawk', 'gt2rs') and mat[-4:-3] == '.' else mat  # Blender numbers a repeated name
                 , *tris(o)))
box = lambda t: (np.concatenate(t).reshape(-1, 3).min(0), np.concatenate(t).reshape(-1, 3).max(0))
mid = lambda t: np.mean(box(t), 0)
def add(g, mat, t, k=slice(None)): G[g, mat].append(tuple(a[k] for a in t))

# The Explorer's black and white, on one picture: the doors seen from the side in its upper part, the tailgate and plain fields of both colours below. Metres of the file: y from the nose back, z up.
DOORS, BELT, GATE = (-.90, 1.24, .37), 1.075, (-.66, .66, .64)
def livery(n, P, N):
    x, y, z = P[..., 0], P[..., 1], P[..., 2]; U = np.empty((*P.shape[:2], 2)); U[...] = (.80, .10); m = P.mean(1); flat = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); flat /= np.linalg.norm(flat, axis=1)[:, None] + 1e-12; k = 1024 / 2048
    if n == 295: U[:] = (.95, .10)
    if n == 292: s = 2.6 / .29; U[:] = np.stack([.46 + (y + .45) / s, .145 + x / s / k], -1)  # from above
    if n == 96:  # reads from nose to tail on the left side, from tail to nose on the right
        a = flat[:, 0] * np.sign(m[:, 0]) > .3; s = (DOORS[1] - DOORS[0]); u = np.where(m[:, :1] > 0, (y - DOORS[0]) / s, (DOORS[1] - y) / s); U[a] = np.stack([u, 1 - (BELT + .02 - np.minimum(z, BELT + .012)) / s / k], -1)[a]
    if n == 451: a = (flat[:, 1] > .3) & (m[:, 2] < 1.0); s = (GATE[1] - GATE[0]) / .38; U[a] = np.stack([(GATE[1] - x) / s, (z - GATE[2]) / s / k], -1)[a]
    return U
def painted():
    from PIL import ImageDraw, ImageFont
    BLACK, WHITE = (7, 7, 8), (222, 223, 224); im = Image.new('RGB', (2048, 1024), BLACK); d = ImageDraw.Draw(im); s = 2048 / (DOORS[1] - DOORS[0]); deep = round((BELT + .02 - DOORS[2]) * s); d.rectangle((0, round(.02 * s), 2048, deep), fill=WHITE); font = '/usr/share/fonts/opentype/inter/Inter-ExtraBold.otf'
    def word(text, x, y, high, wide, ink):
        big = Image.new('L', (4600, 500)); ImageDraw.Draw(big).text((40, 40), text, 255, ImageFont.truetype(font, 320)); big = big.crop(big.getbbox()); big = big.resize((round(big.width * high / big.height * wide), high), Image.LANCZOS); im.paste(ink, (round(x - big.width / 2), round(y - high / 2)), big)
    word('POLICE', 1000, round((BELT + .02 - .70) * s), round(.24 * s), 1.12, BLACK)
    word('POLICE INTERCEPTOR', 2048 * .19, 1024 - (.885 - GATE[2]) * 2048 * .38 / (GATE[1] - GATE[0]), 40, 1.1, WHITE)
    f = 2048 * .29 / 2.6; d.rounded_rectangle((942 + (-.6 + .45) * f, 1024 * .855 - .62 * f, 942 + (1.86 + .45) * f, 1024 * .855 + .62 * f), 6, fill=WHITE); d.rectangle((1800, 830, 2048, 1024), fill=WHITE); return np.dstack([np.array(im), np.full((1024, 2048), 255, np.uint8)])
for name, mat, *t in raws:
    c = t[0].mean(1); left = c[:, 0] > 0
    if car == 'm4':
        n = int(name[7:])
        if 142 <= n <= 164 or n == 173: add(('caliper' if n in (142, 173) else 'wheel') + ('F' if c[:, 1].mean() < 0 else 'R'), mat, t, left)
        elif n == 32: add('wing', mat, t)
        elif n in (26, 29): add('kit', mat, t)
        elif n == 58: add('body', 'cluster', t, c[:, 0] > 1); add('body', 'screen', t, c[:, 0] <= 1)
        elif mat == 'glasswindshiled': k = (c[:, 1] < -7) | (c[:, 1] > 9); add('body', 'glass', t, k); add('body', mat, t, ~k)
        elif n in (47, 56, 76, 82):  # the steering wheel is fused into the cabin: pick out its loose pieces
            lab = pieces(t[0]); k = np.zeros(len(c), bool); at = np.array([1.81, -1.695, 4.17]); face = np.array([0, .892, .451])
            for l in np.unique(lab[(np.abs(c - at) < 1).all(1)]):
                q = t[0][lab == l].reshape(-1, 3) - at; h = q @ face; k |= (lab == l) & bool(h.min() > -.4 and -.26 < h.max() < .4 and np.linalg.norm(q - np.outer(h, face), axis=1).max() < 1.05)
            add('steering', mat, t, k); add('body', mat, t, ~k)
        else: add('body', mat, t)
    elif car == 'mclaren':
        n = int(name[7:]); e = 'F' if c[:, 1].mean() < .15 else 'R'
        if rolls(name):
            if left.all(): add(('caliper' if 1680 <= n <= 1738 else 'wheel') + e, mat, t)
        elif 856 <= n <= 921: add('steering', mat, t)
        elif n == 246: add('body', 'cluster', t)
        elif 222 <= n <= 374 or 394 <= n <= 472: pass  # the painted-on dials make way for ours
        elif n == 680: add('body', 'screen', t)
        elif mat in ('ext_black_43', 'ext_black_23', 'glass_rear_light_002', 'ext_black_27', 'ext_black_21', 'ext_black_22'): pass  # second and third layers of glass
        elif mat == 'ext_black_9' and c[:, 1].mean() < 1.5: pass
        else: add('body', mat, t)
    elif car == 'trackhawk':
        e = 'F' if c[:, 1].mean() < 0 else 'R'
        if mat in ('Wheel', 'CalliperGloss_Material'):
            if not left.all(): continue
            if mat != 'Wheel': add('caliper' + e, mat, t); continue
            q = t[0].reshape(-1, 3); y = -1.529 if e == 'F' else 1.3855; far = np.hypot(q[:, 1] - y, q[:, 2] - .3734).max(); add('wheel' + e, 'Tyre' if far > .3 else 'Disc' if t[2].reshape(-1, 2)[:, 1].min() > .28 else 'Wheel', t)
        elif mat == 'Window_Material' and name.startswith('glass'): add('body', 'lens', t)
        elif mat in ('InteriorA_Material', 'Coloured_Material', 'BadgeA_Material', 'Grille3A_Material', 'InteriorTillingA_Material', 'Grille7A_Material'):
            lab = pieces(t[0]); at = np.array([.388, -.41, 1.14]); face = np.array([0, .933, .36]); k = np.zeros(len(c), int)  # 1 steering wheel, 2 screen, 3 left out
            for l in np.unique(lab[(np.abs(c - [.2, -.5, 1.1]) < .5).all(1)]):
                w = lab == l; q = t[0][w].reshape(-1, 3); lo, hi = q.min(0), q.max(0); h = (q - at) @ face; far = np.linalg.norm(q - at - np.outer(h, face), axis=1).max(); inside = lambda a, b: (lo > a).all() and (hi < b).all()
                if far < .21 and h.max() < .13 and (h.min() > -.09 or h.min() > -.2 and h.max() > 0): k[w] = 1
                elif mat == 'InteriorA_Material' and inside([-.112, -.59, 1.035], [.072, -.528, 1.168]): k[w] = 2 if w.sum() == 20 else 3  # its painted-on menu makes way for ours
                elif inside([.24, -.70, 1.09], [.53, -.66, 1.175]) and w.sum() <= 50: k[w] = 3  # the printed needles too
            add('steering', mat, t, k == 1); add('body', 'screen', t, k == 2); add('body', mat, t, k == 0)
        else: add('body', mat, t)
    elif car == 'rx7':
        n = int(name[7:]); e = 'F' if c[:, 1].mean() < 0 else 'R'; ok = np.linalg.norm(np.cross(t[0][:, 1] - t[0][:, 0], t[0][:, 2] - t[0][:, 0]), axis=1) > 1e-12
        if n in range(10, 17) or n in range(46, 53) or n in range(174, 181) or n in range(236, 243):
            if left.all(): add('wheel' + e, mat, t)
        elif mat in ('ext_ap_caliper', 'ext_ap_logo'):
            if left.all(): add('caliper' + e, mat, t)
        elif n in (4, 6, 8, 22, 56, 82, 110, 160, 186): add('steering', mat, t)
        elif mat == 'int_gauge_cluster': add('body', 'cluster', t)
        elif n in (224, 266): add('body', 'WiperA', t)
        elif n in (158, 194): add('body', 'WiperB', t)
        elif n == 78: add('body', mat, t, left)  # the driver's window opens, so nothing is stuck on it
        elif n == 244: add('body', mat, t, np.abs(c[:, 0]) > .3)
        else: add('body', mat, t, ok)
    elif car == 'nascar':
        e = 'F' if c[:, 1].mean() < -.2 else 'R'; at = t[2].mean(1) * (1536, -1536) + (0, 1536); inside = lambda *b: np.any([(at[:, 0] > x0) & (at[:, 0] < x1) & (at[:, 1] > y0) & (at[:, 1] < y1) for x0, y0, x1, y1 in b], 0)
        if name.startswith('Wheel_0'): lab = pieces(t[0]); disc = np.bincount(lab)[lab] == 120; add('wheel' + e, 'Disc', t, disc); add('wheel' + e, 'Wheel', t, ~disc)
        elif name.startswith('Wheel_cap'): add('wheel' + e, 'Hub', t)
        elif name.startswith('2014'): add('wheel' + e, 'Tyre', t)
        elif name.startswith('CAMARO_Body'):
            m = np.array(['paint'] * len(c), object); m[inside((262, 140, 410, 250), (1062, 138, 1275, 178), (1120, 180, 1215, 275), (935, 378, 1003, 500), (935, 890, 1003, 1005))] = 'Trim'; m[inside((10, 1400, 380, 1530), (140, 1290, 440, 1370), (262, 1105, 402, 1232))] = 'Grille'
            m[inside((446, 86, 1062, 146.5), (447, 1233.5, 1056, 1280), (1348, 450, 1532, 500)) | (at[:, 0] < 150) & (c[:, 1] > 2.1) & (c[:, 2] > .957)] = 'Blade'; m[inside((640, 376, 935, 452), (640, 922, 935, 1000)) & (c[:, 2] < .75)] = 'Head'; m[inside((1013, 1405, 1175, 1455), (1350, 1405, 1536, 1455), (1467, 297, 1536, 355), (1452, 1030, 1536, 1088))] = 'Tail'
            for k in set(m): add('body', k, t, m == k)
        elif name.startswith('Object007'): add('body', 'Banner', t)
        elif name.startswith(('RearGlassTrim', 'RoofCamera', 'Object008')): add('body', 'Trim', t)
        elif name.startswith('SharkGlass'): add('body', 'Fin', t)
        elif name.startswith('Glass-Rear_GlassName'): add('body', 'Strip', t)
        elif name.startswith(('Glass-', 'CAMARO_Glass')):  # one skin of glass, and the painted edge and rivets over it as a picture with holes
            lab = pieces(t[0]); n = np.bincount(lab)[lab]; skin = np.ones(len(c), bool)
            for l in np.unique(lab):
                k = lab == l
                if not name.startswith('Glass-') and (t[1][k].mean((0, 1)) @ (t[0][k].mean((0, 1)) - [0, 0, .8])) < 0: skin[k] = False  # the inner of two skins
            add('body', 'Glass', t, skin & (n > 40)); add('body', 'Edge' if 'side window' not in name else 'EdgeS', t, skin)
        elif name.startswith('CAMARO_SteeringWheel'): add('steering', mat, t)
        elif name.startswith('CAMARO_Interior_Side'): add('body', 'Pipe', t)
        elif name.startswith('CAMARO_GaugeCluster_Material #4096'): lab = pieces(t[0]); x = -c[:, 0]; add('body', mat, t, ~((np.bincount(lab)[lab] == 142) & (x > -.15) & (x < .02)))  # a touchscreen takes the place of ten of the switches
        else: add('body', mat.split('.')[0], t)
    elif car == 'gt2rs':
        up = next(o for o in bpy.context.scene.objects if o.name == name).parent.name; e = 'F' if '.Ft.' in up else 'R'
        if 'wheel' in up:
            if left.all(): add(('caliper' if 'wheelbrake' in up else 'wheel') + e, mat, t)
        elif mat == 'GlassMtl':  # the windows stand high and in the middle; the rest covers lamps
            k = np.zeros(len(c), bool); lab = pieces(t[0])
            for l in np.unique(lab): q = c[lab == l].mean(0) * .308; k[lab == l] = q[2] > .95 and q[1] < 1.7
            add('body', 'GlassMtl', t, k); add('body', 'lens', t, ~k)
        elif mat in ('interior', 'interior_o', 'color2', 'color2_o', 'Carbon2'):
            lab = pieces(t[0]); k = np.zeros(len(c), int); m = np.array([mat] * len(c), object)  # 1 steering wheel, 2 dial faces, 3 hidden behind our screen
            for l in np.unique(lab[(np.abs(c * .308 - [.336, -.05, .8]) < .3).all(1)]):
                w = lab == l; q = t[0][w].reshape(-1, 3) * .308; lo, hi = q.min(0), q.max(0); inside = lambda a, b: (lo > a).all() and (hi < b).all()
                if inside([.15, -.1, .6], [.525, .12, .99]) and (hi[1] > .006 or mat == 'interior_o' and lo[1] > -.001): k[w] = 1
                elif mat == 'interior' and inside([.15, -.23, .765], [.527, -.168, .895]) and hi[1] - lo[1] < .034 and w.sum() < 33 and hi[0] - lo[0] > .055: k[w] = 2 if w.sum() > 2 else 3
                elif mat == 'interior' and w.sum() == 251: f = w & (t[1].mean(1) @ [0, .954, .3] > .97) & (c[:, 1] * .308 < -.19) & (c[:, 2] * .308 < .865); k[f] = 2; print('@ dial', f.sum(), (t[0][f] * .308).min((0, 1)).round(3), (t[0][f] * .308).max((0, 1)).round(3))  # one face is fused to its frame
            wheel = 'Alcantara' if mat == 'color2' else mat; mark = np.array([(lab == l).sum() == 112 for l in lab])
            add('steering', wheel, t, (k == 1) & ~mark); add('steering', mat, t, (k == 1) & mark); add('body', 'cluster', t, k == 2); add('body', mat, t, k == 0)
        else: add('body', mat, t)
    elif car == 'gtd':
        n = int(name[7:]); e = 'F' if c[:, 1].mean() < 0 else 'R'; m = {'Material.003': 'Material.008', 'Material.044': 'Material.086'}.get(mat, mat[:-4] if mat.startswith('material_0.') else mat); near = t[0].reshape(-1, 3)
        if 422 <= n <= 456: add('wheel' + e, {424: 'Tyre', 442: 'Tyre', 432: 'Hat', 450: 'Hat', 438: 'Cap', 456: 'Cap', 436: 'Pony', 454: 'Pony'}.get(n) or {'Material.028': 'Rim', 'Material.034': 'Disc'}.get(m, 'Nut'), t)
        elif 630 <= n <= 638: add('caliper' + e, 'Calliper', t)
        elif n in (50, 238): add('steering', 'Pony' if n == 50 else 'Airbag', (t[0] + t[1] * .0013, *t[1:]))  # clear of the pad they were half sunk into
        elif n in (6, 32, 64) or 398 <= n <= 412: add('steering', {32: 'CarbonIn', 64: 'Back', 400: 'Paddle', 406: 'Paddle', 410: 'Mark'}.get(n, m), t)
        elif n in (590, 282): add('body', 'cluster' if n == 590 else 'screen', t)
        elif m == 'Material.086':  # one mesh holds the windows and the covers of all the lamps
            lab = pieces(t[0]); k = np.array(['lens'] * len(c), object)
            for l in np.unique(lab):
                w = lab == l; lo, hi = t[0][w].reshape(-1, 3).min(0), t[0][w].reshape(-1, 3).max(0)
                if hi[2] - lo[2] > .13 and lo[2] > .8: k[w] = 'glass'
                elif lo[1] > 1.6 and w.sum() > 60 and not (lo[2] < .26 and hi[0] - lo[0] < .4) or 1.16 < lo[2] < 1.18 and lo[1] > 1: k[w] = 'TailGlass'
            for q in set(k): add('body', q, t, k == q)
        elif m == 'Material.041': add('body', {592: 'SideMark', 594: 'DRL', 598: 'DRL', 596: 'Beam', 600: 'Beam', 602: 'Shell', 614: 'Reverse', 618: 'Reverse'}.get(n, 'Tail'), t)
        elif n in (18, 30, 36, 80, 82, 212): add('body', 'Carbon', t)
        elif n in (148, 234, 236): add('body', 'Mirror', t)
        elif n in (192, 204): add('body', 'WiperB' if n == 192 else 'WiperA', t)
        elif m == 'material_0': add('body', 'Pipe' if 240 <= n <= 242 else 'Metal' if c[:, 1].mean() > .9 else 'Satin', t)
        else: add('body', {'Material.008': 'paint', 'Material.001': 'CarbonIn', 'Material.006': 'CarbonIn', 'Material.004': 'Black', 'Material.007': 'Black', 'Material.018': 'Badge' if n == 88 else 'Trim', 'Material.015': 'Gloss'}.get(m, m), t)
    elif car == 'viper':
        e = np.where(c[:, 1] < 0, 'F', 'R'); far = c[:, 1] > 0; lab = pieces(t[0])
        if mat in ('Tire', 'material', 'disk', 'Caliper'):
            for q in 'FR': add(('caliper' if mat == 'Caliper' else 'wheel') + q, mat, t, left & (e == q))
        elif mat == 'internal':
            k = np.zeros(len(c), bool)
            for l in np.unique(lab): q = t[0][lab == l].reshape(-1, 3); k |= (lab == l) & bool((q.min(0) > [.35, .03, .85]).all() and (q.max(0) < [1.2, .45, 1.6]).all())
            print('@ steering', k.sum()); add('steering', mat, t, k); add('body', mat, t, ~k)
        elif mat == 'winsows': add('body', mat, t, np.bincount(lab)[lab] >= 58)  # each pane has a second one behind it
        elif mat == 'glas_light': add('body', 'lens', t)
        elif mat == 'red_glass': add('body', 'TailGlass', t)
        elif mat == 'orange_glass': add('body', 'SideMark', t)
        elif mat == 'material_14': add('body', 'Tail', t, far); add('body', 'DRL', t, ~far)
        elif mat == 'Light': add('body', 'Tail', t, far); add('body', mat, t, ~far)
        elif mat == 'copLight': add('body', 'CopRed', t, left); add('body', 'CopBlue', t, ~left)
        else: add('body', mat, t)
    elif car == 'charger':
        e = 'F' if c[:, 1].mean() < 0 else 'R'; x = c[:, 0].mean(); w = {'Wheel_dinghyblack': 'Rim', 'Wheel_Chrome': 'Cap', 'dueleratnik.001': 'Tyre', 'Brake_Disc.002': 'Disc', 'Hub_Plastic': 'Calliper'}.get(mat)
        if w:
            if x > 0: add(('caliper' if w == 'Calliper' else 'wheel') + e, w, t)
        elif mat.startswith(('stitch', 'dod_', 'key_hole', 'defrost', 'INTERNAL', 'Glass_int', 'srt_', 'tech-', 'black_30', 'black_80')) or mat == 'black' or name.startswith(('sunroof_glass_ext', 'bumper_r_plate_light')): pass  # not to be seen from outside
        elif 'steeringwheel' in name: add('steering', 'Chrome' if 'Chrome' in mat else 'Cabin', t)
        elif mat == 'EXT_Glass': add('body', 'glass', t)
        elif mat in ('Glass', 'Glass.001'): add('body', 'lens', t)
        elif mat in ('light1', 'tailred', 'tailred.003'): add('body', 'Tail', t)
        elif mat in ('red_80_percent_alpha', 'EXT_Red'): add('body', 'TailGlass', t)
        elif mat == 'indi': add('body', 'SideMark', t)
        elif mat in ('light', 'Headlight_Reflector'): add('body', 'Beam', t)
        elif mat == 'material': add('body', 'DRL' if e == 'F' else 'Reverse', t)
        elif mat == 'vehiclelights128': add('body', 'CopRed', t, left); add('body', 'CopBlue', t, ~left)
        elif mat == 'EXT_Redeye': add('body', 'Red', t)
        elif mat in ('CAR_PAINT', 'Mirror', 'emergrx', 'material_88', 'EXT_grillepl1', 'Material.004'): add('body', mat, t)
        elif mat in ('EXT_Black_Glass', 'CAR_PAINT2'): add('body', 'Gloss', t)
        elif mat in ('INT_plastic_leather_wht_diff_secondary_paint', 'INT_leather_perforated_third_paint', 'INT_moket2_third_paint', 'INT_fabric_roof_nr'): add('body', 'Seat', t)
        elif 'hrome' in mat or mat == 'CHROME': add('body', 'Chrome', t)
        else: add('body', 'Cabin' if mat.startswith('INT_') else 'Plastic', t)
    elif car == 'explorer':
        n = int(name[7:]); e = 'F' if c[:, 1].mean() < 0 else 'R'; far = e == 'R'
        if n >= 405 and n <= 448:
            if c[:, 0].mean() > 0: add(('caliper' if n in (412, 424, 436, 448) else 'wheel') + e, {'Metal_Steel_R0.3': 'Cap', 'Coat_Black_R0.1_.001': 'Calliper' if n in (412, 424, 436, 448) else 'Rim', 'Rubber_Tire_R0.7.000': 'Tyre'}.get(mat, 'Disc'), t)
        elif n == 145: lab = pieces(t[0]); add('steering', 'Cabin', t)
        elif mat.startswith('Emergency') or mat == 'Lamp_Glow_White': pass
        elif n == 109 or 'LIGHT' in mat: add('body', 'CopRed', t, left); add('body', 'CopBlue', t, ~left)
        elif n in (229, 241, 394): add('body', 'Tail', t)
        elif n in (235, 169, 196, 388): add('body', 'Reverse', t)  # and the spotlights, which are off
        elif n == 202: add('body', 'DRL', t)
        elif n in (187, 190, 501, 503, 355, 358): add('body', 'Beam', t)
        elif n == 244: add('body', 'TailGlass', t)
        elif n == 54: add('body', 'Red', t)
        elif n == 223: add('body', 'SideMark', t)
        elif n in (78, 81): add('body', 'Mirror', t)
        elif n == 9: add('body', 'Seat', t)
        elif n in (33, 136, 469): add('body', 'Under', t)
        elif mat == 'Car_Paint': G['body', 'paint'].append((t[0], t[1], livery(n, t[0], t[1])))
        elif mat.startswith('Glass_Window'): add('body', 'glass', t)
        elif mat == 'Plastic_Clear_Rainbow': add('body', 'lens', t)
        else: add('body', 'Chrome' if 'Chrome' in mat else 'Steel' if 'Steel' in mat else 'Cabin' if mat == 'Matte_DarkBlack' else 'Plastic', t)
    else:
        n = next((o.name for o in bpy.context.scene.objects if o.type == 'MESH' and label(o) == name), '')
        if name.startswith(WHEEL): add(('caliper' if name.startswith('hub_') else 'wheel') + ('F' if c[:, 1].mean() < 0 else 'R'), mat, t)
        elif 859 <= int(n[7:]) <= 908 or name.startswith('metal_shifters'): add('steering', mat, t)
        elif name.startswith('interior_e_SUB1'): add('body', 'cluster', t)
        elif name.startswith('interior_nav.001'): add('body', 'screen', t)
        elif mat == 'GLASS2' and c[:, 1].mean() < -1.4: add('body', 'lens', t)
        else: add('body', mat, t)
if car == 'trackhawk':  # its dials are only moulded in, so lay a display over them
    z = lambda h: -.676 - .29 * (h - 1.1) + .009; a, b = 1.092, 1.198; q = np.array([[.243, z(a), a], [.553, z(a), a], [.553, z(b), b], [.243, z(b), b]]); add('body', 'cluster', (q[[[0, 2, 1], [0, 3, 2]]], np.tile([0, .96, .28], (2, 3, 1)), np.zeros((2, 3, 2))))
if car == 'gt2rs':  # nor has it a picture on its screen
    y = lambda h: -.127 + .316 * (.757 - h) + .003; a, b = .690, .791; q = np.array([[-.083, y(a), a], [.083, y(a), a], [.083, y(b), b], [-.083, y(b), b]]) / .308; add('body', 'screen', (q[[[0, 2, 1], [0, 3, 2]]], np.tile([0, .953, .302], (2, 3, 1)), np.zeros((2, 3, 2))))
if car == 'rx7':  # its nose hangs 2 cm off the road, which any bump or braking puts through it: draw the lowest part up a little
    lo = min(t[0][..., 2].min() for (g, m), l in G.items() if g == 'wheelF' for t in l); ax = np.mean([t[0].reshape(-1, 3).mean(0)[1] for (g, m), l in G.items() if g == 'wheelF' for t in l])
    for (g, m), l in G.items():
        if g == 'body':
            for i, t in enumerate(l): P = t[0].copy(); k = np.clip((ax + .3 - P[..., 1]) / .55, 0, 1); P[..., 2] += .046 * k * k * (3 - 2 * k) * np.clip(1 - (P[..., 2] - lo) / .3, 0, 1); l[i] = (P, *t[1:])
if car == 'rx7':  # a touchscreen in the dash, tilted towards the driver like the radio it replaces
    n = np.array([-.21, .94, .27]); n /= np.linalg.norm(n); r = np.cross([0, 0, 1.], n); r /= np.linalg.norm(r); u = np.cross(n, r); r = -r if r[0] < 0 else r; q = radio.reshape(-1, 3); a, b, f = q @ r, q @ u, (q @ n).max() - .001
    a0, a1, b0, b1 = a.min() + .004, a.max() - .004, b.min() - .066, b.max() - .002; at = lambda x, y, z: x * r + y * u + z * n
    def slab(g, a0, a1, b0, b1, lo, hi):
        V = [at(x, y, z) for z in (lo, hi) for y in (b0, b1) for x in (a0, a1)]; Q = [(4, 5, 7, 6)] + ([] if g == 'screen' else [(0, 4, 6, 2), (5, 1, 3, 7), (6, 7, 3, 2), (0, 1, 5, 4)]); P = np.array([[V[i] for i in t] for k in Q for t in ((k[0], k[1], k[2]), (k[0], k[2], k[3]))]); N = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); N /= np.linalg.norm(N, axis=1)[:, None]
        out = N @ n; mid = P.mean((0, 1)); flip = ((P.mean(1) - at((a0 + a1) / 2, (b0 + b1) / 2, (lo + hi) / 2)) * N).sum(1) < 0; P[flip] = P[flip][:, ::-1]; N[flip] *= -1; add('body', g, (P, np.repeat(N[:, None], 3, 1), np.zeros((len(P), 3, 2))))
    slab('Bezel', a0, a1, b0, b1, f - .03, f); m = .006; slab('screen', a0 + m, a1 - m, b0 + m, b1 - m, f - .001, f + .0006); print('@ screen', a1 - a0 - 2 * m, b1 - b0 - 2 * m, (b1 - b0 - 2 * m) / (a1 - a0 - 2 * m) * 1024)
if car == 'nascar':  # what the file lacks: the digital dash, a touchscreen, glass in the mirror, brake callipers, and the wiper these cars carry when it rains. x to the right, y up, z back
    import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from nismo import block, pipe, lathe, smooth
    def put_in(g, m, P, flat=False):
        P, N = smooth(P, 1 if flat else 42); f = lambda V: np.stack([-V[..., 0], V[..., 2], V[..., 1]], -1); G[g, m].append((f(P), f(N), np.zeros((len(P), 3, 2))))
    def face(g, m, x0, x1, y0, y1, z): A, B, C, D = (np.array([x, y, z(x, y)]) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))); put_in(g, m, np.array([[A, B, C], [A, C, D]]), True)
    face('body', 'cluster', -.566, -.262, .748, .846, lambda x, y: -.558 - .225 * (y - .76) + .0025)
    y, z = .791, -.553; turn_ = np.degrees(np.arctan(.245)); put_in('body', 'Bezel', block((-.0735, y, z - .005), (.170, .110, .014), .004, x=-turn_)); face('body', 'screen', -.1545, .0075, .740, .842, lambda x, y: -.5517 - .245 * (y - .791) + .008)
    face('body', 'Mirror', -.194, .198, 1.156, 1.222, lambda x, y: -.302 + .09 * x + .0025 + .002)
    for g, z in (('caliperF', -1.6), ('caliperR', 1.195)): put_in(g, 'Calliper', block((-.785, .36, z + .118), (.12, .16, .07), .02))
    W0 = np.array([-.5, .945, -1.045]); up = np.array([0, .46, .888]); up /= np.linalg.norm(up); lift = np.array([0, up[2], -up[1]])
    glassy = lambda x, q: W0 + np.array([x + .5, 0, 0]) + up * q + lift * (.028 * (1 - (x / .5) ** 2))  # follows the bow of the glass
    put_in('body', 'WiperA', np.concatenate([lathe(W0 - lift * .015, lift, [(0, 0), (0, .02), (.03, .018), (.034, 0)], 20), pipe([glassy(x, .008) + lift * h for x, h in ((-.5, .02), (-.44, .034), (-.3, .034), (-.18, .024))], [.007, .0065, .005, .004]), pipe([glassy(x, .008) + lift * .010 for x in np.linspace(-.38, .07, 10)], .0062, 8)]))
if car == 'nismo': import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import nismo; CONF['roles'].update(nismo.ROLES); CONF['fix'].update(nismo.FIX); G.update(nismo.build(gltf, blob, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../src/models/gt2rs.bin')))
CONF['roles'].update(cluster='cluster', screen='screen', lens='lens')

tyre = {e: box([t[0] for (g, m), l in G.items() if g == 'wheel' + e for t in l]) for e in 'FR'}; front, rear = (np.mean(tyre[e], 0) for e in 'FR')
S = CONF['wheelbase'] / (rear[1] - front[1]); origin = np.array([0, (rear[1] + front[1]) / 2, tyre['R'][0][2]])
turn = lambda V: np.stack([-V[..., 0], V[..., 2], V[..., 1]], -1)  # to three.js axes, nose to -Z
if 'rim' in CONF:  # its rims fill the wheel, leaving only a sliver of tyre: bring them down to 20 inches and turn a full tyre on a lathe
    main = np.concatenate([t[0] for (g, m), l in G.items() if g == 'wheelR' and m == 'main' for t in l]).reshape(-1, 3); shrink = CONF['rim'] / S / np.hypot(main[:, 1] - rear[1], main[:, 2] - rear[2]).max()
    R, W_ = (tyre['R'][1][2] - tyre['R'][0][2]) / 2 * S, .315; a = CONF['rim']; d = R - a
    side = [(a - .012, .02), (a - .004, .006), (a + .006, 0), (a + d * .22, -.004), (a + d * .45, -.007), (a + d * .68, -.004), (a + d * .84, .004), (a + d * .95, .016), (R - .001, .03)]
    line = side + [(r, x + e) for x in np.linspace(.07, W_ - .07, 4) for r, e in ((R, -.0055), (R - .007, -.004), (R - .007, .004), (R, .0055))] + [(r, W_ - x) for r, x in side[::-1]]
    r, x = np.array(line).T / S; t = np.linspace(0, 2 * np.pi, 97)
    for e, hub in (('F', front), ('R', rear)):
        for k in [k for k in G if k[0] in ('wheel' + e, 'caliper' + e)]:
            if k[1] == 'sidetyre': continue
            for P, N, U in G[k]: P[..., 1:] = hub[1:] + (P[..., 1:] - hub[1:]) * shrink
        V = np.stack([np.broadcast_to(tyre[e][1][0] - x, (97, len(x))), hub[1] + np.outer(np.cos(t), r), hub[2] + np.outer(np.sin(t), r)], -1); dx, dr = np.diff(x), np.diff(r); n2 = np.stack([dr, dx], 1); n2 /= np.linalg.norm(n2, axis=1, keepdims=True)
        A = np.stack([V[:-1, :-1], V[1:, :-1], V[1:, 1:], V[:-1, 1:]], 2); smooth = lambda j: (n2[max(j - 1, 0)] + n2[min(j, len(n2) - 1)]) if j <= 8 or j >= len(x) - 9 else None
        M = np.empty((96, len(dx), 4, 3))
        for j in range(len(dx)):
            for c, (i, q) in enumerate(((0, j), (1, j), (1, j + 1), (0, j + 1))):
                m = smooth(q); m = n2[j] if m is None or (q == 8 and j == 8) or (q == len(x) - 9 and j == q - 1) else m; m = m / np.linalg.norm(m); tt = t[:-1] if i == 0 else t[1:]
                M[:, j, c] = np.stack([np.full(96, m[0]), np.cos(tt) * m[1], np.sin(tt) * m[1]], -1)
        P, N = (np.concatenate([B[:, :, [0, 2, 1]], B[:, :, [0, 3, 2]]]).reshape(-1, 3, 3) for B in (A, M)); G['wheel' + e, 'sidetyre'] = [(P, N, np.zeros((len(P), 3, 2)))]
W = np.concatenate([t[0].reshape(-1, 3) for (g, m), l in G.items() if g == 'steering' for t in l]); wc = (W.min(0) + W.max(0)) / 2
rimpts = W[np.linalg.norm(W - wc, axis=1) > .8 * np.linalg.norm(W - wc, axis=1).max()]; rc = rimpts.mean(0); ax3 = np.linalg.svd(rimpts - rc, full_matrices=False)[2]
# The turning centre: halfway across the rim, and one radius down from its top (the bottom may be flat).
right = np.array([1., 0, 0]) - ax3[2] * ax3[2][0]; right /= np.linalg.norm(right); over = np.cross(right, ax3[2]); over *= np.sign(over[2])
u, v = (W - rc) @ right, (W - rc) @ over; cu = (u.min() + u.max()) / 2
rad = np.ptp(u) / 2; cv = v.max() - rad; print('@ rim radius', rad * S); rc = rc + right * cu + over * cv; axis = turn(ax3[2])
if axis[2] < 0: axis = -axis  # towards the driver
centre = {'body': origin, 'wing': origin, 'kit': origin, 'steering': rc, 'wheelF': front, 'caliperF': front, 'wheelR': rear, 'caliperR': rear}

MATS = {short(m['name']): m for m in gltf['materials']}; MATS.update({k: MATS['Wheel'] for k in ('Tyre', 'Disc') if 'Wheel' in MATS}); PICS = {}
if car == 'nismo':
    for m in ('Meshesunderbody1Mtl', 'Meshescarbon1Mtl', 'Meshestrim21Mtl'): MATS[m]['alphaMode'] = 'OPAQUE'
    MATS.update({k: MATS[f'Meshes{v}1Mtl'] for k, v in dict(Tyre='wheel4', Rim='wheel4', Tail='underbody', Head='underbody').items()}); PICS['Badge'] = nismo.badges()
if car == 'nascar': MATS.update({k: MATS['car_body_1'] for k in ('paint', 'Tail', 'Head', 'Grille', 'Trim', 'Banner', 'Wheel')}, Tyre=MATS['rubber_0'], Hub=MATS['orig_19_-_Default'], Pipe=MATS['Side_Pipes'], Strip=MATS[''], Edge=MATS['MainGlass'], EdgeS=MATS['GLASS_side_window'])
if car == 'gtd': MATS.update({k: MATS[f'Material.{v}'] for k, v in dict(CarbonIn='006', Tyre='032', Hat='032', Cap='032', Disc='034', Beam='041', Shell='041', Reverse='041').items()})
if car == 'viper': MATS['chassis']['alphaMode'] = 'OPAQUE'; MATS['internal'].pop('emissiveTexture')
if car == 'charger': MATS.update(Tyre=MATS['dueleratnik.001'], Disc=MATS['Brake_Disc.002'])
if car == 'explorer': PICS['paint'] = painted()
images, data, parts, mats, made = [], [], [], {}, {}
def picture(i):
    im = gltf['images'][gltf['textures'][i]['source']]; v = gltf['bufferViews'][im['bufferView']]
    return np.array(Image.open(io.BytesIO(blob[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']])).convert('RGBA'))
def stencil(k):
    """The Mustang's badges come as a black horse on a green card, and pale letters with a horn on a white one: only the horse is kept, and the word is written anew."""
    from PIL import ImageDraw, ImageFont
    a = np.array(Image.fromarray(picture(MATS['Material.023' if k == 'Pony' else 'Material.027']['pbrMetallicRoughness']['baseColorTexture']['index'])).convert('RGB').resize((1024, 512), Image.BICUBIC)).astype(float)
    if k == 'Pony': see = 1 - np.clip((a[..., 1] - np.maximum(a[..., 0], a[..., 2]) - 9) / 14, 0, 1); from scipy.ndimage import gaussian_filter; see = np.clip((gaussian_filter(see, 2.2) - .5) * 3 + .5, 0, 1)  # smooth edges, not steps
    else:
        see = np.zeros((512, 1024)); big = Image.new('L', (1600, 400)); ImageDraw.Draw(big).text((40, 40), 'AIRBAG', 255, ImageFont.truetype(next(f for f in ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf') if os.path.exists(f)), 240))
        x0, x1, y0, y1 = 166, 408, 386, 432; see[y0:y1, x0:x1] = np.array(big.crop(big.getbbox()).resize((x1 - x0, y1 - y0), Image.LANCZOS)) / 255
    return np.dstack([np.full((512, 1024, 3), 255.), see * 255]).round().astype(np.uint8)
def image(a, alpha=False, quality=88, most=1024):
    if a.shape[0] == 4096 and car == 'nascar':  # the livery, once for everything that wears it
        if 'big' not in made: b = io.BytesIO(); Image.fromarray(a[..., :3]).resize((3072, 3072), Image.LANCZOS).save(b, 'WEBP', quality=86, method=6); images.append(b.getvalue()); made['big'] = len(images) - 1
        return made['big']
    p = Image.fromarray(a if alpha else a[..., :3]); p.thumbnail((most, most)); b = io.BytesIO(); p.save(b, 'WEBP', quality=quality, method=6, lossless=max(p.size) <= 64); b = b.getvalue()
    if b not in images: images.append(b)
    return images.index(b)
linear = lambda v: np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
def material(name):
    m = MATS.get(name, {}); p = m.get('pbrMetallicRoughness', {}); x = m.get('extensions', {}); r = {}; role = CONF['roles'].get(name)
    c = list(p.get('baseColorFactor', [1, 1, 1, 1])); metal, rough = p.get('metallicFactor', 1), p.get('roughnessFactor', 1)
    if m.get('alphaMode') == 'BLEND' and c[3] < .97: r['alpha'] = c[3]
    if 'metallicRoughnessTexture' in p: q = picture(p['metallicRoughnessTexture']['index']).reshape(-1, 4).mean(0) / 255; rough *= q[1]; metal *= q[2]
    if 'emissiveFactor' in m: r['glow'] = [round(v * min(3, x.get('KHR_materials_emissive_strength', {}).get('emissiveStrength', 1)), 3) for v in m['emissiveFactor']]
    if x.get('KHR_materials_clearcoat', {}).get('clearcoatFactor', 0) > .5: r['coat'] = 1
    if x.get('KHR_materials_specular', {}).get('specularFactor', 1) < .2: r['dull'] = 1
    t = p.get('baseColorTexture'); n = m.get('normalTexture'); rep = lambda t: t.get('extensions', {}).get('KHR_texture_transform', {}).get('scale', [1, 1])
    if t and (role not in ('cluster', 'screen', 'paint', 'glass', 'lens') or car in ('nascar', 'viper', 'charger') and role == 'paint'):
        a = picture(t['index'])
        if car == 'nascar' and name == 'Edge': a = a.copy(); a[400:556, 105:920, 3] = 0  # the black band under the sun strip hides half the road from the seat
        see = m.get('alphaMode', 'OPAQUE') != 'OPAQUE'; A = a[..., 3]
        if np.ptp(A) < 20 and see and A.mean() < 250: r['alpha'] = float(A.mean() / 255)
        cut = see and np.ptp(A) >= 20
        if not cut and a[..., :3].std((0, 1)).max() < 1.5: c[:3] = (np.array(c[:3]) * linear(a[..., :3].mean((0, 1)) / 255)).tolist()  # one flat colour
        else:
            r['map'] = image(a, cut, most={'viper': 2048, 'charger': 3072}.get(car, 1024) if role == 'paint' else 1024); r['repeat'] = rep(t)
            if cut: r['cut'] = 1
    if n and not n.get('texCoord'):
        a = picture(n['index'])
        if a[..., :2].std((0, 1)).max() > 1.5: r['bump'] = image(a, quality=92); r['bumpRepeat'] = rep(n)
    r.update(color=[round(float(v), 4) for v in c[:3]], metal=round(float(metal), 3), rough=round(float(rough), 3))
    if car == 'gtd' and name in ('Pony', 'Airbag'): r.update(map=image(stencil(name), True), repeat=[1, 1], cut=1)
    if name in PICS: r.update(map=image(PICS[name], most=2048 if car == 'explorer' else 1024), repeat=[1, 1])
    if role: r['role'] = role
    if car == 'rx7' and not role and not any(k in name.lower() for k in ('chrome', 'mirror', 'rim_')): r['rough'] = max(r['rough'], .28 if name.startswith('ext') else .5)  # the file leaves most stickers and buttons mirror smooth
    r.update(CONF['fix'].get(name, {})); return r

def split(P, N, U, most):
    """Cuts long triangles in half until every edge is short enough to carry smooth baked shading."""
    done = []
    for _ in range(12):
        E = np.linalg.norm(P - np.roll(P, -1, 1), axis=2); k = E.argmax(1); big = E.max(1) > most
        done.append((P[~big], N[~big], U[~big]))
        if not big.any(): break
        k = k[big]; ix = (k[:, None] + np.arange(3)) % 3; r = np.arange(len(k))[:, None]; P, N, U = P[big][r, ix], N[big][r, ix], U[big][r, ix]
        half = lambda A: (lambda m: (np.stack([A[:, 0], m, A[:, 2]], 1), np.stack([m, A[:, 1], A[:, 2]], 1)))((A[:, 0] + A[:, 1]) / 2)
        P, N, U = (np.concatenate(half(A)) for A in (P, N, U))
    return tuple(np.concatenate([d[i] for d in done]) for i in range(3))

# Soft shadowing where surfaces meet, baked by Cycles into every corner of every triangle.
SEE = ('glass', 'lens', 'cluster', 'screen'); keys = [k for k in sorted(G) if k[0] in ('body', 'steering', 'wing', 'kit')]
for k in keys: G[k] = [split(*(np.concatenate([t[i] for t in G[k]]) for i in range(3)), CONF['edge'] / S)]
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
solid = [k for k in keys if CONF['roles'].get(k[1]) not in SEE and len(G[k][0][0])]; allP = np.concatenate([G[k][0][0] for k in solid]); allN = np.concatenate([G[k][0][1] for k in solid]); T = len(allP)
me = bpy.data.meshes.new('all'); me.from_pydata([], [], []); me.vertices.add(T * 3); me.vertices.foreach_set('co', allP.reshape(-1)); me.loops.add(T * 3); me.loops.foreach_set('vertex_index', np.arange(T * 3)); me.polygons.add(T); me.polygons.foreach_set('loop_start', np.arange(T) * 3)
me.update(calc_edges=True); me.normals_split_custom_set(allN.reshape(-1, 3).tolist()); me.color_attributes.new('ao', 'FLOAT_COLOR', 'CORNER'); me.color_attributes.active_color_index = 0
o = bpy.data.objects.new('all', me); sc = bpy.context.scene; sc.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True); m = bpy.data.materials.new('m'); me.materials.append(m)
sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.world = sc.world or bpy.data.worlds.new('w'); sc.world.light_settings.distance = .7 / S
bpy.ops.object.bake(type='AO', target='VERTEX_COLORS'); a = np.empty(T * 12, np.float32); me.color_attributes['ao'].data.foreach_get('color', a); a = a.reshape(-1, 4)[:, 0]
_, inv = np.unique(np.concatenate([np.round(allP.reshape(-1, 3) * 2000), np.round(allN.reshape(-1, 3) * 4)], 1), axis=0, return_inverse=True); inv = inv.ravel(); a = (np.bincount(inv, a) / np.bincount(inv))[inv]  # same spot, same shade
AO, at = {}, 0
for k in solid: n3 = len(G[k][0][0]) * 3; AO[k] = a[at:at + n3]; at += n3
print('@ shading', T, 'triangles, mean', a.mean())

at = 0
def put(a):
    global at
    b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; at += len(b); data.append(b); return o
for (g, mat), l in sorted(G.items()):
    P, N, U = (np.concatenate([t[i] for t in l]) for i in range(3))
    if not len(P): continue
    mats.setdefault(mat, material(mat)); X = turn((P - centre[g]) * S).reshape(-1, 3); Q = turn(N).reshape(-1, 3); U = U.reshape(-1, 2); shade = AO.get((g, mat), np.ones(len(X))); role = mats[mat].get('role')
    if car == 'nismo' and role == 'paint': shade = np.clip(shade * 1.6, .72, 1)  # its panels touch what lies under them, which would bake as smudges
    for mt, k in [(mat, slice(None))]:
        x, q, u = X, Q, U.copy()
        if role in ('cluster', 'screen'):  # flat 0-1 picture coordinates, so the game can draw on them
            lo, hi = x.min(0), x.max(0); u = np.stack([(x[:, 0] - lo[0]) / (hi[0] - lo[0]), (x[:, 1] - lo[1]) / (hi[1] - lo[1])], 1); print('@', role, 'size', hi - lo)
        else: u[:, 1] = 1 - u[:, 1]; u -= np.floor(u.reshape(-1, 3, 2).min(1)).repeat(3, 0)  # Blender counts up from the bottom of a picture
        lo, hi = x.min(0), x.max(0); size = np.maximum(hi - lo, 1e-6)
        rows = np.concatenate([np.round((x - lo) / size * 65535), np.round(q * 126), np.round(u * 4096), np.round(shade[k] * 31)[:, None]], 1).astype(np.int64)
        rows, inv = np.unique(rows, axis=0, return_inverse=True); inv = inv.reshape(-1, 3); inv = inv[(inv[:, 0] != inv[:, 1]) & (inv[:, 1] != inv[:, 2]) & (inv[:, 0] != inv[:, 2])]
        part = dict(group=g, mat=mt, lo=[float(v) for v in lo], size=[float(v) for v in size], verts=len(rows), tris=len(inv))
        part['pos'] = put(np.concatenate([rows[:, :3], np.zeros((len(rows), 1), int)], 1).astype('<u2')); part['nor'] = put(np.concatenate([rows[:, 3:6], np.minimum(127, rows[:, 8:9] * 4 + 3)], 1).astype('i1'))
        if 'map' in mats[mt] or 'bump' in mats[mt] or role in ('cluster', 'screen'): part['uv'] = put((rows[:, 6:8] / 4096).astype('<f4'))
        part['wide'] = len(rows) > 65535; part['idx'] = put(inv.astype('<u4' if part['wide'] else '<u2')); parts.append(part)
pics = []
for b in images: pics.append([at, len(b)]); data.append(b + b'\0' * (-len(b) % 4)); at += len(b) + (-len(b) % 4)
def lean(e):
    """Some models have wheels that already lean in or out. Finds the real axle, so they can spin around it: the angle in radians and its height."""
    P = np.concatenate([t[0].reshape(-1, 3) for (g, m), l in G.items() if g == 'wheel' + e for t in l]); x, y, z = turn((P - centre['wheel' + e]) * S).T  # measured the way round the game sees it
    r = np.hypot(y, z); k = r > r.max() * .9; x, y, z = x[k], y[k], z[k]
    def cost(a, h):
        u = x * np.cos(a) + (y - h) * np.sin(a); q = np.hypot((y - h) * np.cos(a) - x * np.sin(a), z); b = np.round(u / .004).astype(int); b -= b.min(); n = np.bincount(b); return np.mean((q - (np.bincount(b, q) / np.maximum(n, 1))[b]) ** 2)
    a, h, da, dh = 0., 0., np.radians(1), .003
    for _ in range(6): _, a, h = min((cost(A, H), A, H) for A in a + da * np.arange(-5, 6) for H in h + dh * np.arange(-4, 5)); da /= 3; dh /= 3
    print('@ wheel', e, 'leans', round(float(np.degrees(a)), 2), 'degrees, axle', round(h * 1000, 1), 'mm'); return dict(lean=float(a), axle=float(h))
ends = {e: lean(e) | dict(radius=float((hi[2] - lo[2]) / 2 * S), width=float((hi[0] - lo[0]) * S), x=float((hi[0] + lo[0]) / 2 * S)) for e, (lo, hi) in tyre.items()}
head = json.dumps(dict(parts=parts, mats=mats, images=pics, steering=dict(at=[float(v) for v in turn((rc - origin) * S)], axis=[float(v) for v in axis]), front=ends['F'], rear=ends['R']), separators=(',', ':')).encode(); head += b' ' * (-(len(head) + 4) % 4)
open(out, 'wb').write(gzip.compress(struct.pack('<I', len(head)) + head + b''.join(data), 9, mtime=0))
print('@', car, 'scale', round(S, 4), 'tris', {g: sum(p['tris'] for p in parts if p['group'] == g) for g in centre}, 'parts', len(parts), 'pics', [p[1] // 1024 for p in pics], 'bytes', len(open(out, 'rb').read()))
print('@', json.loads(head)['steering'], ends)
