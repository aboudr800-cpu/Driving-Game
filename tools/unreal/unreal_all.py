"""Everything inside Unreal, one after the other: materials, wheels, cars, plants, the menu's pictures, and the level to drive in. After prepare.mjs, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_all.py"            (the GT2 RS only)      or with other cars: ... unreal_all.py gt2rs m4"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); cars = sys.argv[1:] or ['gt2rs']
for script, more in (('unreal_materials.py', []), ('unreal_effects.py', []), ('unreal_beam.py', []), ('unreal_weather.py', []), ('unreal_wheels.py', []), ('unreal_cars.py', cars), ('unreal_plants.py', []), ('unreal_ui.py', []), ('unreal_phone.py', []), ('unreal_store.py', []), ('unreal_chassis.py', []), ('unreal_park.py', ['parts']), ('unreal_scene.py', ['damp', 'forest', '20290', cars[0]])):
    path = os.path.join(HERE, script); sys.argv = [path, *more]; exec(compile(open(path, encoding='utf-8').read(), path, 'exec'), {'__file__': path, '__name__': '__main__'})
