// Runs inside the game's page, before the game does (game.mjs puts it there). It gives the game a clock that only moves when told to, the same dice every time, a way to stand
// anywhere in any weather, and a way to exchange a shader's text for another one while everything else stays exactly as it is.
(() => {
  const raf = requestAnimationFrame.bind(window), real = performance.now.bind(performance), rest = ms => new Promise(r => setTimeout(r, ms)); let held = null, clock = 0, seed = 1;
  const dice = () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; Math.random = dice;
  window.requestAnimationFrame = f => held ? (held.push(f), 0) : raf(f);

  // Every shader's text passes through here. `swaps` holds [the text the game asks for -> the text it gets] for each set of shaders by name; 'now' is the game's own.
  const sources = new Set(), swaps = { now: null }; let wear = 'now'; const source = WebGL2RenderingContext.prototype.shaderSource;
  WebGL2RenderingContext.prototype.shaderSource = function (s, text) { sources.add(text); const w = swaps[wear]; return source.call(this, s, (typeof w === 'function' ? w(text) : w?.get(text)) ?? text); };

  let none; const NONE = () => none ??= Object.assign(new (Object.getPrototypeOf(ride.post.copy.material.constructor))(), { visible: false });
  const cmp = window.cmp = { sources, swaps, real, rest, log: [], on: {}, // on: what else to do when a set is put on

    // From here on nothing moves by itself.
    hold() { held = []; clock = real(); performance.now = () => clock; seed = 1; },
    step(dt = 1 / 60, n = 1) { for (let i = 0; i < n; i++) { clock += dt * 1000; const now = held; held = []; for (const f of now) f(clock); } },
    // Puts the car on the road and the camera where the shot wants it. at: point of the road; lat: metres from its middle; eye and to: metres right, up and back from the car, on the road's own ground.
    async place({ at, tunnel, lat = 5, speed = 0, hour = 15, sky = 'clear', wet, white, view = 'chase', eye, to, fov, blur, settle = 3, lights = 'auto', turn = 0 }) {
      const { car, world, rig, weather, camera, stage, set, post } = ride; if (tunnel !== undefined) { const t = world.tunnels[tunnel]; at = Math.round(t.from + (t.to - t.from) * .5); }
      if (document.getElementById('menu').hidden === false) document.getElementById('drive').click(); weather.hour = hour; weather.minutes = 0; weather.choose(sky, true); if (wet !== undefined) weather.wet = wet; if (white !== undefined) weather.white = white; weather.now0 = sky; set.lights = lights; set.blur = blur ?? 0; set.shake = 0;
      const p = world.spawn(at, lat); if (turn) p.yaw += turn; if (speed) car.launch(p, speed); else car.place(p); rig.view = Math.max(0, ['chase', 'cockpit', 'hood'].indexOf(view)); rig.fresh = true; this.follow ??= rig.update; const { V3 = camera.position.constructor } = this;
      rig.update = eye ? (dt, c, body) => { const f = new V3(0, 0, -1).applyQuaternion(body.quaternion).setY(0).normalize(), r = new V3(-f.z, 0, f.x), q = v => { const o = body.position.clone().addScaledVector(r, v[0]).addScaledVector(f, -v[2]); o.y = world.sample(body.position.x, body.position.z).h + v[1]; return o; };
        camera.position.copy(q(eye)); if (eye[3]) camera.position.y = world.sample(camera.position.x, camera.position.z).h + eye[1]; camera.up.set(0, 1, 0); camera.lookAt(q(to)); const want = fov ?? 50; if (camera.fov !== want) { camera.fov = want; camera.updateProjectionMatrix(); } } : this.follow;
      for (let i = 0, ok = 0; i < 4000 && ok < 3; i++) { ok = stage.follow(car.pos, 40) ? ok + 1 : 0; await rest(i % 5 ? 0 : 5); } // all the scenery round the new place, before the clock goes on
      post.fresh = true; this.step(1 / 60, settle); car.vel.length(); return `${at} ${car.pos.x.toFixed(0)},${car.pos.z.toFixed(0)}`;
    },
    tick(ms) { clock += ms; },
    // What the shadows do while the angle of view changes, seen by a camera that does not: the maps are drawn for each angle in `list`, the picture always at the first one.
    crawl(list) { const { renderer: r, camera: c, scene, post } = ride, was = c.fov, out = []; let before = null; const at = f => { c.fov = f; c.near = .3; c.far = 40000; c.updateProjectionMatrix(); };
      for (const f of list) { this.tick(20); at(f); r.setRenderTarget(post.scene); r.render(scene, c); at(list[0]); r.shadowMap.autoUpdate = false; r.setRenderTarget(post.scene); r.render(scene, c); post.finish(0, 1, c); const p = this.grab(); r.shadowMap.autoUpdate = true; if (before) { const { picture, ...n } = this.diff(before, p); out.push({ fov: f, ...n }); } before = p; } c.fov = was; c.updateProjectionMatrix(); return { out, last: before }; },
    // The same moment once more. What is drawn is what was drawn, unless a shader or a setting was changed in between.
    again() { this.step(0); },
    // Which set of shaders the materials wear. Those of a set stay built, so going back and forth costs nothing after the first time.
    wear(name) { wear = name; this.on[name]?.(); const seen = new Set(); ride.scene.traverse(o => { for (const m of [o.material].flat()) if ((m?.isMeshStandardMaterial || m?.isMeshBasicMaterial) && !seen.has(m)) { seen.add(m); m.key0 ??= m.customProgramCacheKey; m.customProgramCacheKey = name === 'now' ? m.key0 : () => m.key0() + '|' + name; m.needsUpdate = true; } }); return seen.size; },
    // The picture on the screen, straight after it was drawn.
    grab() { const gl = ride.renderer.getContext(), w = gl.drawingBufferWidth, h = gl.drawingBufferHeight, a = new Uint8Array(w * h * 4); gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, a); ride.renderer.resetState(); return { w, h, a }; },
    png({ w, h, a }) { const c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d'), d = x.createImageData(w, h); for (let y = 0; y < h; y++) d.data.set(a.subarray((h - 1 - y) * w * 4, (h - y) * w * 4), y * w * 4); for (let i = 3; i < d.data.length; i += 4) d.data[i] = 255; x.putImageData(d, 0, 0); return c.toDataURL('image/png').split(',')[1]; },
    // How far two pictures are apart: how many pixels, the furthest, the average; and a picture of it, eight times as strong.
    diff(p, q, gain = 8) { let n = 0, big = 0, far = 0, sum = 0, tone = 0; const out = new Uint8Array(p.a.length), all = p.a.length / 4; for (let i = 0; i < p.a.length; i += 4) { let d = 0; for (let k = 0; k < 3; k++) { const e = Math.abs(p.a[i + k] - q.a[i + k]); d = Math.max(d, e); sum += e; tone += q.a[i + k] - p.a[i + k]; out[i + k] = Math.min(255, e * gain); } if (d) n++; if (d > 4) big++; far = Math.max(far, d); }
      return { pixels: n, over4: big, most: far, mean: +(sum / all / 3).toFixed(4), tone: +(tone / all / 3).toFixed(4), of: all, picture: { w: p.w, h: p.h, a: out } }; },
    // Several pictures side by side with a word over each, as one jpg.
    sheet(list, title = '') { const c = document.createElement('canvas'), { w, h } = list[0][1], top = 26; c.width = w * list.length; c.height = h + top; const x = c.getContext('2d'); x.fillStyle = '#111'; x.fillRect(0, 0, c.width, c.height); x.fillStyle = '#fff'; x.font = '15px sans-serif';
      list.forEach(([word, p], i) => { const d = x.createImageData(w, h); for (let y = 0; y < h; y++) d.data.set(p.a.subarray((h - 1 - y) * w * 4, (h - y) * w * 4), y * w * 4); for (let k = 3; k < d.data.length; k += 4) d.data[k] = 255; x.putImageData(d, i * w, top); x.fillText((i ? '' : title + '   ') + word, i * w + 8, 18); }); return c.toDataURL('image/jpeg', .95).split(',')[1]; },
    // The text of a shader, made to say how many pictures it looked up for each pixel instead of what colour it is.
    counting: text => { if (!text.includes('out highp vec4 pc_fragColor;')) return text; const mark = [...text.slice(0, 9000).matchAll(/^precision highp \w+;$/gm)].at(-1)[0], last = text.lastIndexOf('}');
      return (text.slice(0, last) + 'pc_fragColor = vec4(1024. + cN, 777., 0., 1.); }').replace(/\btexture2D\s*\(/g, 'cTex(').replace(/\btextureGrad\s*\(/g, 'cGrad(').replace(mark, mark + '\nfloat cN = 0.; vec4 cTex(highp sampler2D t, vec2 p) { cN += 1.; return texture(t, p); } vec4 cTex(highp sampler2D t, vec2 p, float b) { cN += 1.; return texture(t, p, b); } vec4 cGrad(highp sampler2D t, vec2 p, vec2 x, vec2 y) { cN += 1.; return textureGrad(t, p, x, y); }'); },
    // Look-ups for each pixel of the materials that `counting` was put to, averaged over the picture.
    reads() { this.world(); const { renderer: r, post } = ride, { width: w, height: h } = post.scene, a = new Uint16Array(w * h * 4); r.readRenderTargetPixels(post.scene, 0, 0, w, h, a); let n = 0, sum = 0, most = 0; for (let i = 0; i < a.length; i += 4) { const e = a[i] >> 10 & 31, v = (1 + (a[i] & 1023) / 1024) * 2 ** (e - 15); if (v >= 1024 && a[i + 1] === 0x6212) { n++; sum += v - 1024; most = Math.max(most, v - 1024); } } return { pixels: n, share: +(n / w / h).toFixed(3), each: n ? +(sum / n).toFixed(2) : 0, most }; },
    // Time for one material alone: everything else is hidden, and what an empty picture takes is taken away.
    alone(materials, n = 3) { const was = []; ride.scene.traverse(o => { if (o.material && o.visible && ![o.material].flat().some(m => materials.includes(m))) { was.push([o, o.material]); o.material = NONE(); } }); const t = []; for (let i = 0; i < n; i++) t.push(this.world()); for (const [o, m] of was) o.material = m; return Math.min(...t); },
    sync() { const gl = ride.renderer.getContext(); gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4)); ride.renderer.resetState(); },
    // The world alone, as the game draws it into its own picture: no shadows, reflections or finishing. Returns ms.
    world(near = .3) { const { renderer: r, scene, camera, post } = ride, auto = r.shadowMap.autoUpdate; camera.near = near; camera.far = 40000; camera.updateProjectionMatrix(); r.shadowMap.autoUpdate = false; this.sync(); const t = real(); r.setRenderTarget(post.scene); r.render(scene, camera); this.sync(); const ms = real() - t; r.shadowMap.autoUpdate = auto; return ms; },
    // Six frames in a row, as the paint's reflection is finished anew every third. Milliseconds for one.
    six() { this.sync(); const t = real(); this.step(1 / 60, 6); this.sync(); return (real() - t) / 6; },
    whole(dt = 0) { this.sync(); const t = real(); this.step(dt); this.sync(); return real() - t; },
  };
})();
