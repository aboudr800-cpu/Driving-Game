# Rims

`python export.py` cuts every face in `catalog.py` and writes it to `src/rims/<id>.bin`, with `src/rims/index.json` as the list of them. `python export.py duo-ten halo` does just those. Then `python check.py` looks for holes, turned faces, false light, zigzags, steps in the hollowed sides of the spokes and size, and `python check.py --depth duo-ten` cuts a face again at two other depths and compares it with the formula below. Needs Python 3.13 with `bpy scikit-image scipy matplotlib pillow pyfqmr`.

- `catalog.py`: the styles. `styles.py`: what a style can be (spokes or windows, shoulders, pockets, steps, tilted blades). `cnc.py`: cuts one, line by line. `export.py`: packs it.
- `quick.py`: pictures in two seconds each. `render.py`: slow, true ones.
- `parts.py`: barrel, tyre, bolts, brake disc, caliper. `make.py`: whole wheels for the old lab. `sizes.py`: the same in other diameters. `tex.py`: sidewall, tread and disc pictures.

## A face file

gzip of: length of the header (u32, little end first), the header as JSON, the numbers. In the header: `depth`, how far the hub lies under the outer end of the spokes; `p`, `r0`, `r1`, the curve in between; `usual`, the depths for a front and a rear rim; `deep`, the most that still looks right; `back`, the innermost metal at each radius; `swept`, it has a direction and must be mirrored on one side of the car; `signed`, there are letters on it, which must not be mirrored (no style is both); `valve`, on a closed face: radius and degrees from the top of the hole for the valve; `jump`, how much deeper the hollow in the sides of the spokes gets from one point to the next at most, in mm; `parts.face` with `pos` (u16 x4: `lo + v / 65535 * size`), `nor` (i16 x2, octahedron) and `idx`.

Metres, z out of the car, the front plane at z = 0, as on a 20 inch rim. The front follows `z(r) = -depth * (1 - t) ^ p`, `t = clamp((r - r0) / (r1 - r0), 0, 1)`, and every point keeps its height over that at its own radius, so another depth is exact: `z + (depth - other) * (1 - t) ^ p`. The hub is flat out to `r0` and never changes with the size of the rim.
