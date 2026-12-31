/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MUSCHIO, motore audio: 11 tracce foley, sequencer a 64 step, ambiente, eco, riverbero. C99 senza libreria.
 * eng_render gira nell'interrupt audio; il ciclo principale scrive solo byte e interi singoli in `pj`. */
#pragma once
#include <stdint.h>
#include "sounds.h"

#define NT 11u
#define NS 64u
#define ESR 44100.0f
enum { P_SOUND, P_PITCH, P_DECAY, P_TONE, P_LEVEL, P_START, P_ATTACK, P_HUMAN, P_CHANCE, P_PAN, P_REV, P_DLY, P_DRIVE, P_MUTE, NP };
enum { G_TEMPO, G_SWING, G_AMB, G_AMBLVL, G_PUMP, G_REVSIZE, G_DTIME, G_DFB, G_BARS, G_PRESET, G_NOISE, G_NTONE, G_FXD, G_FXS, G_FXC, G_FXM, NG };
typedef struct { uint8_t vel, pr; int8_t pitch; } step_t;      /* pr: bit 0..3 probabilita' (0 = sempre, n = n/8), 4..5 ripetizioni - 1 */
typedef struct {
    uint32_t magic;
    int16_t g[NG];
    int8_t p[NT][NP];
    uint8_t rsv;
    step_t s[NT][NS];
} project_t;
static project_t pj;

static float e_min(float a, float b) { return a < b ? a : b; }
static float e_max(float a, float b) { return a > b ? a : b; }
static float e_exp2(float x)                    /* 2^x, errore < 2e-4 */
{
    union { float f; int32_t i; } u;
    int32_t n = (int32_t)x - (x < 0.0f);
    float f = x - (float)n;
    if (n < -120) return 0.0f;
    u.i = (n + 127) << 23;
    return u.f * (1.0f + f * (0.6951786f + f * (0.2261698f + f * 0.0786516f)));
}
static float e_tan(float x) { float q = x * x; return x * (1.0f + q * (0.3333314f + q * (0.1333924f + q * (0.0533741f + q * (0.0245651f + q * (0.0029005f + q * 0.0095168f)))))); }   /* |x| < pi/4 */
static float e_sat(float x) { x = x < -3.0f ? -3.0f : x > 3.0f ? 3.0f : x; return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }
static uint32_t e_seed = 0x6D757363u;
static uint32_t e_rnd(void) { e_seed ^= e_seed << 13; e_seed ^= e_seed >> 17; e_seed ^= e_seed << 5; return e_seed; }
static float e_noise(void) { return (float)(int32_t)e_rnd() * 4.6566e-10f; }

/* ------------------------------------------------------------------ voci --- */
typedef struct {
    const uint8_t *d;
    uint32_t pos, n;                    /* nibble letti, totale */
    int32_t pred, idx;
    float a, b, frac, inc;              /* due campioni attorno alla posizione */
    float env, atk, datk, dec, fade, vel;
    float z1, z2;                       /* filtro */
    int32_t wait, stop;                 /* campioni prima di partire; prima di sfumare (-1: mai) */
    uint8_t on;
} voice_t;
static voice_t vo[NT][2];
static uint8_t vo_cur[NT];
static volatile uint32_t trig_n[NT];    /* colpi suonati: lo schermo e i LED li contano */
static volatile uint8_t trig_vel[NT];

static float voice_next(voice_t *v)
{
    static const int8_t IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int32_t st, c, df;
    if (v->pos >= v->n) { v->pos++; return 0.0f; }
    c = v->d[v->pos >> 1];
    c = v->pos & 1u ? c >> 4 : c & 15;
    v->pos++;
    st = ADPCM_STEP[v->idx];
    df = st >> 3;
    if (c & 4) df += st;
    if (c & 2) df += st >> 1;
    if (c & 1) df += st >> 2;
    v->pred += c & 8 ? -df : df;
    v->pred = v->pred > 32767 ? 32767 : v->pred < -32768 ? -32768 : v->pred;
    v->idx += IX[c & 7];
    v->idx = v->idx < 0 ? 0 : v->idx > 88 ? 88 : v->idx;
    return (float)v->pred * 3.0517578e-5f;
}

static void voice_start(uint32_t t, float vel, int32_t semi, int32_t at)
{
    const int8_t *p = pj.p[t];
    const sound_t *s = &SOUNDS[(uint8_t)p[P_SOUND] % N_SOUNDS];
    voice_t *o = &vo[t][vo_cur[t]], *v;
    uint32_t k, skip;
    if (o->on && (o->stop < 0 || o->stop > at)) o->stop = at;
    vo_cur[t] ^= 1u;
    v = &vo[t][vo_cur[t]];
    v->d = SOUND_DATA + s->off;
    v->n = s->n;
    v->pos = 0; v->pred = 0; v->idx = s->idx0;
    skip = s->n * (uint32_t)p[P_START] / 200u;              /* INIZIO: fino a meta' del suono */
    if (skip > 9000u) skip = 9000u;
    for (k = 0; k < skip; k++) voice_next(v);
    v->a = voice_next(v); v->b = voice_next(v); v->frac = 0.0f;
    v->inc = 32000.0f / ESR * e_exp2((float)(p[P_PITCH] + semi) / 12.0f);
    v->env = 1.0f;
    v->dec = p[P_DECAY] >= 100 ? 1.0f : e_exp2(-1.0f / (ESR * 0.006f * e_exp2((float)p[P_DECAY] * 0.075f)));   /* emivita 6 ms .. 1 s */
    v->atk = p[P_ATTACK] || skip ? 0.0f : 1.0f;
    v->datk = 1.0f / (ESR * (0.0015f + 0.000025f * (float)p[P_ATTACK] * (float)p[P_ATTACK]));
    v->fade = 1.0f; v->vel = vel;
    v->z1 = v->z2 = 0.0f;
    v->wait = at; v->stop = -1;
    v->on = 1;
    trig_vel[t] = (uint8_t)(vel * 127.0f);
    trig_n[t]++;
}

/* ------------------------------------------------------------- sequencer --- */
typedef struct { float at; uint8_t t, vel, on; int8_t semi; } pend_t;
#define NPEND 96u
static pend_t pend[NPEND];
static volatile uint8_t sq_play, sq_ext;
static volatile int32_t sq_step = -1;           /* step corrente 0..63, -1 fermo */
static float sq_next, sq_len = 5512.5f;         /* campioni al prossimo step; durata di uno step */
static uint32_t sq_clk;
static volatile int32_t sq_skip[NT];            /* step appena registrato: non suonarlo due volte (-1 nessuno) */
static volatile uint32_t live_q[16], live_w, live_r;  /* colpi dai tasti: traccia | vel << 8 | (semi + 64) << 16 */
static volatile uint8_t want_play, want_stop;   /* want_play 2: con una battuta di conteggio */
static volatile uint16_t sq_solo;               /* tracce in solo (bit t): se ce n'e' una, suonano solo quelle */
static volatile uint8_t sq_click, sq_clkout;    /* il clic su ogni quarto; il clock MIDI in uscita */
static volatile uint32_t sq_cnt;                /* step di conteggio che mancano prima di partire */
static void (*eng_rt_out)(uint32_t st);         /* MIDI tempo reale in uscita: FA avvio, F8 clock, FC stop */
static float ck_env, ck_ph, ck_inc, mc_next;
static int32_t ck_wait;
static uint8_t mc_run;
static void click(float at, int strong)         /* un colpetto di sinusoide: piu' acuto sul primo quarto */
{
    ck_env = strong ? 0.5f : 0.32f; ck_inc = strong ? 0.04f : 0.027f; ck_ph = 0.0f;
    ck_wait = at > 0.0f ? (int32_t)at : 0;
}

static void sched(int32_t step, float at)
{
    uint32_t t, r, k;
    for (t = 0; t < NT; t++) {
        const step_t *s = &pj.s[t][step];
        const int8_t *p = pj.p[t];
        float off = at, vel;
        if (!s->vel || p[P_MUTE] || (sq_solo && !(sq_solo >> t & 1u))) continue;
        if (sq_skip[t] == step) { sq_skip[t] = -1; continue; }
        if ((s->pr & 15u) && (e_rnd() >> 8) % 8u >= (s->pr & 15u)) continue;
        if (p[P_CHANCE] < 100 && (int32_t)((e_rnd() >> 8) % 100u) >= p[P_CHANCE]) continue;
        if (step & 1) off += sq_len * (float)pj.g[G_SWING] * 0.0066f;
        vel = (float)s->vel / 127.0f;
        if (p[P_HUMAN]) {
            off += sq_len * 0.0022f * (float)p[P_HUMAN] * (float)((e_rnd() >> 8) & 1023u) / 1023.0f;
            vel *= 1.0f - 0.004f * (float)p[P_HUMAN] * (float)((e_rnd() >> 8) & 1023u) / 1023.0f;
        }
        r = (s->pr >> 4 & 3u) + 1u;
        for (k = 0; k < r; k++) {
            uint32_t q;
            for (q = 0; q < NPEND && pend[q].on; q++) ;
            if (q == NPEND) return;
            pend[q].at = off + sq_len * (float)k / (float)r;
            pend[q].t = (uint8_t)t;
            pend[q].vel = (uint8_t)(1.0f + 126.0f * vel * (1.0f - 0.18f * (float)k));
            pend[q].semi = s->pitch;
            pend[q].on = 1;
        }
    }
}

static void sq_advance(float at)
{
    int32_t n = pj.g[G_BARS] * 16;
    sq_step = sq_step + 1 >= n ? 0 : sq_step + 1;
    if (sq_click && !(sq_step & 3)) click(at, !(sq_step & 15));
    if (sq_clkout && !sq_ext && !mc_run) { mc_run = 1; mc_next = at; if (eng_rt_out) eng_rt_out(0xFAu); }
    sched(sq_step, at);
}

static void eng_transport(int play)             /* nell'interrupt audio */
{
    uint32_t i;
    for (i = 0; i < NPEND; i++) pend[i].on = 0;
    for (i = 0; i < NT; i++) sq_skip[i] = -1;
    sq_step = -1; sq_next = 0.0f; sq_clk = 0; sq_cnt = 0;
    if (mc_run) { mc_run = 0; if (eng_rt_out) eng_rt_out(0xFCu); }
    sq_play = (uint8_t)play;
}
static void eng_clock(uint32_t st)              /* MIDI: FA avvio, FB ripresa, FC stop, F8 clock */
{
    if (st == 0xFAu || st == 0xFBu) { eng_transport(1); sq_ext = 1; }
    else if (st == 0xFCu) { eng_transport(0); sq_ext = 0; }
    else if (st == 0xF8u && sq_ext && sq_play) { if (sq_clk++ % 6u == 0u) sq_advance(0.0f); }
}
static void eng_hit(uint32_t t, uint32_t vel, int32_t semi)    /* dal ciclo principale */
{
    uint32_t w = live_w;
    if (w - live_r >= 16u) return;
    live_q[w & 15u] = t | vel << 8 | (uint32_t)(semi + 64) << 16;
    live_w = w + 1u;
}

/* ---------------------------------------------------- eco, riverbero, aria --- */
#define DL_N 24000u                             /* 1,09 s a 22,05 kHz, per lato */
static int16_t dl[2][DL_N] ENG_POOL;
static uint32_t dl_w;
static float dl_lp[2], dl_hp[2];
static const uint16_t RV_L[4] = {1123, 1361, 1579, 1871};
static float rv[4][1871] ENG_POOL, rv_lp[4], rv_ap[2][347];
static uint32_t rv_w[4], rv_aw[2];
static float fx_l, fx_r, fx_pl, fx_pr;          /* uscita a mezza frequenza, attuale e precedente */
static float am[8], am_gain, am_crk[2][3], duck;

/* Il rumore di fondo, un campione a 22,05 kHz. Livello fisso: niente onde ne' raffiche, i quattro tipi hanno lo stesso volume.
 * Va in uscita da solo, dopo la batteria: ne' la cassa ne' gli effetti dal vivo lo muovono (lo muove PUMP, se lo si alza). */
static void ambience(float *l, float *r)
{
    float a = e_noise(), b = e_noise(), k;
    int32_t type = pj.g[G_AMB], i;
    static float tl, tr;                        /* TONE del rumore: da ovattato a pieno */
    static const float K[4][4] = {              /* due filtri (passa-basso, passa-alto), livello, ogni quanti campioni un granello */
        {0.55f, 0.160f, 0.1850f, 300.0f}, {0.25f, 0.020f, 0.2170f, 1500.0f}, {0.12f, 0.030f, 0.3290f, 0.0f}, {0.07f, 0.012f, 0.4090f, 0.0f}};
    const float *q = K[type & 3];
    float tc = 0.02f + 0.0098f * (float)pj.g[G_NTONE];
    am_gain += ((pj.g[G_NOISE] ? (float)pj.g[G_AMBLVL] * 0.01f : 0.0f) - am_gain) * 0.0004f;
    if (am_gain < 1e-5f) { *l = *r = 0.0f; return; }
    am[0] += (a - am[0]) * q[0]; am[1] += (am[0] - am[1]) * q[1];
    am[2] += (b - am[2]) * q[0]; am[3] += (am[2] - am[3]) * q[1];
    am[4] += (a - am[4]) * 0.5f; am[5] += (b - am[5]) * 0.5f;
    a = (am[0] - am[1]) + (type == 2 ? 0.10f * (a - am[4]) : 0.0f);         /* bosco: un filo di foglie sopra il vento */
    b = (am[2] - am[3]) + (type == 2 ? 0.10f * (b - am[5]) : 0.0f);
    if (q[3] > 0.0f && e_rnd() >> 8 < (uint32_t)(16777216.0f / q[3])) {     /* gocce o crepitii: tanti, piccoli e quasi uguali */
        uint32_t c = e_rnd() >> 31;
        k = (float)((e_rnd() >> 8) & 255u) / 255.0f;
        am_crk[c][2] = type ? 1.3f : 0.35f + 0.9f * k;
        am_crk[c][0] = 0.0f; am_crk[c][1] = (type ? 0.55f : 0.22f) + 0.15f * k;
    }
    for (i = 0; i < 2; i++) {
        float *c = am_crk[i], g = type ? 0.80f : 0.97f;
        c[0] += c[2] * c[1]; c[1] -= c[2] * c[0]; c[0] *= g; c[1] *= g;
    }
    a += am_crk[0][0] + 0.3f * am_crk[1][0]; b += am_crk[1][0] + 0.3f * am_crk[0][0];
    tl += (a - tl) * tc; tr += (b - tr) * tc;
    *l = tl * am_gain * q[2]; *r = tr * am_gain * q[2];
}

static void fx_tick(float in_r, float in_d, float dtime, float dfb, float rfb, float dk)  /* un campione a 22,05 kHz */
{
    float d[4], s, y, dl_l, dl_r;
    uint32_t i, rd;
    int32_t q;
    /* eco: ping-pong scuro */
    rd = (dl_w + DL_N - (uint32_t)dtime) % DL_N;
    dl_l = (float)dl[0][rd] * 3.0517578e-5f; dl_r = (float)dl[1][rd] * 3.0517578e-5f;
    dl_lp[0] += (dl_r * dfb + in_d - dl_lp[0]) * 0.42f; dl_hp[0] += (dl_lp[0] - dl_hp[0]) * 0.035f;
    dl_lp[1] += (dl_l * dfb - dl_lp[1]) * 0.42f; dl_hp[1] += (dl_lp[1] - dl_hp[1]) * 0.035f;
    q = (int32_t)(e_sat(dl_lp[0] - dl_hp[0]) * 32000.0f); dl[0][dl_w] = (int16_t)q;
    q = (int32_t)(e_sat((dl_lp[1] - dl_hp[1]) * 1.15f) * 32000.0f); dl[1][dl_w] = (int16_t)q;
    if (++dl_w >= DL_N) dl_w = 0;
    /* riverbero: due passa-tutto e quattro linee incrociate */
    s = in_r + 0.25f * (dl_l + dl_r) + 1e-12f;
    for (i = 0; i < 2u; i++) {
        uint32_t len = i ? 347u : 241u;
        y = rv_ap[i][rv_aw[i]];
        rv_ap[i][rv_aw[i]] = s + 0.62f * y;
        s = y - 0.62f * (s + 0.62f * y);
        if (++rv_aw[i] >= len) rv_aw[i] = 0;
    }
    for (i = 0; i < 4u; i++) { rv_lp[i] += (rv[i][rv_w[i]] - rv_lp[i]) * 0.45f; d[i] = rv_lp[i]; }
    y = 0.5f * (d[0] + d[1] + d[2] + d[3]);
    for (i = 0; i < 4u; i++) {
        rv[i][rv_w[i]] = s * (i & 1u ? -0.5f : 0.5f) + rfb * (d[i] - y);
        if (++rv_w[i] >= RV_L[i]) rv_w[i] = 0;
    }
    fx_pl = fx_l; fx_pr = fx_r;
    fx_l = (0.95f * (d[0] + 0.7f * d[2]) + 0.9f * dl_l) * dk;
    fx_r = (0.95f * (d[1] + 0.7f * d[3]) + 0.9f * dl_r) * dk;
}

/* ------------------------------------------------------- effetti dal vivo --- */
/* 16 effetti sul suono finito, finche' il tasto resta giu'. I primi 7 giocano col tempo (uno alla volta, l'ultimo premuto):
 * leggono un anello con l'ultimo mezzo secondo; gli altri si sommano. */
enum { FX_R8, FX_R16, FX_R32, FX_ROLL, FX_REV, FX_HALF, FX_STOP, FX_LOW, FX_HIGH, FX_RADIO, FX_CRUSH, FX_GATE, FX_ECHO, FX_SPACE, FX_FLANGE, FX_NOKICK, NFX };
#define RG_N 24576u                             /* 0,56 s stereo */
static int16_t rg[RG_N][2] ENG_POOL;
static uint32_t rg_w;
static volatile uint32_t fx_mask;               /* gli effetti tenuti: li scrive il ciclo principale */
static volatile uint8_t fx_time = 255;          /* l'effetto di tempo premuto per ultimo */
static float fa[NFX];                           /* quanto e' entrato ciascuno, 0..1 */
static uint8_t ft_now = 255;
static uint32_t ft_anchor, ft_n, fx_hn;
static float ft_pos, ft_rate, fx_swp, fx_lfo, fx_z[8], fx_hl, fx_hr, fx_gp, fx_gs;

static void fx_block(uint32_t n)                /* lo stato per blocco: rampe d'entrata e d'uscita, senza scatti */
{
    uint32_t i, m = fx_mask;
    uint8_t t = fx_time;
    for (i = 0; i < NFX; i++) {
        float to = m >> i & 1u ? 1.0f : 0.0f;
        if (i < 7u && t != i) to = 0.0f;
        fa[i] = to;
    }
    if (t < 7u && (m >> t & 1u)) {
        if (ft_now != t) { ft_now = t; ft_anchor = rg_w; ft_n = 0; ft_pos = 0.0f; ft_rate = 1.0f; }
    } else ft_now = 255;
    if (m & (1u << FX_LOW | 1u << FX_HIGH)) { fx_swp += (float)n / ESR * (0.35f + 0.04f * (float)pj.g[G_FXS]); if (fx_swp > 1.0f) fx_swp = 1.0f; }
    else fx_swp = 0.0f;
}
static float svf(float x, float g, float k, float *z, int out)  /* 0 basso, 1 alto, 2 banda */
{
    float a = 1.0f / (1.0f + g * (g + k)), hp = (x - (g + k) * z[0] - z[1]) * a, bp = g * hp + z[0], lp = g * bp + z[1];
    z[0] = g * hp + bp; z[1] = g * bp + lp;
    return out == 0 ? lp : out == 1 ? hp : bp;
}
static float fx_cut(float f) { return e_tan(3.14159265f * e_min(f, 10500.0f) / ESR); }
static void fx_render(float *l, float *r, uint32_t n, float gate0)   /* gate0: campioni al prossimo step */
{
    static float ta, amt[NFX];
    float depth = 0.01f * (float)pj.g[G_FXD], res = 1.3f - 0.011f * (float)pj.g[G_FXC], mix = 0.01f * (float)pj.g[G_FXM], st = 1.0f / 200.0f;
    float gl = 0, gh = 0, gr = fx_cut(1250.0f), beat = sq_len * 4.0f;
    uint32_t i, k, any = 0, base = (uint32_t)(sq_len * 2.0f), spd = (uint32_t)pj.g[G_FXS];
    int hold = ft_now <= FX_ROLL;               /* le ripetizioni tengono fermo l'anello */
    for (k = 0; k < NFX; k++) if (fa[k] != 0.0f || amt[k] > 0.0001f) any |= 1u << k;
    if (any >> FX_LOW & 1u) gl = fx_cut(9500.0f * e_exp2(-fx_swp * (1.0f + 6.2f * depth)));
    if (any >> FX_HIGH & 1u) gh = fx_cut(40.0f * e_exp2(fx_swp * (1.0f + 6.2f * depth)));
    for (i = 0; i < n; i++) {
        float x = l[i], y = r[i], wl = x, wr = y;
        if (!hold) {
            rg[rg_w][0] = (int16_t)(e_max(-1.0f, e_min(1.0f, x * 0.5f)) * 32000.0f); rg[rg_w][1] = (int16_t)(e_max(-1.0f, e_min(1.0f, y * 0.5f)) * 32000.0f);
            if (++rg_w >= RG_N) rg_w = 0;
        }
        if (ft_now < 7u) {
            uint32_t len = base, p, at;         /* base: un ottavo */
            float e;
            ta += (1.0f - ta) * 0.02f;
            if (ft_now == FX_R16) len = base / 2u;
            if (ft_now == FX_R32) len = base / 4u;
            if (ft_now == FX_ROLL) { uint32_t q = (uint32_t)((float)ft_n / beat); len = base >> (q > 4u ? 4u : q); }     /* sempre piu' fitto, una volta a battito */
            if (ft_now == FX_REV) while (len > 11800u) len /= 2u;
            if (len > RG_N - 600u) len /= 2u;
            if (len < 64u) len = 64u;
            p = ft_n % len;
            if (ft_now <= FX_ROLL) at = ft_anchor + RG_N * 2u - len + p;
            else if (ft_now == FX_REV) at = rg_w + RG_N * 2u - 2u - 2u * p;
            else if (ft_now == FX_HALF) { len = base > 22000u ? base / 2u : base; p = ft_n % len; at = rg_w + RG_N * 2u - 1u - (p + 1u) / 2u; }
            else {                              /* STOP: il nastro rallenta e si ferma */
                float lag; ft_rate -= (0.6f + 0.02f * (float)spd) / ESR; if (ft_rate < 0.0f) ft_rate = 0.0f;
                ft_pos += 1.0f - ft_rate; lag = ft_pos > (float)(RG_N - 8u) ? (float)(RG_N - 8u) : ft_pos;
                at = rg_w + RG_N * 2u - 1u - (uint32_t)lag; p = 200u; len = 400u;
            }
            at %= RG_N;
            e = p < 48u ? (float)p / 48.0f : len - p < 48u ? (float)(len - p) / 48.0f : 1.0f;
            if (ft_now == FX_STOP) e = ft_rate < 0.15f ? ft_rate / 0.15f : 1.0f;
            wl = (float)rg[at][0] * 6.25e-5f * e; wr = (float)rg[at][1] * 6.25e-5f * e;
            ft_n++;
            x += (wl - x) * ta; y += (wr - y) * ta;
        } else if (ta > 0.0f) { ta -= 0.004f; if (ta < 0.0f) ta = 0.0f; x *= 1.0f - 0.5f * ta; y *= 1.0f - 0.5f * ta; }
        if (any & ~127u) {
            for (k = FX_LOW; k <= FX_FLANGE; k++) if (any >> k & 1u) { amt[k] += (fa[k] - amt[k]) * st; if (fa[k] == 0.0f && amt[k] < 0.0001f) amt[k] = 0.0f; }
            if (any >> FX_FLANGE & 1u) {
                float d, tri; uint32_t q; fx_lfo += (0.08f + 0.012f * (float)spd) / ESR; if (fx_lfo >= 1.0f) fx_lfo -= 1.0f;
                tri = fx_lfo < 0.5f ? 2.0f * fx_lfo : 2.0f - 2.0f * fx_lfo; d = 20.0f + 260.0f * tri; q = (uint32_t)d;
                if (!hold) { uint32_t q0 = (rg_w + RG_N - 1u - q) % RG_N, q1 = (q0 + RG_N - 1u) % RG_N; float f = d - (float)q, a = 0.9f * amt[FX_FLANGE] * mix;
                    x += a * 6.25e-5f * ((float)rg[q0][0] * (1.0f - f) + (float)rg[q1][0] * f); y -= a * 6.25e-5f * ((float)rg[q0][1] * (1.0f - f) + (float)rg[q1][1] * f); x *= 1.0f - 0.25f * a; y *= 1.0f - 0.25f * a; }
            }
            if (any >> FX_LOW & 1u) { x += (svf(x, gl, res, fx_z, 0) - x) * amt[FX_LOW]; y += (svf(y, gl, res, fx_z + 2, 0) - y) * amt[FX_LOW]; }
            if (any >> FX_HIGH & 1u) { x += (svf(x, gh, res, fx_z + 4, 1) - x) * amt[FX_HIGH]; y += (svf(y, gh, res, fx_z + 6, 1) - y) * amt[FX_HIGH]; }
            if (any >> FX_RADIO & 1u) { static float zr[2]; float m = 1.7f * e_sat(3.2f * svf(0.5f * (x + y), gr, 0.7f, zr, 2)) * 0.45f, a = amt[FX_RADIO] * mix; x += (m - x) * a; y += (m - y) * a; }
            if (any >> FX_CRUSH & 1u) {
                float lv = 5.0f + 60.0f * (1.0f - depth) * (1.0f - depth), a = amt[FX_CRUSH] * mix;
                if (fx_hn == 0u) { fx_hl = (float)(int32_t)(x * lv + (x < 0 ? -0.5f : 0.5f)) / lv; fx_hr = (float)(int32_t)(y * lv + (y < 0 ? -0.5f : 0.5f)) / lv; fx_hn = 2u + (uint32_t)(14.0f * depth); }
                fx_hn--; x += (fx_hl - x) * a; y += (fx_hr - y) * a;
            }
            if (any >> FX_GATE & 1u) {
                float p = sq_play ? sq_len - (gate0 - (float)i) : fx_gp, on, a = amt[FX_GATE] * (0.4f + 0.6f * depth); fx_gp += 1.0f; if (fx_gp >= sq_len) fx_gp = 0.0f;
                if (spd > 66u) p = p * 2.0f; else if (spd < 20u) p = p * 0.999f;
                while (p >= sq_len) p -= sq_len;
                while (p < 0.0f) p += sq_len;
                on = p < sq_len * 0.5f ? 1.0f : 0.0f; fx_gs += (on - fx_gs) * 0.02f; x *= 1.0f - a * (1.0f - fx_gs); y *= 1.0f - a * (1.0f - fx_gs);
            }
        }
        l[i] = x; r[i] = y;
    }
}

/* ---------------------------------------------------------------- render --- */
#define E_BLK 256u
static float e_l[E_BLK], e_r[E_BLK], e_sr[E_BLK], e_sd[E_BLK], e_dk[E_BLK];
static float e_gain, e_dt = 8000.0f;
static void (*eng_note_out)(uint32_t t, uint32_t vel);

static void voice_render(voice_t *v, const int8_t *p, uint32_t n)
{
    float g = 0.0001f * (float)p[P_LEVEL] * (float)p[P_LEVEL] * v->vel * (0.45f + 0.55f * v->vel);
    float pan = (float)p[P_PAN] * 0.01f, gl = g * (pan > 0 ? 1.0f - 1.7f * pan : 1.0f), gr = g * (pan < 0 ? 1.0f + 1.7f * pan : 1.0f);
    float sr = g * 0.0001f * (float)p[P_REV] * (float)p[P_REV], sd = g * 0.0001f * (float)p[P_DLY] * (float)p[P_DLY];
    float drv = 1.0f + 0.07f * (float)p[P_DRIVE], comp = 1.0f / (1.0f + 0.018f * (float)p[P_DRIVE]);
    float fg = 0, fa = 0, fk = 1.15f;
    int32_t tone = p[P_TONE];
    uint32_t i = 0;
    if (tone) {
        float f = tone < 0 ? 15000.0f * e_exp2((float)tone * 0.13f) : 25.0f * e_exp2((float)tone * 0.15f);
        fg = e_tan(3.14159265f * e_min(f, 10500.0f) / ESR);
        fa = 1.0f / (1.0f + fg * (fg + fk));
    }
    if (v->wait) {
        if (v->wait >= (int32_t)n) { v->wait -= (int32_t)n; if (v->stop > 0) v->stop -= (int32_t)n; return; }
        i = (uint32_t)v->wait;
        if (v->stop >= 0) v->stop = v->stop > v->wait ? v->stop : v->wait;
        v->wait = 0;
    }
    for (; i < n; i++) {
        float x = v->a + (v->b - v->a) * v->frac;
        v->frac += v->inc;
        while (v->frac >= 1.0f) { v->frac -= 1.0f; v->a = v->b; v->b = voice_next(v); }
        if (tone) {
            float hp = (x - (fg + fk) * v->z1 - v->z2) * fa, bp = fg * hp + v->z1, lp = fg * bp + v->z2;
            v->z1 = fg * hp + bp; v->z2 = fg * bp + lp;
            x = tone < 0 ? lp : hp;
        }
        if (v->atk < 1.0f) { v->atk = e_min(v->atk + v->datk, 1.0f); }
        x *= v->env * v->atk;
        v->env *= v->dec;
        if (p[P_DRIVE]) x = e_sat(x * drv) * comp;
        if (v->stop >= 0 && (int32_t)i >= v->stop) { v->fade -= 0.0055f; if (v->fade <= 0.0f) { v->on = 0; return; } }
        x *= v->fade;
        e_l[i] += x * gl; e_r[i] += x * gr; e_sr[i] += x * sr; e_sd[i] += x * sd;
    }
    if (v->stop >= 0) v->stop = v->stop > (int32_t)n ? v->stop - (int32_t)n : 0;
    if (v->pos > v->n + 2u || v->env < 2e-5f) v->on = 0;
}

static void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static const float DT[5] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};     /* in ottavi */
    uint32_t i, t, kick = n;
    float pumpk = 0.01f * (float)pj.g[G_PUMP], gain = (float)master_q12 / 4096.0f * 8300000.0f;
    float dt, gate0, thr, dfb = 0.0085f * (float)pj.g[G_DFB], rfb = 0.70f + 0.0027f * (float)pj.g[G_REVSIZE], dkc;
    if (want_stop) { want_stop = 0; sq_ext = 0; eng_transport(0); }
    if (want_play) { uint32_t c = want_play == 2u ? 16u : 0u; want_play = 0; sq_ext = 0; eng_transport(1); sq_cnt = c; }
    sq_len = ESR * 15.0f / (float)(pj.g[G_TEMPO] < 40 ? 40 : pj.g[G_TEMPO]);
    fx_block(n);
    dt = e_min(sq_len * DT[pj.g[G_DTIME] % 5], (float)DL_N - 2.0f);  /* mezza frequenza: uno step = sq_len / 2 */
    e_dt = dt;
    gate0 = sq_next;
    if (sq_play && !sq_ext) {
        while (sq_next < (float)n) {
            if (sq_cnt) { if (!(sq_cnt & 3u)) click(sq_next, sq_cnt == 16u); sq_cnt--; }       /* conteggio: quattro clic, poi si parte */
            else sq_advance(sq_next);
            sq_next += sq_len;
        }
        sq_next -= (float)n;
    }
    if (mc_run && !sq_clkout) { mc_run = 0; if (eng_rt_out) eng_rt_out(0xFCu); }
    if (mc_run) {                               /* 24 clock per quarto: sei per step */
        while (mc_next < (float)n) { if (eng_rt_out) eng_rt_out(0xF8u); mc_next += sq_len / 6.0f; }
        mc_next -= (float)n;
    }
    while (live_r != live_w) {
        uint32_t q = live_q[live_r & 15u];
        voice_start(q & 255u, (float)(q >> 8 & 127u) / 127.0f, (int32_t)(q >> 16 & 127u) - 64, 0);
        if ((q & 255u) == 0u && !(fx_mask >> FX_NOKICK & 1u)) kick = 0;
        if (eng_note_out) eng_note_out(q & 255u, q >> 8 & 127u);
        live_r++;
    }
    for (i = 0; i < NPEND; i++) {
        if (!pend[i].on) continue;
        if (pend[i].at < (float)n) {
            if (pend[i].t == 0u && fx_mask >> FX_NOKICK & 1u) { pend[i].on = 0; continue; }      /* NO KICK: la cassa salta */
            int32_t at = pend[i].at > 0.0f ? (int32_t)pend[i].at : 0;
            voice_start(pend[i].t, (float)pend[i].vel / 127.0f, pend[i].semi, at);
            if (pend[i].t == 0u && (uint32_t)at < kick) kick = (uint32_t)at;
            if (eng_note_out) eng_note_out(pend[i].t, pend[i].vel);
            pend[i].on = 0;
        } else pend[i].at -= (float)n;
    }
    for (i = 0; i < n; i++) {                   /* la cassa fa posto a se stessa in eco e riverbero, e nel rumore solo quanto dice PUMP (di fabbrica 0) */
        if (i >= kick && duck < 1.0f && kick < n) { duck += 0.02f; if (duck >= 1.0f) kick = n; }
        else duck *= 0.99982f;
        e_dk[i] = e_min(duck, 1.0f);
        e_l[i] = e_r[i] = e_sr[i] = e_sd[i] = 0.0f;
    }
    if (fx_mask >> FX_NOKICK & 1u) for (i = 0; i < 2u; i++) if (vo[0][i].on && vo[0][i].stop < 0) vo[0][i].stop = 0;
    for (t = 0; t < NT; t++) {
        if (vo[t][0].on) voice_render(&vo[t][0], pj.p[t], n);
        if (vo[t][1].on) voice_render(&vo[t][1], pj.p[t], n);
    }
    {   /* ECHO e SPACE: tutta la batteria mandata in eco o in riverbero, con code lunghe */
        static float ec, spc; float e1 = fa[FX_ECHO], s1 = fa[FX_SPACE];
        thr = 0.01f * (float)pj.g[G_FXM];
        if (e1 + s1 + ec + spc > 0.001f) for (i = 0; i < n; i++) {
            float m = 0.5f * (e_l[i] + e_r[i]);
            ec += (e1 - ec) * 0.004f; spc += (s1 - spc) * 0.004f;
            e_sd[i] += m * 0.9f * ec * thr; e_sr[i] += m * 0.55f * spc * thr;
            e_l[i] *= 1.0f - 0.35f * spc; e_r[i] *= 1.0f - 0.35f * spc;
        }
        if (e1 > 0.0f && dfb < 0.55f + 0.33f * thr) dfb = 0.55f + 0.33f * thr;
        if (s1 > 0.0f) rfb = 0.96f;
    }
    for (i = 0; i + 1u < n; i += 2u) {
        float ml, mr;
        dkc = 1.0f - 0.46f * e_dk[i];
        fx_tick(0.5f * (e_sr[i] + e_sr[i + 1u]), 0.5f * (e_sd[i] + e_sd[i + 1u]), dt, dfb, rfb, dkc);
        ml = 0.5f * (fx_pl + fx_l); mr = 0.5f * (fx_pr + fx_r);
        e_l[i] += ml; e_r[i] += mr; e_l[i + 1u] += fx_l; e_r[i + 1u] += fx_r;
    }
    fx_render(e_l, e_r, n, gate0);
    for (i = 0; i < n; i++) {
        static float nl, nr, pl, pr;            /* rumore a mezza frequenza: attuale e precedente */
        float x, y, k = 1.0f - 0.92f * pumpk * e_dk[i];
        if (!(i & 1u)) { pl = nl; pr = nr; ambience(&nl, &nr); x = 0.5f * (pl + nl); y = 0.5f * (pr + nr); } else { x = nl; y = nr; }
        x = e_sat(e_l[i] * 1.05f) + x * k; y = e_sat(e_r[i] * 1.05f) + y * k;
        if (ck_env > 0.001f) {                  /* il clic, fuori da effetti e pompa */
            if (ck_wait > 0) ck_wait--;
            else {
                float u = 2.0f * ck_ph - 1.0f, c = 4.0f * u * (1.0f - (u < 0.0f ? -u : u)) * ck_env;
                x += c; y += c;
                ck_ph += ck_inc; if (ck_ph >= 1.0f) ck_ph -= 1.0f;
                ck_env *= 0.9985f;
            }
        }
        x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; y = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
        e_gain += (gain - e_gain) * 0.004f;
        lr[2u * i] = (int32_t)(x * e_gain);
        lr[2u * i + 1u] = (int32_t)(y * e_gain);
    }
}

static void eng_silence(void)
{
    uint32_t t, i;
    want_stop = 1;
    fx_mask = 0; fx_time = 255;
    for (i = 0; i < RG_N; i++) rg[i][0] = rg[i][1] = 0;
    for (t = 0; t < NT; t++) vo[t][0].on = vo[t][1].on = 0;
    for (i = 0; i < DL_N; i++) dl[0][i] = dl[1][i] = 0;
    for (t = 0; t < 4u; t++) for (i = 0; i < RV_L[t]; i++) rv[t][i] = 0.0f;
}
