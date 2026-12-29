#!/usr/bin/env python3
"""Synthesizes the kicks and the modelled foley sounds in sounds/ (no recordings used). Needs numpy and scipy."""
import json, sys, wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt, fftconvolve
SR = 32000
OUT = Path(__file__).resolve().parents[1] / "sounds"
rng = np.random.default_rng(2611)

def T(d): return np.arange(int(d * SR)) / SR
def noise(d): return rng.standard_normal(int(d * SR))
def filt(x, lo=None, hi=None, order=2):
    if lo and hi: s = butter(order, [lo, min(hi, 15500)], 'bandpass', fs=SR, output='sos')
    elif lo: s = butter(order, lo, 'highpass', fs=SR, output='sos')
    else: s = butter(order, min(hi, 15500), 'lowpass', fs=SR, output='sos')
    return sosfilt(s, x)
def env(d, a, tau, p=1.0):
    t = T(d); return np.minimum(t / max(a, 1e-4), 1) * np.exp(-(np.maximum(t - a, 0) / tau) ** p)
def modal(d, modes, exc=None):
    """banco di modi (freq, tau, amp) colpito da un impulso, o dal rumore breve exc"""
    t = T(d); y = np.zeros(len(t))
    for f, tau, a in modes:
        y += a * np.exp(-t / tau) * np.sin(2 * np.pi * f * t + rng.uniform(0, .6))
    return y if exc is None else fftconvolve(y, exc)[:len(t)]
def grains(d, rate, shape, f, q, size=(.0008, .004), amp=(.2, 1)):
    """tanti piccoli urti (sabbia, foglie, semi): rate urti/s, shape(t 0..1) densita', f banda dei risonatori"""
    n = int(d * SR); y = np.zeros(n + SR // 4)
    for at in np.sort(rng.uniform(0, 1, int(rate * d))):
        dens = shape(at)
        if rng.uniform() > dens: continue
        tau = rng.uniform(*size); m = int(tau * 7 * SR) + 8; t = np.arange(m) / SR
        fr = np.exp(rng.uniform(np.log(f[0]), np.log(f[1])))
        g = np.exp(-t / tau) * ((1 - q) * rng.standard_normal(m) + q * np.sin(2 * np.pi * fr * t + rng.uniform(0, 6)))
        i = int(at * n); y[i:i + m] += g * rng.uniform(*amp) ** 1.6 * dens
    return y[:n]
def room(x, wet=.18, size=.09, hi=5000, tail=.12):
    ir = filt(noise(size * 3), 180, hi, 1) * np.exp(-T(size * 3) / (size * .45)); ir[:int(.003 * SR)] = 0
    ir /= np.sqrt(np.sum(ir ** 2)); x = np.concatenate([x, np.zeros(int(tail * SR))])
    return x + wet * fftconvolve(x, ir)[:len(x)]
def mix(*xs):
    y = np.zeros(max(map(len, xs)))
    for x in xs: y[:len(x)] += x
    return y
def at(x, s): return np.concatenate([np.zeros(int(s * SR)), x])
def norm(x): return x / (np.max(np.abs(x)) + 1e-9)
def sweep(d, f0, f1, tf, tau, a=.002):
    t = T(d); f = f1 + (f0 - f1) * np.exp(-t / tf)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * env(d, a, tau, 1.25)
def click(ms=2, lo=800, hi=6000): return filt(noise(.03), lo, hi) * np.exp(-T(.03) / (ms / 1000))

S = []
def add(name, x, peak=.92, fade=.02):
    x = np.asarray(x, float); x = filt(x, 25); x = norm(x)
    thr = np.where(np.abs(x) > .0035)[0]; x = x[:thr[-1] + 1]
    k = min(int(fade * SR), len(x) // 3); x[-k:] *= np.linspace(1, 0, k) ** 2
    S.append((name, norm(x) * peak))

# 0 CASSA --- morbide, per il quattro quarti
add("CUORE", mix(sweep(.42, 105, 47, .028, .16, .003), .10 * filt(noise(.05), 200, 1400) * env(.05, .001, .010)))
add("TRONCO", mix(sweep(.36, 150, 54, .020, .12), .32 * modal(.2, [(212, .030, 1), (341, .018, .6), (560, .010, .4)]), .22 * click(1.6, 500, 3500)))
add("FELPA", mix(sweep(.46, 82, 43, .040, .19, .006), .16 * filt(noise(.12), 90, 600) * env(.12, .004, .030)))
add("TERRA", room(mix(sweep(.34, 120, 50, .018, .10), .35 * filt(grains(.16, 900, lambda u: np.exp(-u * 5), (300, 2600), .3), 200, 4200)), .14, .06, 2500))
# 1 TONFO
add("BARILE", room(mix(modal(.5, [(96, .13, 1), (143, .09, .55), (231, .05, .35), (377, .03, .2)]), .15 * click(2, 400, 3000)), .25, .10, 2400))
add("SCATOLA", room(mix(modal(.25, [(168, .045, 1), (263, .035, .8), (412, .022, .55), (690, .012, .4)]), .35 * filt(noise(.08), 300, 2800) * env(.08, .001, .014)), .15))
add("PORTA", room(mix(modal(.35, [(74, .08, 1), (118, .07, .8), (197, .035, .6), (318, .02, .35)]), .22 * click(3, 300, 2400), at(.16 * click(2, 900, 4200), .028)), .30, .12, 2600))
add("CUSCINO", mix(sweep(.26, 130, 72, .03, .07, .008), .5 * filt(noise(.2), 120, 900) * env(.2, .010, .040)))
# 2 RAMO --- al posto del rullante
def snap(): return mix(click(.9, 1400, 9000), at(.8 * click(.8, 1800, 11000), .006), at(.55 * click(1.4, 900, 7000), .0145),
                       .5 * modal(.09, [(930, .010, 1), (1710, .007, .8), (2640, .005, .6)]))
add("RAMO", room(mix(snap(), .3 * filt(grains(.16, 700, lambda u: np.exp(-u * 6), (1500, 7000), .3), 900)), .32, .11, 6000))
cl = [filt(noise(.05), 700, 5200) * np.exp(-T(.05) / .007) for _ in range(4)]
add("MANI", room(mix(cl[0], at(.8 * cl[1], .009), at(.9 * cl[2], .019), at(filt(noise(.16), 800, 4600) * np.exp(-T(.16) / .034), .027)), .38, .13, 5200))
add("GHIAIA", room(mix(grains(.20, 2600, lambda u: np.exp(-((u - .10) / .16) ** 2), (1100, 6500), .45), .35 * modal(.12, [(180, .018, 1), (266, .012, .5)])), .16, .06))
add("TESSUTO", room(mix(filt(noise(.22), 500, 7000) * env(.22, .012, .030), .7 * at(filt(noise(.06), 900, 9000) * np.exp(-T(.06) / .006), .020)), .20, .08))
# 3 LEGNO
add("NOCCA", room(mix(modal(.16, [(415, .022, 1), (687, .016, .7), (1130, .009, .5)]), .3 * click(1, 900, 5000)), .24, .09))
add("CLAVE", room(modal(.22, [(1180, .036, 1), (2065, .018, .32), (3390, .008, .2)]), .22, .10))
add("BASTONE", room(mix(modal(.12, [(760, .014, 1), (1490, .010, .8), (2380, .007, .5)]), at(.35 * modal(.08, [(810, .010, 1), (1560, .007, .7)]), .021)), .22, .08))
add("NOCE", room(mix(modal(.1, [(1620, .008, 1), (2730, .006, .8), (590, .014, .6)]), .4 * click(.8, 2000, 10000)), .25, .07))
# 4 FOGLIE --- charleston chiuso
add("FOGLIA", filt(grains(.11, 5200, lambda u: np.exp(-u * 5), (3200, 12000), .25, (.0004, .0016)), 2200))
add("CARTA", filt(mix(noise(.09) * env(.09, .002, .016), .8 * grains(.10, 2600, lambda u: np.exp(-u * 4), (2500, 9000), .4)), 2800, 13000))
add("SPILLO", mix(modal(.07, [(6900, .010, 1), (9400, .007, .7), (11800, .005, .5)]), .7 * filt(noise(.04), 6000) * env(.04, .0005, .006)))
add("BRINA", filt(grains(.14, 3400, lambda u: np.exp(-u * 4), (5200, 14000), .75, (.0008, .0035)), 4200))
# 5 SABBIA --- charleston aperto
add("SABBIA", filt(grains(.42, 7000, lambda u: min(u / .04, 1) * np.exp(-u * 3.6), (2600, 11000), .2, (.0004, .0018)), 1900))
add("ONDA", filt(noise(.62), 1500, 9500) * np.sin(np.pi * np.clip(T(.62) / .62, 0, 1) ** .55) ** 2)
add("VAPORE", filt(noise(.48), 4200, 14000) * env(.48, .006, .13))
add("ERBA", filt(grains(.40, 3000, lambda u: np.sin(np.pi * u ** .6) ** 1.5, (1700, 8000), .35, (.0008, .004)), 1300))
# 6 SEMI --- shaker
two = lambda a, b, w: (lambda u: np.exp(-((u - a) / w) ** 2) + .55 * np.exp(-((u - b) / w) ** 2))
add("SEMI", filt(grains(.17, 5200, two(.30, .72, .15), (3600, 9800), .55, (.0005, .002)), 2400))
add("RISO", filt(grains(.20, 3600, lambda u: np.sin(np.pi * u ** .7), (4500, 12500), .65, (.0005, .0018)), 3200))
add("FIAMMIFERI", room(grains(.18, 420, two(.18, .62, .16), (1500, 5200), .8, (.0012, .005)), .12, .05))
add("CONCHIGLIE", room(grains(.30, 170, lambda u: np.exp(-u * 2.6), (2100, 6800), .95, (.003, .012)), .18, .08))
# 7 ACQUA
def drop(f0, f1, d, tau, rise=.035):
    t = T(d); f = f0 + (f1 - f0) * (1 - np.exp(-t / rise)); return np.sin(2 * np.pi * np.cumsum(f) / SR) * env(d, .0015, tau)
add("GOCCIA", room(mix(drop(620, 1500, .16, .034), .18 * click(1, 2500, 11000), at(.35 * drop(1100, 1900, .08, .018), .052)), .42, .16, 7000, .2))
add("POZZO", room(mix(drop(270, 640, .24, .055), .10 * click(1.5, 1200, 6000)), .55, .24, 3800, .35))
add("BOLLA", mix(drop(330, 980, .10, .022, .020), at(.7 * drop(480, 1250, .09, .018, .018), .058), at(.45 * drop(700, 1600, .07, .014, .015), .103)))
pg = np.zeros(int(.5 * SR))
for k in range(13):
    d = drop(rng.uniform(900, 2300), rng.uniform(2200, 4200), .05, rng.uniform(.005, .013), .012) * rng.uniform(.2, 1); i = int(rng.uniform(0, .42) * SR); pg[i:i + len(d)] += d[:len(pg) - i]
add("PIOGGIA", room(pg, .30, .12, 8000))
# 8 VETRO
add("BOTTIGLIA", room(mix(modal(.6, [(880, .11, 1), (2217, .055, .45), (3951, .030, .25), (5870, .015, .15)]), .2 * click(.8, 2500, 11000)), .22, .12, 8000))
add("CALICE", modal(1.1, [(1318.5, .30, 1), (1321.6, .26, .5), (3560, .11, .35), (6620, .045, .2)]))
add("COCCIO", room(mix(modal(.25, [(1240, .030, 1), (1985, .024, .8), (3120, .016, .6), (4670, .010, .5)]), .3 * click(.8, 1800, 10000)), .20, .09, 7000))
ck = np.zeros(int(.5 * SR))
for k in range(9):
    f = rng.uniform(3300, 7600); d = modal(.18, [(f, .022, 1), (f * 1.47, .016, .6), (f * 1.93, .010, .4)]) * rng.uniform(.25, 1); i = int(rng.uniform(0, .30) ** 1.15 * SR); ck[i:i + len(d)] += d[:len(ck) - i]
add("CHIAVI", room(ck, .15, .08, 9000))
# 9 ARIA --- texture lunghe
t = T(1.0); br = filt(noise(1.0), 380, 1500, 1) * .8 + filt(noise(1.0), 2200, 5200, 1) * .35
add("RESPIRO", br * np.sin(np.pi * np.clip(t / 1.0, 0, 1) ** .7) ** 1.6)
add("PAGINA", room(mix(grains(.42, 2600, lambda u: np.sin(np.pi * u) ** 1.2, (1500, 8500), .25, (.0006, .003)), .8 * filt(noise(.42), 900, 6000) * np.sin(np.pi * T(.42) / .42) ** 3, at(.7 * click(3, 700, 5000), .36)), .12, .06))
tp = T(.55); add("NASTRO", (filt(noise(.55), 900, 5200) * .5 + .5 * np.sin(2 * np.pi * np.cumsum(260 + 1500 * (tp / .55) ** 2.6) / SR)) * (tp / .55) ** 1.8 * np.minimum((.55 - tp) / .012, 1))
al = np.zeros(int(.62 * SR))
for k in range(7):
    d = filt(noise(.075), 260, 2600) * np.sin(np.pi * T(.075) / .075) ** 2 * (1 - k * .10); i = int((k * .078 + rng.uniform(0, .008)) * SR); al[i:i + len(d)] += d[:len(al) - i]
add("ALI", room(al, .15, .08))
# 10 NOTE --- intonati in LA (A4 = 440 Hz)
add("KALIMBA", room(mix(modal(1.1, [(440, .27, 1), (442.1, .20, .22), (2371, .045, .22), (4950, .016, .10)]), .13 * click(1.5, 700, 5000)), .16, .12, 5000))
add("CARILLON", modal(1.3, [(880, .36, 1), (1760.9, .20, .30), (2637, .13, .16), (5290, .055, .12)]))
h = [(440 * k * np.sqrt(1 + .0004 * k * k), .34 / k ** .75, 1 / k ** 1.9) for k in range(1, 9)]
add("FELTRO", mix(modal(1.25, h) * np.minimum(T(1.25) / .006, 1), .05 * filt(noise(.09), 120, 900) * env(.09, .003, .018)))
tc = T(1.0); vib = 1 + .0035 * np.sin(2 * np.pi * 4.6 * tc) * np.minimum(tc / .3, 1); ph = 2 * np.pi * np.cumsum(440 * vib) / SR
add("CANNA", (np.sin(ph) + .16 * np.sin(2 * ph) + .10 * np.sin(3 * ph) + .55 * filt(noise(1.0), 390, 520, 1) + .10 * filt(noise(1.0), 1500, 6000)) * np.minimum(tc / .045, 1) * np.exp(-tc / .30))

V1 = dict(S); S.clear()
def dust(x, k=2.2): return np.tanh(k * norm(x)) / np.tanh(k)
add("DEEP", mix(sweep(.50, 118, 43, .034, .22, .003), .05 * click(1.2, 700, 4000)))
add("ROUND", dust(mix(sweep(.40, 145, 50, .024, .15), .10 * click(1.4, 600, 3500)), 1.5))
add("PUNCH", dust(mix(sweep(.34, 230, 53, .014, .115, .001), .22 * click(1.0, 1200, 7000)), 1.9))
add("DUST", dust(mix(sweep(.42, 160, 47, .022, .15), .10 * filt(noise(.30), 300, 3500) * env(.30, .001, .06)), 2.6))
KICK = dict(S)
def pos(i): return i if i < 8 else 8 + (i // 8 - 1) * 12 + i % 8      # 8 kicks, then 12 per track
def tight(x, ms, hp=None):
    """starts at the main hit, 1 ms attack, falls 20 dB in ms (sooner if the sound itself does), then ends"""
    if hp: x = sosfilt(butter(2, hp, 'highpass', fs=SR, output='sos'), x)
    x = np.asarray(x, float) / np.abs(x).max(); e = np.sqrt(np.convolve(x ** 2, np.ones(96) / 96, 'same')); j = int(np.argmax(e > .8 * e.max())); on = j
    while on > 0 and e[on] > .15 * e.max() and j - on < 160: on -= 1
    n = int(ms * 1.7 * SR / 1000); x = np.pad(x[on:on + n], (0, max(0, n - len(x[on:on + n])))); t = np.maximum(np.arange(n) - (j - on), 0) / SR
    x = x * 10 ** (-t / (ms / 1000)) * np.minimum(np.arange(n) / 32, 1); k = n // 4; x[-k:] *= np.linspace(1, 0, k)
    return x / np.abs(x).max()
# place in the bank: (v1 name, new name, fall in ms, high-pass)
PUT = {12: ("BARILE", "BARREL", 260, None), 13: ("SCATOLA", "BOX", 100, None), 14: ("PORTA", "DOOR", 240, None), 15: ("CUSCINO", "CUSHION", 95, None),
 20: ("RAMO", "SPLINTER", 80, 200), 21: ("MANI", "HANDS", 240, 200),
 28: ("NOCCA", "KNUCKLE", 65, None), 29: ("CLAVE", "CLAVE", 65, None), 30: ("BASTONE", "STICK", 55, None), 31: ("NOCE", "WALNUT", 45, None),
 36: ("FOGLIA", "LEAF", 32, None), 37: ("CARTA", "CARD", 30, None), 38: ("SPILLO", "PIN", 26, None), 39: ("BRINA", "FROST", 45, None),
 44: ("SABBIA", "DUNE", 300, None), 45: ("ERBA", "GRASS", 240, None), 46: ("VAPORE", "STEAM", 360, None),
 60: ("SEMI", "SEEDS", 48, None), 61: ("RISO", "RICE", 45, None), 62: ("FIAMMIFERI", "MATCHES", 50, None), 63: ("CONCHIGLIE", "SHELLS", 180, None),
 68: ("GOCCIA", "DROP", 240, None), 69: ("POZZO", "WELL", 380, None), 70: ("BOLLA", "BLUB", 45, None),
 76: ("BOTTIGLIA", "BOTTLE", 300, None), 77: ("COCCIO", "SHARD", 65, None), 87: ("CHIAVI", "KEYRING", 200, None)}
KM = {"CUORE": "HEART", "TRONCO": "LOG", "FELPA": "SOFT", "TERRA": "SOIL"}
bank = {4 + i: (n, x) for i, (n, x) in enumerate(KICK.items())}
bank.update({i: (KM[o], V1[o]) for i, o in enumerate(KM)})
bank.update({k: (new, tight(V1[old], ms, hp)) for k, (old, new, ms, hp) in PUT.items()})
mp = OUT / "map.json"; m = json.loads(mp.read_text()) if mp.exists() else {}
for k, (n, x) in bank.items():
    k = pos(k)
    fn = f"{k:03d}_{n}.wav"; m[str(k)] = {"file": fn, "name": n, "source": "synthesized"}
    with wave.open(str(OUT / fn), "wb") as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes(np.round(norm(x) * 32000).astype("<i2").tobytes())
mp.write_text(json.dumps(dict(sorted(m.items(), key=lambda q: int(q[0]))), indent=1))
