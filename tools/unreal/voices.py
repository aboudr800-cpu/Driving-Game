"""The voices of the casino's people: speaks tools/unreal/voices/lines.txt and packs it into unreal/Voices, where the game reads it, as voices.bin (MP3 pieces, one behind the other) and voices.txt (who, what, where in it, how long, the words).
Only needed when lines.txt changes; the packed files are in the repository.   python3 tools/unreal/voices.py <folder> [person ...]
<folder> has model.onnx (Kokoro-82M v1.0, by hexgrad, Apache 2.0; npm kokoro-q8-shards, its parts joined) and voices/*.bin (npm kokoro-js, Apache 2.0).   pip install onnxruntime numpy lameenc phonemizer-fork espeakng-loader
With names of people, or of single lines such as high:hard4, only these are spoken again, the others are taken over from the packed files."""
import multiprocessing, os, re, sys
import numpy as np, onnxruntime, lameenc, espeakng_loader
from phonemizer.backend.espeak.wrapper import EspeakWrapper
EspeakWrapper.set_library(espeakng_loader.get_library_path()); EspeakWrapper.set_data_path(espeakng_loader.get_data_path())
from phonemizer.backend import EspeakBackend

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'voices'); PACK = os.path.join(HERE, '../../../unreal/Voices'); RATE = 24000
# What the model knows, in the order of its own list (config.json of Kokoro-82M).
KNOWN = {'$': 0, ';': 1, ':': 2, ',': 3, '.': 4, '!': 5, '?': 6, '—': 9, '…': 10, '"': 11, '(': 12, ')': 13, '“': 14, '”': 15, ' ': 16, '\u0303': 17, 'ʣ': 18, 'ʥ': 19, 'ʦ': 20, 'ʨ': 21, 'ᵝ': 22, '\uAB67': 23, 'A': 24, 'I': 25, 'O': 31, 'Q': 33, 'S': 35, 'T': 36, 'W': 39, 'Y': 41, 'ᵊ': 42, 'a': 43, 'b': 44, 'c': 45, 'd': 46, 'e': 47, 'f': 48, 'h': 50, 'i': 51, 'j': 52, 'k': 53, 'l': 54, 'm': 55, 'n': 56, 'o': 57, 'p': 58, 'q': 59, 'r': 60, 's': 61, 't': 62, 'u': 63, 'v': 64, 'w': 65, 'x': 66, 'y': 67, 'z': 68, 'ɑ': 69, 'ɐ': 70, 'ɒ': 71, 'æ': 72, 'β': 75, 'ɔ': 76, 'ɕ': 77, 'ç': 78, 'ɖ': 80, 'ð': 81, 'ʤ': 82, 'ə': 83, 'ɚ': 85, 'ɛ': 86, 'ɜ': 87, 'ɟ': 90, 'ɡ': 92, 'ɥ': 99, 'ɨ': 101, 'ɪ': 102, 'ʝ': 103, 'ɯ': 110, 'ɰ': 111, 'ŋ': 112, 'ɳ': 113, 'ɲ': 114, 'ɴ': 115, 'ø': 116, 'ɸ': 118, 'θ': 119, 'œ': 120, 'ɹ': 123, 'ɾ': 125, 'ɻ': 126, 'ʁ': 128, 'ɽ': 129, 'ʂ': 130, 'ʃ': 131, 'ʈ': 132, 'ʧ': 133, 'ʊ': 135, 'ʋ': 136, 'ʌ': 138, 'ɣ': 139, 'ɤ': 140, 'χ': 142, 'ʎ': 143, 'ʒ': 147, 'ʔ': 148, 'ˈ': 156, 'ˌ': 157, 'ː': 158, 'ʰ': 162, 'ʲ': 164, '↓': 169, '→': 171, '↗': 172, '↘': 173, 'ᵻ': 177}
SMALL = 'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen'.split()
def spelled(n): return SMALL[n] if n < 20 else ('twenty', 'thirty')[n // 10 - 2] + ('-' + SMALL[n % 10] if n % 10 else '')
RED = {1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36}


def lines():
    """Everything that is said: person, what, words, how it is spoken; and who has which voice."""
    voice, who, out, other = {}, [], [], {}
    for line in open(os.path.join(HERE, 'lines.txt'), encoding='utf-8'):
        line = line.strip()
        if not line or line[0] == '#': continue
        if line.startswith('voice '): _, p, v, s = line.split(); voice[p] = (v, float(s)); continue
        if line.startswith('say '): _, p, w, t = line.split(' ', 3); a, b = t.split(' | '); other[p, w, a] = b; continue
        if line[0] == '[': who = line[1:-1].split(); continue
        what, words, *said = [p.strip() for p in line.split('|')]; many = re.search(r'\{(\d+)\.\.(\d+)\}', what)
        for n in range(int(many[1]), int(many[2]) + 1) if many else [None]:
            put = lambda t: t if n is None else t.replace('{n}', spelled(n)).replace('{N}', spelled(n).capitalize())
            out += [(p, what if n is None else what.replace(many[0], str(n)), put(words), put(said[0] if said else words)) for p in who]
    for n in range(37): # the number, its colour, and odd or even, as a croupier calls it
        name = spelled(n).capitalize(); two = ('Zero. Green.', 'And it\'s zero!') if n == 0 else (f'{name}. {"Red" if n in RED else "Black"}, {"odd" if n % 2 else "even"}.', f'Number {spelled(n)}, {"red" if n in RED else "black"}.')
        out += [('roulette', f'number{n}', t, t) for t in two]
    return voice, [(p, w, t, other.get((p, w, t), s)) for p, w, t, s in out]


def phones(text, british, cache={}):
    """As the model was taught them: espeak's, with the few signs it writes differently."""
    lang = 'en-gb' if british else 'en-us'
    if lang not in cache: cache[lang] = EspeakBackend(lang, preserve_punctuation=True, with_stress=True, tie='^')
    p = cache[lang].phonemize([text])[0].strip()
    for a, b in [('ʔˌn\u0329', 'tn'), ('ʔn\u0329', 'tn'), ('a^ɪ', 'I'), ('a^ʊ', 'W'), ('d^ʒ', 'ʤ'), ('e^ɪ', 'A'), ('t^ʃ', 'ʧ'), ('ɔ^ɪ', 'Y'), ('ə^l', 'ᵊl'), ('ʔ', 't'), ('ɬ', 'l'), ('ʲO', 'jO'), ('ʲQ', 'jQ'), ('\u0303', ''), ('r', 'ɹ'), ('x', 'k'), ('ç', 'k'), ('ɐ', 'ə'), ('ʲ', ''), ('\u0329', '')]: p = p.replace(a, b)
    if british: p = p.replace('e^ə', 'ɛː').replace('iə', 'ɪə').replace('ə^ʊ', 'Q')
    else: p = p.replace('o^ʊ', 'O').replace('ɜːɹ', 'ɜɹ').replace('ɜː', 'ɜɹ').replace('ɪə', 'iə').replace('ː', '')
    return ''.join(c for c in p.replace('^', '') if c in KNOWN)


def spoken(net, style, text, speed, british):
    ids = [KNOWN[c] for c in phones(text, british)]
    y = net.run(None, {'input_ids': np.array([[0, *ids, 0]], np.int64), 'style': style[min(len(ids), len(style) - 1)].astype(np.float32), 'speed': np.array([speed], np.float32)})[0].reshape(-1).astype(np.float64)
    # Quiet before and after goes, and every clip is as loud as the others while somebody speaks in it.
    n = RATE // 100; level = np.sqrt(np.convolve(y * y, np.ones(n) / n, 'same')); on = np.flatnonzero(level > level.max() * .03); a, b = max(0, on[0] - n), min(len(y), on[-1] + 4 * n); y, level = y[a:b], level[a:b]
    y = y * (.11 / np.sqrt(np.mean(y[level > level.max() * .2] ** 2))); y = np.where(np.abs(y) > .6, np.sign(y) * (.6 + .35 * np.tanh((np.abs(y) - .6) / .35)), y); fade = np.ones(len(y)); fade[:48] = np.linspace(0, 1, 48); fade[-n * 2:] = np.linspace(1, 0, n * 2); return y * fade


def mp3(y):
    e = lameenc.Encoder(); e.set_bit_rate(64); e.set_in_sample_rate(RATE); e.set_out_sample_rate(RATE); e.set_channels(1); e.set_quality(2); e.silence(); return bytes(e.encode((np.clip(y, -1, 1) * 32767).astype(np.int16).tobytes()) + e.flush())


def packed():
    try: blob = open(os.path.join(PACK, 'voices.bin'), 'rb').read(); return {(p, w, t): (blob[int(a):int(a) + int(n)], float(s)) for p, w, a, n, s, t in (l.rstrip('\n').split(' ', 5) for l in open(os.path.join(PACK, 'voices.txt'), encoding='utf-8'))}
    except FileNotFoundError: return {}


def one(job):
    global NET
    folder, (v, speed), said = job
    if 'NET' not in globals(): o = onnxruntime.SessionOptions(); o.intra_op_num_threads = 1; NET = onnxruntime.InferenceSession(os.path.join(folder, 'model.onnx'), o)
    y = spoken(NET, np.fromfile(os.path.join(folder, 'voices', v + '.bin'), np.float32).reshape(-1, 1, 256), said, speed, v[0] == 'b'); return mp3(y), len(y) / RATE


def main(folder, only):
    voice, all_ = lines(); had = packed() if only else {}; new = [l for l in all_ if l[0] in only or f'{l[0]}:{l[1]}' in only or l[:3] not in had]; blob, index = bytearray(), []
    with multiprocessing.Pool() as pool: had.update(zip([l[:3] for l in new], pool.imap(one, [(folder, voice[l[0]], l[3]) for l in new], 4)))
    for person, what, words, _ in all_: clip, long = had[person, what, words]; index.append(f'{person} {what} {len(blob)} {len(clip)} {long:.2f} {words}\n'); blob += clip
    open(os.path.join(PACK, 'voices.bin'), 'wb').write(blob); open(os.path.join(PACK, 'voices.txt'), 'w', encoding='utf-8', newline='\n').writelines(index); print(len(index), 'lines,', round(len(blob) / 1e6, 1), 'MB,', round(sum(float(i.split(' ')[4]) for i in index) / 60, 1), 'minutes')


if __name__ == '__main__': main(sys.argv[1], sys.argv[2:])
