/* SPDX-License-Identifier: GPL-3.0-or-later */
/* I paesaggi: un cielo, una luce, piani di nebbia e una silhouette per preset, disegnati a strisce e mossi dai colpi.
 * Solo interi per pixel; tutto in coordinate 240 x H, con H 168 (pagina CINEMA) o 90 (la fascia del suono). */
#pragma once
enum { FG_HILLS, FG_PINES, FG_SEA, FG_TRUNKS };
enum { PT_MOTES, PT_RAIN, PT_EMBERS, PT_SNOW, PT_FLIES };
typedef struct { rgb_t top, mid, hor, light, far_, near_; uint8_t cx, cy, r, fg, pt; } scene_t;   /* cx pixel; cy, r su 168 */
static const scene_t SCENES[16] = {
    {0x0C171Fu, 0x2B4652u, 0xA9B5A6u, 0xF6E6C4u, 0x5F7A82u, 0x070C0Fu, 164, 58, 15, FG_PINES, PT_MOTES},     /* FOG */
    {0x09140Cu, 0x2A4A2Eu, 0xC2C27Au, 0xFFEBA6u, 0x5A7A4Au, 0x060A06u, 84, 62, 20, FG_TRUNKS, PT_FLIES},     /* FERN */
    {0x08111Du, 0x22405Eu, 0x86AABAu, 0xE2F0F4u, 0x3F6076u, 0x060B12u, 176, 44, 11, FG_HILLS, PT_RAIN},      /* DEW */
    {0x14080Bu, 0x5E2318u, 0xEA8040u, 0xFFD794u, 0x7A3222u, 0x0B0506u, 120, 84, 26, FG_HILLS, PT_EMBERS},    /* EMBER */
    {0x0A1322u, 0x2E4A6Au, 0xE8A070u, 0xFFDDA6u, 0x3A506Au, 0x070D16u, 120, 82, 18, FG_SEA, PT_MOTES},       /* TIDE */
    {0x0E110Cu, 0x424E38u, 0xD2C08Cu, 0xF8EAC0u, 0x66705Au, 0x080A07u, 70, 66, 17, FG_PINES, PT_FLIES},      /* LICHEN */
    {0x171530u, 0x704862u, 0xF6A874u, 0xFFE6B8u, 0x6A4A66u, 0x0C0A16u, 152, 88, 22, FG_HILLS, PT_MOTES},     /* DAWN */
    {0x0C121Cu, 0x33475Fu, 0xB4C4D4u, 0xF6F8FCu, 0x5C7088u, 0x070B11u, 92, 46, 12, FG_PINES, PT_SNOW},       /* SNOW */
    {0x10161Au, 0x4A4A3Cu, 0xE6B878u, 0xFFE4B0u, 0x6E6650u, 0x0A0A08u, 188, 74, 24, FG_PINES, PT_MOTES},     /* bosco al tramonto */
    {0x06100Eu, 0x1C4038u, 0x7FB29Au, 0xE6F6DCu, 0x2F5A4Cu, 0x030807u, 150, 48, 10, FG_TRUNKS, PT_RAIN},     /* foresta bagnata */
    {0x120C20u, 0x4C2E58u, 0xE07A6Au, 0xFFD2A0u, 0x4A3050u, 0x0A0712u, 96, 84, 20, FG_SEA, PT_FLIES},        /* mare viola */
    {0x1A0E08u, 0x7A4420u, 0xF4B860u, 0xFFF0C0u, 0x8A5630u, 0x100905u, 150, 80, 28, FG_HILLS, PT_MOTES},     /* sabbia */
    {0x03060Eu, 0x101C3Au, 0x3C5C90u, 0xE8EEFFu, 0x1E3058u, 0x02040Au, 180, 40, 14, FG_SEA, PT_RAIN},        /* notte sul mare */
    {0x060E18u, 0x15484Eu, 0x7ADCB0u, 0xE0FFF0u, 0x24565Cu, 0x030A0Cu, 70, 50, 9, FG_HILLS, PT_SNOW},        /* aurora */
    {0x0C0C10u, 0x4A2A34u, 0xD86A50u, 0xFFC8A0u, 0x58303Au, 0x08070Au, 168, 90, 24, FG_PINES, PT_EMBERS},    /* bosco e braci */
    {0x101214u, 0x3E4648u, 0x9CA4A0u, 0xF0EEE4u, 0x5A6462u, 0x090B0Bu, 112, 60, 16, FG_TRUNKS, PT_SNOW},     /* bosco grigio */
};
#define NPART 44u
typedef struct { float x, y, vx, vy, life, k; uint8_t kind; } part_t;   /* kind 0 atmosfera, 1 luce di una nota */
static part_t sp[NPART];
static uint8_t sn[256], s_glow[256], s_vig[240];
static int16_t s_h[3][240];
static uint8_t s_tr[240];
static float s_e[NT];
static uint32_t s_ms, s_seed = 0x4D4F5353u, s_seen[NT];
static uint32_t s_rnd(void) { s_seed ^= s_seed << 13; s_seed ^= s_seed >> 17; s_seed ^= s_seed << 5; return s_seed >> 8; }
static float s_unit(void) { return (float)(s_rnd() & 4095u) / 4096.0f; }
static int32_t s_noise(uint32_t q8)             /* rumore morbido, 0..255 */
{
    int32_t a = sn[q8 >> 8 & 255u], b = sn[((q8 >> 8) + 1u) & 255u], f = (int32_t)(q8 & 255u);
    f = f * f * (768 - 2 * f) >> 16;
    return (a * (256 - f) + b * f) >> 8;
}
static void scene_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) {
        float d = (float)i * 0.0065f;
        sn[i] = (uint8_t)s_rnd();
        s_glow[i] = (uint8_t)(200.0f / (1.0f + 26.0f * d) * (i > 200u ? (float)(255u - i) / 55.0f : 1.0f));
    }
    for (i = 0; i < 240u; i++) { int32_t d = (int32_t)i - 120; s_vig[i] = (uint8_t)(255 - d * d * 95 / 14400); }
    for (i = 0; i < NPART; i++) sp[i].life = 0.0f;
}
static const scene_t *scene_now(void) { return &SCENES[PRESETS[pj.g[G_PRESET] % (int32_t)N_PRESETS].scene & 15u]; }

static void scene_step(uint32_t now)            /* energia dei colpi, particelle */
{
    const scene_t *c = scene_now();
    float dt = (float)(now - s_ms) * 0.001f;
    uint32_t i;
    s_ms = now;
    if (dt > 0.2f) dt = 0.2f;
    for (i = 0; i < NT; i++) {
        float fall = i == 5u ? 1.2f : i == 0u || i == 1u ? 4.0f : 3.0f;
        s_e[i] -= s_e[i] * fall * dt;
        if (fx_mask && i == 2u) s_e[2] = e_max(s_e[2], 0.45f);     /* gli effetti dal vivo schiariscono il cielo */
        if (trig_n[i] == s_seen[i]) continue;
        s_seen[i] = trig_n[i];
        s_e[i] = (float)trig_vel[i] / 127.0f;
        if (i >= 8u) {              /* acqua, vetro e metallo accendono una luce */
            part_t *p = &sp[s_rnd() % NPART];
            p->kind = 1; p->x = 24.0f + 192.0f * s_unit(); p->y = 18.0f + 62.0f * s_unit(); p->vx = -7.0f + 14.0f * s_unit(); p->vy = -4.0f;
            p->life = 1.0f; p->k = i == 9u ? 1.0f : 0.7f;
        }
    }
    for (i = 0; i < NPART; i++) {
        part_t *p = &sp[i];
        if (p->life <= 0.0f) {
            p->kind = 0; p->x = 240.0f * s_unit(); p->k = 0.3f + 0.7f * s_unit(); p->life = 1.0f;
            p->y = c->pt == PT_EMBERS ? 168.0f : c->pt == PT_RAIN || c->pt == PT_SNOW ? -4.0f - 30.0f * s_unit() : 60.0f + 100.0f * s_unit();
            p->vx = c->pt == PT_RAIN ? -16.0f : -5.0f + 10.0f * s_unit();
            p->vy = c->pt == PT_RAIN ? 190.0f + 110.0f * p->k : c->pt == PT_SNOW ? 10.0f + 20.0f * p->k : c->pt == PT_EMBERS ? -16.0f - 34.0f * p->k : -2.0f;
        }
        if (p->kind) p->life -= 0.55f * dt;
        else p->life -= (c->pt == PT_EMBERS ? 0.32f : c->pt == PT_RAIN || c->pt == PT_SNOW ? 0.0f : 0.20f) * dt;
        p->x += p->vx * dt * (1.0f + 2.0f * s_e[4]); p->y += p->vy * dt;
        if (p->x < 0.0f) p->x += 240.0f;
        if (p->x >= 240.0f) p->x -= 240.0f;
        if (p->y > 170.0f || p->y < -40.0f) p->life = 0.0f;
    }
}

static void scene_shape(int32_t H)              /* i profili, una volta per fotogramma */
{
    const scene_t *c = scene_now();
    uint32_t x, m = s_ms;
    for (x = 0; x < 240u; x++) {
        int32_t far_ = s_noise(x * 7u + m / 26u) * 2 + s_noise(x * 23u + m / 26u + 9000u), mid = s_noise(x * 10u + m / 13u + 21000u) * 2 + s_noise(x * 34u + m / 13u);
        int32_t nr = s_noise(x * 6u + m / 7u + 40000u) * 2 + s_noise(x * 20u + m / 7u + 7000u);
        s_h[0][x] = (int16_t)(H * 64 / 100 - far_ * H / 3300);
        s_h[1][x] = (int16_t)(H * 77 / 100 - mid * H / 4200);
        s_h[2][x] = (int16_t)(H * 94 / 100 - nr * H / 6500);
        s_tr[x] = 0;
        if (c->fg == FG_PINES) {                /* alberi: un cono frastagliato per cella */
            uint32_t w, q, cell; int32_t dx, th;
            for (q = 0; q < 2u; q++) {
                uint32_t pos = x + (q ? m / 28u : m / 52u) + 500u * q;
                w = q ? 19u : 11u; cell = pos / w; dx = (int32_t)(pos % w) - (int32_t)(w / 2u);
                if (dx < 0) dx = -dx;
                th = (int32_t)((q ? 26u : 15u) + sn[(cell * 37u + 11u * q) & 255u] / (q ? 7u : 12u)) * H / 168;
                th = th - dx * th / (int32_t)(w / 2u + 1u) + (dx & 1 ? 2 : 0) * H / 168;
                if (th > 0) s_h[1u + q][x] = (int16_t)(s_h[1u + q][x] - th);
            }
        } else if (c->fg == FG_TRUNKS) {
            uint32_t p1 = x + m / 60u, p2 = x + m / 30u + 90u, w1 = 3u + sn[(p1 / 23u * 31u) & 255u] / 60u, w2 = 8u + sn[(p2 / 71u * 53u) & 255u] / 26u;
            if (p1 % 23u < w1) s_tr[x] = 1;
            if (p2 % 71u < w2) s_tr[x] = 2;
        } else if (c->fg == FG_SEA) { s_h[0][x] = s_h[1][x] = s_h[2][x] = 32000; }
    }
}
#define S_MIX(a, b, k) ((a) + (((b) - (a)) * (k) >> 8))
static void scene_rows(uint16_t *dst, int32_t y0, int32_t n, int32_t H)
{
    const scene_t *c = scene_now();
    const rgb_t cc[6] = {c->top, c->mid, c->hor, c->light, c->far_, c->near_};
    int32_t v[6][3], i, j, x, y, hz = H * 62 / 100, cy = c->cy * H / 168, r = c->r * H / 168 + (int32_t)(3.0f * s_e[0] * (float)H / 168.0f), r2 = r * r;
    int32_t pulse = 150 + (int32_t)(150.0f * s_e[0]), lift = (int32_t)(20.0f * s_e[5] + 34.0f * s_e[2]), fog = 120 + (int32_t)(90.0f * s_e[1]);
    int32_t scale = H < 120 ? 2 : 0;            /* l'alone in proporzione alla fascia */
    for (i = 0; i < 6; i++) { v[i][0] = (int32_t)(cc[i] >> 16 & 255u); v[i][1] = (int32_t)(cc[i] >> 8 & 255u); v[i][2] = (int32_t)(cc[i] & 255u); }
    for (y = y0; y < y0 + n; y++) {
        int32_t s[3], q = y * 256 / hz, rv, g0 = (int32_t)(s_rnd() & 255u), dy = y - cy, wave = 0;
        int sea = c->fg == FG_SEA && y >= hz;
        if (sea) { q = (y - hz) * 256 / (H - hz); for (i = 0; i < 3; i++) s[i] = S_MIX(S_MIX(v[1][i], v[2][i], 70), v[0][i], q); wave = s_noise((uint32_t)(y * 900) + s_ms / 3u) - 128; }
        else for (i = 0; i < 3; i++) s[i] = q < 128 ? S_MIX(v[0][i], v[1][i], 2 * q) : S_MIX(v[1][i], v[2][i], q > 256 ? 256 : 2 * q - 256);
        for (i = 0; i < 3; i++) s[i] += lift * (q > 200 ? 200 : q) >> 8;
        rv = 256 - (2 * y - H) * (2 * y - H) * 70 / (H * H);
        for (x = 0; x < 240; x++) {
            int32_t o[3], dx = x - c->cx, d2 = dx * dx + dy * dy, k, g = 0, e, w;
            const int32_t *lc = 0;
            if (y >= s_h[2][x] || s_tr[x] == 2) { lc = v[5]; k = 0; }
            else if (y >= s_h[1][x]) { lc = v[5]; k = 70 + (y - s_h[1][x]) * fog / (H / 3); }
            else if (s_tr[x] == 1) { lc = v[5]; k = 96; }
            else if (y >= s_h[0][x]) { lc = v[4]; k = (y - s_h[0][x]) * (fog + 90) / (H / 3); }
            else k = 0;
            if (!lc || k) { e = d2 >> (7 - scale); g = e < 256 ? s_glow[e] * pulse >> 8 : 0; if (lc) g = g * k >> 9; }
            if (lc) { if (k > 200) k = 200; o[0] = S_MIX(lc[0], v[2][0], k); o[1] = S_MIX(lc[1], v[2][1], k); o[2] = S_MIX(lc[2], v[2][2], k); }
            else if (sea) {
                o[0] = s[0]; o[1] = s[1]; o[2] = s[2];
                w = 10 + (y - hz) * 2 / 3 + (wave >> 4); e = dx < 0 ? -dx : dx;
                k = sn[((uint32_t)(x + (wave >> 3)) / 5u + (uint32_t)y * 29u + s_ms / 210u) & 255u];
                g = e < w && k > 90 + e * 130 / w ? pulse * (w - e) / w : k > 236 ? 20 : 0;
            } else if (d2 < r2) { o[0] = v[3][0]; o[1] = v[3][1]; o[2] = v[3][2]; g = 0; }
            else { o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; }
            if (g) { if (g > 230) g = 230; o[0] += (v[3][0] - (o[0] >> 1)) * g >> 8; o[1] += (v[3][1] - (o[1] >> 1)) * g >> 8; o[2] += (v[3][2] - (o[2] >> 1)) * g >> 8; }
            k = s_vig[x] * rv >> 8;
            e = (int32_t)(sn[(uint32_t)(g0 + x * 7 + (x >> 3) * 13) & 255u] & 15u) - 5;      /* grana, che toglie anche le bande */
            for (j = 0; j < 3; j++) { o[j] = (o[j] * k >> 8) + e; o[j] = o[j] < 0 ? 0 : o[j] > 255 ? 255 : o[j]; }
            e = (o[0] & 0xF8) << 8 | (o[1] & 0xFC) << 3 | o[2] >> 3;
            *dst++ = (uint16_t)((e >> 8 & 255) | (e & 255) << 8);
        }
    }
}
static void s_dot(uint16_t *dst, int32_t y0, int32_t n, int32_t x, int32_t y, rgb_t c, uint32_t a)
{
    uint32_t p;
    if (x < 0 || x >= 240 || y < y0 || y >= y0 + n || !a) return;
    dst += (y - y0) * 240 + x;
    p = (uint32_t)(*dst >> 8 | (*dst & 255) << 8);
    *dst = d_pack(d_mix((p & 0xF800u) << 8 | (p & 0x7E0u) << 5 | (p & 31u) << 3, c, a > 256u ? 256u : a));
}
static void scene_parts(uint16_t *dst, int32_t y0, int32_t n, int32_t H)
{
    const scene_t *c = scene_now();
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        const part_t *p = &sp[i];
        int32_t x = (int32_t)p->x, y = (int32_t)(p->y * (float)H / 168.0f), k, u, w;
        float f = p->life > 0.5f ? 2.0f * (1.0f - p->life) : 2.0f * p->life;
        uint32_t a;
        if (p->life <= 0.0f || (H < 120 && !p->kind && i % 2u)) continue;
        if (p->kind) {                          /* luce: un nucleo e un alone */
            a = (uint32_t)(255.0f * p->life * p->k);
            for (u = -5; u <= 5; u++) for (w = -5; w <= 5; w++) { k = u * u + w * w; if (k < 28) s_dot(dst, y0, n, x + u, y + w, c->light, k < 2 ? a : a * (uint32_t)(28 - k) / 90u); }
        } else if (c->pt == PT_RAIN) for (k = 0; k < 6 + (int32_t)(6.0f * p->k); k++) s_dot(dst, y0, n, x + k / 9, y - k, c->hor, (uint32_t)(30.0f + 80.0f * p->k * (0.6f + s_e[4])));
        else {
            a = (uint32_t)((c->pt == PT_SNOW ? 200.0f : 230.0f * f) * p->k * (c->pt == PT_FLIES || c->pt == PT_MOTES ? 0.35f + 0.65f * s_e[7] + 0.3f * s_e[6] : 0.6f + 0.4f * s_e[6]));
            s_dot(dst, y0, n, x, y, c->light, a);
            if (p->k > 0.6f) { s_dot(dst, y0, n, x + 1, y, c->light, a / 2u); s_dot(dst, y0, n, x, y + 1, c->light, a / 2u); s_dot(dst, y0, n, x - 1, y, c->light, a / 3u); s_dot(dst, y0, n, x, y - 1, c->light, a / 3u); }
        }
    }
}
