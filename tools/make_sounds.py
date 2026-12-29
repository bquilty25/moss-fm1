#!/usr/bin/env python3
"""Packs the sounds in sounds/ into app/sounds.h (IMA ADPCM, 4 bit, 32 kHz). Needs numpy and scipy.
make_sounds.py [app/sounds.h]   sounds/map.json: {"0": {"file": "x.wav", "name": "BOOT"}, ...}, 152 sounds: 8 kicks, 12 per track, then the 24 extra ones (XTRA in app/presets.h)."""
import json, sys, wave
from math import gcd
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly
SR, HERE = 32000, Path(__file__).resolve().parents[1]
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "app/sounds.h"
WAVS = None
S = []
def trim(x, kick):
    """cuts the tail nobody hears (44 dB below the hit, 38 for a kick's), with a short fade"""
    e = np.sqrt(np.convolve(x ** 2, np.ones(256) / 256, 'same')); k = np.where(e > e.max() * 10 ** (-(38 if kick else 44) / 20))[0]
    n = min(len(x), int(k[-1]) + 320, 16000 if kick else 14400); y = x[:n].copy(); f = min(n // 3, 960); y[-f:] *= np.cos(np.linspace(0, np.pi / 2, f)) ** 2
    return y
for i, m in sorted(json.loads((HERE / "sounds/map.json").read_text()).items(), key=lambda q: int(q[0])):
    sr, x = wavfile.read(HERE / "sounds" / m["file"]); x = x.astype(float) / (np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1)
    x = x.mean(1) if x.ndim > 1 else x; g = gcd(sr, SR); x = resample_poly(x, SR // g, sr // g) if sr != SR else x
    x = trim(x / np.abs(x).max(), int(i) < 8); r = max(np.sqrt(np.mean(x[j:j + 960] ** 2)) for j in range(0, max(len(x) - 960, 1), 240))
    S.append((m["name"].upper()[:11], x * .92 * min(1, (.50 if int(i) < 8 else .32 if int(i) < 20 or int(i) in (128, 129) else .24) / r)))      # even loudness, so any sound fits any track
assert len(S) == 152

STEP = [7]
STEPS = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX = [-1,-1,-1,-1,2,4,6,8]
def enc(x, i0):
    pred, idx, out, dec = 0, i0, [], []
    for v in x:
        st = STEPS[idx]; d = v - pred; c = 0
        if d < 0: c, d = 8, -d
        if d >= st: c |= 4; d -= st
        if d >= st >> 1: c |= 2; d -= st >> 1
        if d >= st >> 2: c |= 1
        diff = (st >> 3) + (st if c & 4 else 0) + ((st >> 1) if c & 2 else 0) + ((st >> 2) if c & 1 else 0)
        pred = max(-32768, min(32767, pred - diff if c & 8 else pred + diff)); idx = max(0, min(88, idx + IDX[c & 7]))
        out.append(c); dec.append(pred)
    return out, np.array(dec)
blob, meta, worst = bytearray(), [], 99
for name, x in S:
    xi = np.round(x * 32767).astype(int).tolist()
    if len(xi) & 1: xi.append(0)
    best = min(((lambda c, d: (np.sum((d - np.array(xi[:200])) ** 2), i))(*enc(xi[:200], i)) for i in range(0, 80, 6)))
    codes, dec = enc(xi, best[1]); err = dec - np.array(xi)
    snr = 10 * np.log10(np.sum(np.array(xi, float) ** 2) / np.sum(err.astype(float) ** 2)); worst = min(worst, snr)
    off = len(blob); blob += bytes(codes[i] | codes[i + 1] << 4 for i in range(0, len(codes), 2))
    n = len(xi); w = np.array_split(np.abs(x), 96); pk = np.array([np.max(a) if len(a) else 0 for a in w])
    meta.append((name, off, n, best[1], [int(v) for v in np.round(np.clip(pk, 0, 1) ** .7 * 63)]))
    c = np.sum(np.abs(np.fft.rfft(x)) * np.fft.rfftfreq(len(x), 1 / SR)) / np.sum(np.abs(np.fft.rfft(x)))
    print(f"{name:11s} {len(x)/SR:5.2f}s centro {c:6.0f}Hz snr {snr:5.1f}dB")
    if WAVS:
        WAVS.mkdir(parents=True, exist_ok=True)
        with wave.open(str(WAVS / f"{len(meta)-1:02d}_{name}.wav"), "wb") as f:
            f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes(dec.astype('<i2').tobytes())
L = ["/* Made by tools/make_sounds.py from the files in sounds/. Do not edit by hand. */", "#pragma once", "#include <stdint.h>",
     "#define N_SOUNDS 152", "typedef struct { const char *name; uint32_t off, n; uint8_t idx0; uint8_t peak[96]; } sound_t;",
     "static const int16_t ADPCM_STEP[89] = {" + ",".join(map(str, STEPS)) + "};",
     "static const sound_t SOUNDS[N_SOUNDS] = {"]
L += [f' {{"{n}",{o},{c},{i},{{{",".join(map(str, p))}}}}},' for n, o, c, i, p in meta] + ["};", f"static const uint8_t SOUND_DATA[{len(blob)}] = {{"]
L += [",".join(map(str, blob[i:i + 64])) + "," for i in range(0, len(blob), 64)] + ["};"]
OUT.write_text("\n".join(L) + "\n")
print(f"totale {len(blob)/1024:.0f} KB, snr minimo {worst:.1f} dB")
