/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Disegno su una striscia fuori schermo, inviata con lcd_blit (RGB565 big endian, come il pannello). */
#pragma once
#include "font.h"
#define DC_N (240u * 90u)
static uint16_t dc[DC_N] PLAT_POOL;
static int32_t dc_h;
typedef uint32_t rgb_t;                         /* 0xRRGGBB */
static uint16_t d_pack(rgb_t c) { uint32_t v = (c >> 8 & 0xF800u) | (c >> 5 & 0x7E0u) | (c >> 3 & 0x1Fu); return (uint16_t)(v >> 8 | v << 8); }
static rgb_t d_mix(rgb_t a, rgb_t b, uint32_t k)   /* k 0..256: da a verso b */
{
    uint32_t i = 256u - k;
    return (((a & 0xFF00FFu) * i + (b & 0xFF00FFu) * k) >> 8 & 0xFF00FFu) | (((a & 0xFF00u) * i + (b & 0xFF00u) * k) >> 8 & 0xFF00u);
}
static void d_begin(int32_t h, rgb_t bg)
{
    uint32_t i, n = 240u * (uint32_t)h;
    uint16_t c = d_pack(bg);
    lcd_sync();
    dc_h = h;
    for (i = 0; i < n && i < DC_N; i++) dc[i] = c;
}
static void d_rect(int32_t x, int32_t y, int32_t w, int32_t h, rgb_t c)
{
    int32_t x1 = x + w, y1 = y + h, i;
    uint16_t p = d_pack(c);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > 240) x1 = 240;
    if (y1 > dc_h) y1 = dc_h;
    for (; y < y1; y++) for (i = x; i < x1; i++) dc[y * 240 + i] = p;
}
static void d_round(int32_t x, int32_t y, int32_t w, int32_t h, rgb_t c)   /* angoli smussati di 2 px */
{
    d_rect(x + 2, y, w - 4, 1, c); d_rect(x + 1, y + 1, w - 2, 1, c);
    d_rect(x, y + 2, w, h - 4, c);
    d_rect(x + 1, y + h - 2, w - 2, 1, c); d_rect(x + 2, y + h - 1, w - 4, 1, c);
}
static int32_t d_text(int32_t x, int32_t y, const mfont_t *f, const char *s, rgb_t c)
{
    for (; *s; s++) {
        uint32_t ch = (uint8_t)*s, w, gx, gy;
        const uint8_t *g;
        ch = ch < 32u || ch > 126u ? '?' - 32u : ch - 32u;
        w = f->bw[ch]; g = f->data + f->off[ch];
        for (gy = 0; gy < f->h; gy++, g += (w + 1u) / 2u)
            for (gx = 0; gx < w; gx++) {
                uint32_t a = g[gx / 2u], v, r0, g0, b0;
                int32_t px = x + (int32_t)gx, py = y + (int32_t)gy;
                a = gx & 1u ? a & 15u : a >> 4;
                if (!a || px < 0 || px >= 240 || py < 0 || py >= dc_h) continue;
                v = dc[py * 240 + px]; v = (v >> 8 | v << 8) & 0xFFFFu;
                r0 = v >> 8 & 0xF8u; g0 = v >> 3 & 0xFCu; b0 = v << 3 & 0xF8u;
                dc[py * 240 + px] = d_pack(d_mix(r0 << 16 | g0 << 8 | b0, c, a * 256u / 15u));
            }
        x += f->adv[ch];
    }
    return x;
}
static int32_t d_width(const mfont_t *f, const char *s)
{
    int32_t w = 0;
    for (; *s; s++) w += f->adv[(uint8_t)*s < 32u || (uint8_t)*s > 126u ? '?' - 32 : *s - 32];
    return w;
}
static void d_right(int32_t x, int32_t y, const mfont_t *f, const char *s, rgb_t c) { d_text(x - d_width(f, s), y, f, s, c); }
static void d_center(int32_t x, int32_t y, const mfont_t *f, const char *s, rgb_t c) { d_text(x - d_width(f, s) / 2, y, f, s, c); }
static void d_end(int32_t y) { lcd_blit(0, (uint32_t)y, 240, (uint32_t)dc_h, dc); }
