"""Inside Unreal, for build.mjs: runs scripts as the Output Log would, one after the other up to the first that fails, and writes down how each went. What and where stands in RIDE_STEP."""
import json, os, sys, time, traceback
for S in json.loads(os.environ['RIDE_STEP']):
    sys.argv = [S['script'], *S['words']]; sys.path.insert(0, os.path.dirname(S['script'])); how = dict(ok=True); t = time.time()
    try: exec(compile(open(S['script'], encoding='utf-8').read(), S['script'], 'exec'), {'__file__': S['script'], '__name__': '__main__'})
    except SystemExit as e: how = dict(ok=e.code in (None, 0), error=f'it stopped by itself: {e.code}')
    except BaseException: how = dict(ok=False, error=traceback.format_exc()[-3000:])
    json.dump({**how, 'took': (time.time() - t) * 1000}, open(S['told'] + '.tmp', 'w', encoding='utf-8')); os.replace(S['told'] + '.tmp', S['told'])
    if not how['ok']: break
    try: import unreal; unreal.SystemLibrary.collect_garbage()  # what this one had open, before the next begins
    except Exception: pass
