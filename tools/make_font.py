#!/usr/bin/env python3
"""Rasterizza Barlow Semi Condensed (OFL) in app/font.h: 4 bit per pixel."""
import sys
from PIL import Image, ImageDraw, ImageFont
src, out = sys.argv[1], sys.argv[2]
L = ["/* Generato da tools/make_font.py da Barlow Semi Condensed (SIL OFL 1.1). */", "#pragma once", "#include <stdint.h>",
     "typedef struct { uint8_t h; const uint8_t *adv, *bw; const uint16_t *off; const uint8_t *data; } mfont_t;"]
for name, file, px in (("S", "SemiBold", 12), ("M", "SemiBold", 17), ("L", "Bold", 29)):
    f = ImageFont.truetype(f"{src}/BarlowSemiCondensed-{file}.ttf", px); asc, desc = f.getmetrics()
    top = min(f.getbbox(c)[1] for c in "ABCDEFGHIKLMNOPRSTUVZ0123456789"); bot = max(f.getbbox(chr(c))[3] for c in range(33, 127)) if name != "L" else f.getbbox("A")[3] + 1
    h = bot - top; adv, bw, off, data = [], [], [], []
    for c in range(32, 127):
        ch = chr(c); w = max(f.getbbox(ch)[2], 1) + 1; im = Image.new("L", (w, h)); ImageDraw.Draw(im).text((0, -top), ch, font=f, fill=255)
        q = [(v + 8) // 17 for v in im.tobytes()]; adv.append(round(f.getlength(ch))); bw.append(w); off.append(len(data))
        for y in range(h):
            r = q[y * w:(y + 1) * w] + [0] * (w & 1); data += [r[i] << 4 | r[i + 1] for i in range(0, len(r), 2)]
    a = lambda t, n, v: L.append(f"static const {t} F_{name}_{n}[{len(v)}] = {{" + ",".join(map(str, v)) + "};")
    a("uint8_t", "ADV", adv); a("uint8_t", "BW", bw); a("uint16_t", "OFF", off); a("uint8_t", "DATA", data)
    L.append(f"static const mfont_t F_{name} = {{{h}, F_{name}_ADV, F_{name}_BW, F_{name}_OFF, F_{name}_DATA}};"); print(name, h, len(data))
open(out, "w").write("\n".join(L) + "\n")
