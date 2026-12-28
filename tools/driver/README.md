# The racing driver

These scripts turn the driver model (credited in CREDITS.md) into `src/models/driver.bin` and `src/seats.json`. They need Python with numpy, scipy, Pillow and bpy, and are run from one working folder that holds the downloaded model as `d.glb`.

1. `ext.py` pulls the helmeted figure out of the model, `slim.py` thins it out, `smooth.py` evens the cloth and shapes the cuffs.
2. `skel.py` holds the joints, `weigh.py` ties the cloth to them, `pose.py` moves them.
3. `rims.py` measures each car's steering wheel, `pedals.py` its pedals, and `seat.py` sits the driver down. `knees.py` finds where the knees fit best.
4. `grip.py` closes the hands round the rim, `cup.py` shapes the palms to it.
5. `recolor.py` paints the suit black and white.
6. `export.py <driver.bin>` and `seats.py <seats.json>` write what the game loads. `seats.py` is run again when a car is added.
7. `paddle.py <paddles.json>` finds the shift paddles (`src/paddles.json`); run it before `seats.py`. Then `legs.py` and `addlegs.py <seats.json>` lift the knees clear of the seats and mirror the right hand's fingers to the left. `reach.py <seats.json>` works out only the paddle fingers again (then `addlegs.py`). `paddlefit.py <car> <travel> [nearer]` then fits them to the swing the paddles have in the game (1.6, or the car's own `travel` in `src/paddles.json`; `nearer` as it stands there too). Its result goes into `reach` in `src/seats.json`, mirrored for the left hand, and is what the game uses, so do not overwrite it with `reach.py`.
8. `gloves.py <driver.bin>` runs last, on the finished file: it draws the gloves on the shape of the hand, and evens the shoulders, the lettering and the back of the helmet. The colors a player can pick are in `src/driverLook.js`.
