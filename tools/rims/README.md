# Rims

`python make.py 0 1 FR` builds every rim in `catalog.py`, front and rear, as `.bin` files in a folder called `cat`. Needs Python 3.13 with `bpy scikit-image scipy pyfqmr matplotlib pillow`.

- `catalog.py`: the styles. `styles.py`: what a style can be. `cnc.py`: turns one into a mesh, bevel by bevel.
- `parts.py`: barrel, tyre, bolts, brake disc, caliper. `make.py` moves the brakes until nothing touches. `sizes.py`: other diameters. `tex.py`: sidewall, tread and disc pictures.

Not used by the game yet.
