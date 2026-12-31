/* SPDX-License-Identifier: GPL-3.0-or-later */
/* UNDERSTORY: drum machine foley per organic house. Tasti neri = 11 suoni, tasti bianchi = 16 step. */
#define ENG_POOL PLAT_POOL
#include "engine.h"
#include "presets.h"
#include "draw.h"
#include "scene.h"

/* ---------------------------------------------------------------- colori --- */
#define K_BG 0x060607u
#define K_CARD 0x101314u
#define K_LINE 0x22282Au
#define K_DIM 0x566063u
#define K_GREY 0x8E989Au
#define K_TEXT 0xF1EBDAu
#define K_REC 0xE4573Du
static const rgb_t TC[NT] = {0xE07A4Bu, 0xD99A4Eu, 0xE3BE5Au, 0xC9A779u, 0x9EBE68u, 0xD8CD8Cu, 0x7FAE6Eu, 0x5FB3A6u, 0x7CB7D9u, 0xA9A5D6u, 0xD793AAu};
static const char *const TN[NT] = {"KICK", "THUD", "SNAP", "WOOD", "PAPER", "CLOTH", "MOTION", "SHAKE", "WATER", "GLASS", "METAL"};

/* -------------------------------------------------------------- parametri --- */
enum { F_NUM, F_SIGN, F_SEMI, F_PAN, F_TONE, F_AMB, F_DT, F_BPM, F_PCT, F_SAVE, F_CLOCK, F_CLICK, F_KEYS };
enum { S_AUTO, S_CLKOUT, S_CLICK, S_KEYS, NOPT };   /* SETUP: valgono per tutto lo strumento, non per il progetto (global = 2) */
typedef struct { const char *name; uint8_t global, id, fmt, inc; int16_t lo, hi; } par_t;
static const char *const FXN[NFX] = {"REPEAT 1/8", "REPEAT 1/16", "REPEAT 1/32", "ROLL", "REVERSE", "HALF SPEED", "TAPE STOP", "LOW PASS", "HIGH PASS", "RADIO", "CRUSH", "GATE", "ECHO", "SPACE", "FLANGER", "NO KICK"};
static const char *const FXS[NFX] = {"1/8", "1/16", "1/32", "ROLL", "REV", "HALF", "STOP", "LOW", "HIGH", "RAD", "CRSH", "GATE", "ECHO", "SPC", "FLNG", "KICK"};
static const char *const PAGE[7] = {"SOUND", "FEEL", "SPACE", "NOISE", "TIME", "LIVE FX", "SETUP"};
static const uint8_t PAGE_BTN[5] = {B_EDIT, B_ENV, B_FX, B_LFO, B_GLO};
static const par_t PAR[7][4] = {
    {{"PITCH", 0, P_PITCH, F_SEMI, 1, -24, 24}, {"DECAY", 0, P_DECAY, F_NUM, 2, 0, 100}, {"TONE", 0, P_TONE, F_TONE, 2, -50, 50}, {"LEVEL", 0, P_LEVEL, F_NUM, 2, 0, 100}},
    {{"START", 0, P_START, F_PCT, 2, 0, 100}, {"ATTACK", 0, P_ATTACK, F_NUM, 2, 0, 100}, {"HUMAN", 0, P_HUMAN, F_PCT, 2, 0, 100}, {"CHANCE", 0, P_CHANCE, F_PCT, 5, 0, 100}},
    {{"PAN", 0, P_PAN, F_PAN, 2, -50, 50}, {"REVERB", 0, P_REV, F_NUM, 2, 0, 100}, {"ECHO", 0, P_DLY, F_NUM, 2, 0, 100}, {"WARMTH", 0, P_DRIVE, F_NUM, 2, 0, 100}},
    {{"TYPE", 1, G_AMB, F_AMB, 1, 0, 3}, {"AMOUNT", 1, G_AMBLVL, F_NUM, 2, 0, 100}, {"TONE", 1, G_NTONE, F_NUM, 2, 0, 100}, {"PUMP", 1, G_PUMP, F_NUM, 2, 0, 100}},
    {{"SWING", 1, G_SWING, F_PCT, 2, 0, 60}, {"ECHO T", 1, G_DTIME, F_DT, 1, 0, 4}, {"REPEATS", 1, G_DFB, F_PCT, 2, 0, 90}, {"TAIL", 1, G_REVSIZE, F_NUM, 2, 0, 100}},
    {{"DEPTH", 1, G_FXD, F_NUM, 2, 0, 100}, {"SPEED", 1, G_FXS, F_NUM, 2, 0, 100}, {"COLOR", 1, G_FXC, F_NUM, 2, 0, 100}, {"MIX", 1, G_FXM, F_PCT, 2, 10, 100}},
    {{"SAVING", 2, S_AUTO, F_SAVE, 1, 0, 1}, {"CLOCK", 2, S_CLKOUT, F_CLOCK, 1, 0, 1}, {"CLICK", 2, S_CLICK, F_CLICK, 1, 0, 2}, {"KEYS", 2, S_KEYS, F_KEYS, 1, 0, 1}},
};
static const char *const AMB_N[4] = {"RAIN", "VINYL", "FOREST", "SEA"};
static const char *const DT_N[5] = {"1/16", "1/16.", "1/8", "1/8.", "1/4"};
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;

typedef struct { uint32_t magic; uint8_t slot, used, opt, rsv; } settings_t;   /* opt: le scelte di SETUP (opt_unpack); 0 = come esce di fabbrica */
#define SET_MAGIC 0x3153534Du
static settings_t set;
static int8_t opt[NOPT] = {1, 0, 1, 0};         /* salva da solo; niente clock in uscita; clic quando registra; tasti a forza fissa */
#define N_UNDO 8u
static project_t hist[N_UNDO];                  /* hist[0..h_n): da annullare, il piu' recente in cima; poi h_redo da rifare */
static uint8_t h_n, h_redo, dirty;
static uint8_t work_due, set_due, hold_save;    /* il lavoro in corso e le impostazioni aspettano di essere scritti */
static uint32_t work_t;
static step_t clip[16];                         /* una battuta di una traccia, copiata */
static uint8_t clip_ok;

/* ---------------------------------------------------------------- stato UI --- */
#define D_HEAD 1u
#define D_CARD 2u
#define D_STEPS 4u
#define D_LANES 8u
#define D_KNOBS 16u
#define D_ALL 31u
static struct {
    uint32_t keys, btn, redraw, msg_until, trig[NT], flash_t[NT], down_t[16];
    char msg[2][20];
    uint8_t cur, page, bar, follow, rec, used_combo, cine, strip, perf;
    uint8_t next_slot, rec_snap, help, hold_b;  /* slot in attesa della fine della battuta (+1); registrazione gia' annullabile; scheda d'aiuto (tasto + 1) */
    uint16_t snapd;                             /* step tenuti il cui cambio e' gia' annullabile */
    uint32_t anim_t, cap_until, hold_t, rot_t, tap_t[4], tap_n;
    char cap[2][20];
    uint16_t held, fresh, turned, fxk, fxl;               /* step tenuti premuti; appena accesi; modificati mentre erano tenuti */
    int32_t step;
} ui;

static void t_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void t_int(int32_t v, char *b)
{
    char t[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}
void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 19u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 19u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    ui.redraw |= D_HEAD;
}
static uint32_t bars(void) { return (uint32_t)clamp(pj.g[G_BARS], 1, 4); }
/* I suoni in ordine di traccia: 8 kick, 12 per traccia, e dopo quelli di ogni traccia i suoi XTRA, che nella banca stanno in coda (cosi' i vecchi salvataggi restano validi). */
static uint32_t snd_turn(uint32_t cur, int32_t e)
{
    uint8_t ord[N_SOUNDS];
    uint32_t t, k, n = 0, b = 0, x = 128, at = 0;
    for (t = 0; t < NT; t++) {
        for (k = 0; k < (t ? 12u : 8u); k++) ord[n++] = (uint8_t)b++;
        for (k = 0; k < XTRA[t]; k++) ord[n++] = (uint8_t)x++;
    }
    for (k = 0; k < n; k++) if (ord[k] == cur) at = k;
    e = ((int32_t)at + e) % (int32_t)n;
    return ord[e < 0 ? e + (int32_t)n : e];
}
static const sound_t *cur_sound(void) { return &SOUNDS[(uint8_t)pj.p[ui.cur][P_SOUND] % N_SOUNDS]; }

/* ----------------------------------------------------------- piattaforma --- */
static void note_out(uint32_t t, uint32_t vel)   /* ogni colpo esce anche in MIDI, canale 10, note 36..46 */
{
    plat_midi_send(0x09u | 0x99u << 8 | (36u + t) << 16 | (vel ? vel : 1u) << 24, TO_USB);
    plat_midi_send(0x08u | 0x89u << 8 | (36u + t) << 16, TO_USB);
}
static void rt_out(uint32_t st) { plat_midi_send(0x0Fu | st << 8, TO_USB); }      /* clock in uscita: un byte solo */
static uint32_t read_keys(void)                 /* con la forza accesa i tasti arrivano da lib/touch */
{
    if (touch_is_on()) { touch_poll(); return touch_keys(); }
    return plat_keys();
}
static uint32_t key_vel(uint32_t k, uint32_t def)
{
    uint32_t v;
    if (!touch_is_on()) return def;
    v = touch_sensed(k) ? touch_vel(k) : touch_vel_contact(k);
    return v ? (v > 127u ? 127u : v) : def;
}
static void midi_in(void)
{
    uint32_t pkt; int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        if (st >= 0xF8u) eng_clock(st);
        else if ((st & 0xF0u) == 0x90u && d2 && d1 >= 36u && d1 < 36u + NT)
            voice_start(d1 - 36u, (float)d2 / 127.0f, 0, 0);
    }
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    midi_in();
    eng_render(lr, n, master_q12);
}
void app_panic(void) { eng_silence(); }

static int pj_ok(const project_t *q)            /* un salvataggio rovinato non deve arrivare al motore */
{
    uint32_t t, k;
    if (q->magic != PJ_MAGIC || q->g[G_BARS] < 1 || q->g[G_BARS] > 4 || q->g[G_PRESET] < 0 || q->g[G_TEMPO] < 60 || q->g[G_TEMPO] > 180 || q->g[G_NOISE] < 0 || q->g[G_NOISE] > 1 || q->g[G_PRESET] >= (int32_t)N_PRESETS) return 0;
    for (k = 3; k < 6u; k++) for (t = 0; t < 4u; t++) if (q->g[PAR[k][t].id] < PAR[k][t].lo || q->g[PAR[k][t].id] > PAR[k][t].hi) return 0;
    for (t = 0; t < NT; t++) {
        if ((uint8_t)q->p[t][P_SOUND] >= N_SOUNDS) return 0;
        for (k = 0; k < 12u; k++) { const par_t *a = &PAR[k / 4u][k % 4u]; if (q->p[t][a->id] < a->lo || q->p[t][a->id] > a->hi) return 0; }
        for (k = 0; k < NS; k++) if (q->s[t][k].vel > 127u || q->s[t][k].pitch < -24 || q->s[t][k].pitch > 24) return 0;
    }
    return 1;
}
static project_t io;                            /* copia di lavoro per leggere dalla flash */
/* Il lavoro in corso si salva da solo in OBJ_WORK, mai in uno slot: da fermi, 2,5 s dopo l'ultimo cambio (scrivere
 * nella flash zittisce il suono per qualche millisecondo, quindi mai mentre suona). */
static void changed(void) { work_due = 1; work_t = plat_ms(); }
static void edited(void) { dirty = 1; changed(); }
static void opt_unpack(void)
{
    uint32_t o = set.opt;
    opt[S_AUTO] = (int8_t)!(o & 1u); opt[S_CLKOUT] = (int8_t)(o >> 1 & 1u);
    opt[S_CLICK] = (int8_t)(((o >> 2 & 3u) + 1u) % 3u); opt[S_KEYS] = (int8_t)(o >> 4 & 1u);
}
static void opt_apply(void) { sq_clkout = (uint8_t)opt[S_CLKOUT]; }
static void settings_save(void)
{
    set.opt = (uint8_t)(!opt[S_AUTO] | opt[S_CLKOUT] << 1 | ((uint32_t)(opt[S_CLICK] + 2) % 3u) << 2 | opt[S_KEYS] << 4);
    plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    set_due = 0;
}
static void work_save(void)
{
    pj.rsv = dirty;                             /* alla riaccensione SAVE resta acceso se c'era lavoro non messo in uno slot */
    plat_store_save(OBJ_WORK, &pj, sizeof pj);
    work_due = 0;
}
static int slot_load(uint32_t i)
{
    if (plat_store_load(OBJ_PJ0 + i, &io, sizeof io) != (int)sizeof io || !pj_ok(&io)) return -1;
    pj = io;
    dirty = 0;
    changed();
    return 0;
}
static void load_all(void)                      /* dalla flash: impostazioni, poi il lavoro in corso o l'ultimo slot */
{
    preset_load(&pj, PRESET_HOME, 0);           /* prima accensione: BARE, il preset vuoto */
    dirty = 0;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.slot >= N_SLOTS) {
        set.magic = SET_MAGIC; set.slot = 0; set.used = 0; set.opt = 0; set.rsv = 0;
    }
    opt_unpack();
    opt_apply();
    if (opt[S_AUTO] && plat_store_load(OBJ_WORK, &io, sizeof io) == (int)sizeof io && pj_ok(&io)) { pj = io; dirty = pj.rsv != 0; }
    else if (set.used) slot_load(set.slot);
    work_due = 0; set_due = 0; h_n = h_redo = 0;
}
void app_init(void)
{
    eng_note_out = note_out;
    eng_rt_out = rt_out;
    load_all();
    { uint32_t i; for (i = 0; i < NT; i++) sq_skip[i] = -1; }
}
int app_backup_playing(void) { return sq_play; }
void app_backup_flush(void) { if (set_due) settings_save(); if (work_due && opt[S_AUTO]) work_save(); }
void app_backup_hold(int on) { hold_save = (uint8_t)(on != 0); }
void app_backup_restored(void) { load_all(); ui.redraw = 31u; }

/* ---------------------------------------------------------------- azioni --- */
static void keep_undo(void)                     /* prima di un cambio: fino a N_UNDO passi indietro, il piu' vecchio si perde */
{
    uint32_t i;
    if (h_n == N_UNDO) { for (i = 1; i < N_UNDO; i++) hist[i - 1u] = hist[i]; h_n--; }
    hist[h_n++] = pj;
    h_redo = 0;
}
static void slot_say(const char *a, uint32_t i) { char t[8]; t_int((int32_t)i + 1, t); app_say(a, t); }
static void slot_save(uint32_t i)
{
    if (plat_store_save(OBJ_PJ0 + i, &pj, sizeof pj) != 0) { app_say("ERROR", "NOT SAVED"); return; }
    set.slot = (uint8_t)i; set.used = 1; dirty = 0;
    settings_save();
    changed();
    slot_say("SAVED", i);
}
static void slot_open(uint32_t i)               /* carica uno slot; quello che c'era resta annullabile */
{
    ui.next_slot = 0;
    if (plat_store_load(OBJ_PJ0 + i, &io, sizeof io) != (int)sizeof io || !pj_ok(&io)) { slot_say("EMPTY", i); return; }
    keep_undo();
    pj = io;
    dirty = 0;
    changed();
    set.slot = (uint8_t)i;
    if (ui.bar >= (uint32_t)pj.g[G_BARS]) ui.bar = 0;
    slot_say("LOADED", i);
    ui.redraw = 31u;
}
static void undo_step(int redo)
{
    if (redo ? !h_redo : !h_n) { app_say(redo ? "REDO" : "UNDO", "NOTHING LEFT"); return; }
    io = pj;
    if (redo) { pj = hist[h_n]; hist[h_n++] = io; h_redo--; }
    else { pj = hist[--h_n]; hist[h_n] = io; h_redo++; }
    edited();
    if (ui.bar >= (uint32_t)pj.g[G_BARS]) ui.bar = 0;
    app_say(redo ? "REDONE" : "UNDONE", "");
    ui.redraw = 31u;
}
static void tap_tempo(uint32_t now)             /* SEL + SEQ a tempo: la media degli ultimi quattro colpi */
{
    uint32_t k, d;
    char t[8];
    if (ui.tap_n && now - ui.tap_t[(ui.tap_n - 1u) & 3u] > 2000u) ui.tap_n = 0;
    ui.tap_t[ui.tap_n++ & 3u] = now;
    if (ui.tap_n < 2u) { app_say("TAP", "TEMPO"); return; }
    k = ui.tap_n < 4u ? ui.tap_n : 4u;
    d = (now - ui.tap_t[(ui.tap_n - k) & 3u]) / (k - 1u);
    if (!d) return;
    pj.g[G_TEMPO] = (int16_t)clamp((int32_t)((60000u + d / 2u) / d), 60, 180);
    edited();
    t_int(pj.g[G_TEMPO], t);
    app_say("TAP", t);
    ui.redraw |= 1u | 16u;
}
/* effetti dal vivo: fxk quelli tenuti sui tasti, fxl quelli bloccati (SEL + tasto) */
static void fx_set(void)
{
    uint32_t m = (uint32_t)(ui.fxk | ui.fxl), i;
    if (fx_time > 6u || !(m >> fx_time & 1u)) { uint8_t t = 255; for (i = 0; i < 7u; i++) if (m >> i & 1u) t = (uint8_t)i; fx_time = t; }
    fx_mask = m;
    ui.redraw |= D_STEPS;
}
static void fx_key(uint32_t i, int down, int lock)
{
    uint16_t b = (uint16_t)(1u << i);
    if (down) {
        if (lock) ui.fxl ^= b; else if (ui.fxl & b) ui.fxl &= (uint16_t)~b; else ui.fxk |= b;
        if (i < 7u && ((ui.fxk | ui.fxl) & b)) fx_time = (uint8_t)i;
        app_say("FX", FXN[i]);
    } else ui.fxk &= (uint16_t)~b;
    fx_set();
}
static void preset_turn(int32_t e, int sounds_only)
{
    int32_t pos = ((int32_t)preset_pos((uint32_t)pj.g[G_PRESET]) + e) % (int32_t)N_PRESETS, i;   /* la manopola scorre la lista, non gli indici */
    if (pos < 0) pos += (int32_t)N_PRESETS;
    i = (int32_t)preset_at((uint32_t)pos);
    if (dirty || !h_n) keep_undo();             /* il lavoro non salvato resta: SEL + HOME */
    preset_load(&pj, (uint32_t)i, sounds_only);
    dirty = 0;
    if (sounds_only) edited(); else changed();
    if (ui.bar >= bars()) ui.bar = 0;
    {
        char t[20]; t_int(pos + 1, t); t_cat(t, " "); t_cat(t, PRESETS[i].name);
        app_say(sounds_only ? "SOUNDS" : "PRESET", t);
    }
    ui.redraw = D_ALL;
}
static void rec_hit(uint32_t t, uint32_t vel, int32_t semi)     /* registra allo step piu' vicino */
{
    int32_t st = sq_step, n = (int32_t)bars() * 16;
    step_t *s;
    if (!ui.rec || !sq_play || st < 0) return;
    if (!sq_ext && sq_next < 0.5f * sq_len) { st = st + 1 >= n ? 0 : st + 1; sq_skip[t] = st; }
    if (!ui.rec_snap) { keep_undo(); ui.rec_snap = 1; }     /* una ripresa intera si annulla in un colpo */
    s = &pj.s[t][st];
    s->vel = (uint8_t)vel; s->pitch = (int8_t)semi; s->pr = 0;
    edited();
    ui.redraw |= D_STEPS | D_LANES;
}
static void track_rotate(int32_t d)
{
    int32_t n = (int32_t)bars() * 16, k;
    step_t *s = pj.s[ui.cur], x;
    if (plat_ms() - ui.rot_t > 1500u || !ui.rot_t) keep_undo();     /* piu' spostamenti di fila: un solo passo indietro */
    ui.rot_t = plat_ms() ? plat_ms() : 1u;
    x = d > 0 ? s[n - 1] : s[0];
    if (d > 0) { for (k = n - 1; k > 0; k--) s[k] = s[k - 1]; s[0] = x; }
    else { for (k = 0; k < n - 1; k++) s[k] = s[k + 1]; s[n - 1] = x; }
    edited();
    app_say("SHIFT", d > 0 ? "RIGHT" : "LEFT");
    ui.redraw |= D_STEPS | D_LANES;
}
static void bar_copy(void)                      /* SEL + OCT-: la battuta che si vede, della traccia scelta */
{
    uint32_t k;
    for (k = 0; k < 16u; k++) clip[k] = pj.s[ui.cur][ui.bar * 16u + k];
    clip_ok = 1;
    app_say("COPIED", TN[ui.cur]);
}
static void bar_paste(void)                     /* SEL + OCT+: su qualunque traccia e battuta */
{
    uint32_t k;
    if (!clip_ok) { app_say("PASTE", "NOTHING COPIED"); return; }
    keep_undo();
    for (k = 0; k < 16u; k++) pj.s[ui.cur][ui.bar * 16u + k] = clip[k];
    edited();
    app_say("PASTED", TN[ui.cur]);
    ui.redraw |= D_STEPS | D_LANES;
}
static void bars_set(uint32_t b)                /* allungando, le battute nuove copiano quelle che c'erano */
{
    uint32_t o = bars(), t, k;
    char x[4];
    if (b != o) keep_undo();
    if (b > o) for (t = 0; t < NT; t++) for (k = o * 16u; k < b * 16u; k++) pj.s[t][k] = pj.s[t][k % (o * 16u)];
    pj.g[G_BARS] = (int16_t)b;
    if (ui.bar >= b) ui.bar = 0;
    edited();
    t_int((int32_t)b, x);
    app_say("BARS", x);
    ui.redraw = D_ALL;
}
static void cine_caption(uint32_t k);
static int32_t par_get(const par_t *a) { return a->global == 2u ? opt[a->id] : a->global ? pj.g[a->id] : pj.p[ui.cur][a->id]; }
static void knob_turn(uint32_t k, int32_t e)
{
    uint32_t i;
    if (!ui.held && ui.page == 6u) {            /* SETUP: scelte dello strumento, scritte nelle impostazioni */
        const par_t *a = &PAR[6][k];
        int32_t v = clamp(opt[a->id] + (e > 0 ? 1 : -1), a->lo, a->hi);
        if (v == opt[a->id]) return;
        opt[a->id] = (int8_t)v;
        opt_apply();
        set_due = 1; work_t = plat_ms();
        if (a->id == S_AUTO && v) work_due = 1;
        ui.redraw |= D_KNOBS;
        return;
    }
    if (ui.held && !(ui.snapd & ui.held)) keep_undo();
    ui.snapd |= ui.held;
    edited();
    if (ui.held) {                  /* uno o piu' step tenuti: le manopole cambiano quelli */
        for (i = 0; i < 16u; i++) {
            step_t *s = &pj.s[ui.cur][ui.bar * 16u + i];
            if (!(ui.held >> i & 1u)) continue;
            if (k == 0) s->vel = (uint8_t)clamp(s->vel + 4 * e, 4, 127);
            else if (k == 1) {                  /* 0 = sempre; altrimenti n ottavi */
                int32_t v = clamp((s->pr & 15 ? s->pr & 15 : 8) + e, 1, 8);
                s->pr = (uint8_t)((s->pr & 0xF0u) | (v == 8 ? 0u : (uint32_t)v));
            } else if (k == 2) s->pr = (uint8_t)((s->pr & 0xCFu) | (uint32_t)clamp((s->pr >> 4 & 3) + e, 0, 3) << 4);
            else s->pitch = (int8_t)clamp(s->pitch + e, -24, 24);
        }
        ui.turned |= ui.held;
        ui.redraw |= D_STEPS | D_KNOBS | D_LANES;
        return;
    }
    {
        const par_t *a = &PAR[ui.page][k];
        int32_t v = clamp(par_get(a) + e * a->inc, a->lo, a->hi);
        if (ui.page == 3u && k < 3u && !pj.g[G_NOISE]) { pj.g[G_NOISE] = 1; app_say("NOISE", "ON"); }   /* toccare il rumore lo accende */
        if (a->global) pj.g[a->id] = (int16_t)v; else pj.p[ui.cur][a->id] = (int8_t)v;
        ui.redraw |= D_KNOBS | D_CARD | (a->id == G_TEMPO && a->global ? D_HEAD : 0u);
        if (ui.cine) cine_caption(k);
    }
}
static void select_track(uint32_t t) { ui.cur = (uint8_t)t; ui.redraw |= D_CARD | D_STEPS | D_LANES | D_KNOBS; }

/* --------------------------------------------------------------- ingressi --- */
static void input(void)
{
    uint32_t keys = read_keys(), btn = plat_buttons(), kd = keys & ~ui.keys, ku = ~keys & ui.keys;
    uint32_t bd = btn & ~ui.btn, bu = ~btn & ui.btn, i, now = plat_ms();
    int sel = (int)(btn >> B_SEL & 1u), sav = (int)(btn >> B_SAVE & 1u), seq = (int)(btn >> B_SEQ & 1u), act = kd != 0u;
    int32_t e;
    if ((btn ^ ui.btn) >> B_FX & 1u) ui.redraw |= D_STEPS;
    if ((int)opt[S_KEYS] != touch_is_on() && !keys && !ui.keys) touch_on(opt[S_KEYS]);    /* i tasti cambiano mano solo se nessuno e' premuto */
    ui.keys = keys; ui.btn = btn;
    if (bd >> B_SAVE & 1u || bd >> B_SEQ & 1u || bd >> B_FX & 1u) ui.used_combo = 0;
    for (i = 0; i < NB; i++) if (bd >> i & 1u) {            /* scheda d'aiuto: un tasto tenuto un secondo, senza fare altro */
        if (ui.help) { ui.help = 0; ui.redraw |= D_KNOBS; }
        ui.hold_b = (uint8_t)i; ui.hold_t = btn & ~(1u << i) ? 0u : now ? now : 1u;    /* con un altro tasto giu' e' una combinazione */
    }
    if (ui.hold_t && !(btn >> ui.hold_b & 1u)) { ui.hold_t = 0; if (ui.help) { ui.help = 0; ui.redraw |= D_KNOBS; } }
    for (i = 0; i < NT; i++) {                  /* tasti neri: suona e sceglie; con SEL silenzia, con SEQ mette in solo */
        uint32_t v;
        if (!(kd >> BK[i] & 1u)) continue;
        if (sel) {
            pj.p[i][P_MUTE] ^= 1; edited();
            app_say(TN[i], pj.p[i][P_MUTE] ? "MUTED" : "ON");
            ui.redraw |= D_LANES | D_CARD;
            continue;
        }
        if (seq) {
            ui.used_combo = 1;
            sq_solo ^= (uint16_t)(1u << i);
            app_say(TN[i], sq_solo >> i & 1u ? "SOLO" : "SOLO OFF");
            ui.redraw |= D_LANES | D_CARD;
            continue;
        }
        v = key_vel(BK[i], 104);
        select_track(i);
        eng_hit(i, v, 0);
        rec_hit(i, v, 0);
    }
    for (i = 0; i < 16u; i++) {                 /* tasti bianchi: i 16 step */
        uint32_t bit = 1u << i;
        step_t *s = &pj.s[ui.cur][ui.bar * 16u + i];
        if ((ku >> WK[i] & 1u) && (ui.fxk & bit)) { fx_key(i, 0, 0); continue; }
        if (kd >> WK[i] & 1u) {
            if (btn >> B_FX & 1u) { ui.used_combo = 1; fx_key(i, 1, 0); continue; }      /* FX tenuto: effetti al volo */
            if (ui.perf && !sav && !seq) { fx_key(i, 1, sel); continue; }
            if (sav) { ui.used_combo = 1; slot_save(i); continue; }
            if (sel) {                          /* mentre suona lo slot aspetta la fine della battuta; lo stesso tasto di nuovo: subito */
                if (!sq_play || sq_step < 0 || ui.next_slot == i + 1u) slot_open(i);
                else if (plat_store_load(OBJ_PJ0 + i, &io, sizeof io) != (int)sizeof io || !pj_ok(&io)) slot_say("EMPTY", i);
                else { ui.next_slot = (uint8_t)(i + 1u); slot_say("NEXT", i); }
                continue;
            }
            if (seq) { ui.used_combo = 1; if (i < 4u) bars_set(i + 1u); continue; }
            ui.held |= (uint16_t)bit; ui.turned &= (uint16_t)~bit; ui.fresh &= (uint16_t)~bit; ui.snapd &= (uint16_t)~bit;
            ui.down_t[i] = now;
            if (!s->vel) {
                keep_undo(); ui.snapd |= (uint16_t)bit;
                s->vel = (uint8_t)key_vel(WK[i], 100); s->pr = 0; s->pitch = 0; ui.fresh |= (uint16_t)bit; edited();
                if (!sq_play) eng_hit(ui.cur, s->vel, 0);
            }
            ui.redraw |= D_STEPS | D_LANES | D_KNOBS;
        } else if ((ku >> WK[i] & 1u) && (ui.held & bit)) {
            if (!(ui.fresh & bit) && !(ui.turned & bit) && now - ui.down_t[i] < 500u) { if (!(ui.snapd & bit)) keep_undo(); s->vel = 0; edited(); }
            ui.held &= (uint16_t)~bit;
            ui.redraw |= D_STEPS | D_LANES | D_KNOBS;
        }
    }
    for (i = 0; i < 5u; i++)
        if (i != 2u && bd >> PAGE_BTN[i] & 1u) { ui.page = (uint8_t)(i == 4u && ui.page == 4u ? 6u : i); ui.redraw |= D_KNOBS; }   /* GLO due volte: SETUP */
    if (bu >> B_FX & 1u && !ui.used_combo) {    /* FX: la pagina SPACE; di nuovo, i tasti bianchi diventano 16 effetti; di nuovo, tornano step */
        if (ui.perf) { ui.perf = 0; ui.fxk = ui.fxl = 0; fx_set(); ui.page = 2; app_say("KEYS:", "STEPS"); }
        else if (ui.page == 2u) { ui.perf = 1; ui.page = 5; ui.held = 0; app_say("KEYS:", "LIVE FX"); }
        else ui.page = 2;
        ui.redraw |= D_KNOBS | D_STEPS;
    }
    if (bd >> B_PLAY & 1u) {
        if (sel) undo_step(1);                  /* SEL + PLAY: rifa' */
        else if (sq_play) want_stop = 1;
        else if (ui.rec && opt[S_CLICK]) { want_play = 2; app_say("COUNT", "IN"); }    /* registrando col clic: una battuta di conteggio */
        else want_play = 1;
        ui.redraw |= D_HEAD | D_STEPS;
    }
    if (bd >> B_REC & 1u) {
        if (sel) {
            keep_undo();
            for (i = 0; i < NS; i++) { pj.s[ui.cur][i].vel = 0; pj.s[ui.cur][i].pr = 0; pj.s[ui.cur][i].pitch = 0; }
            edited(); app_say("CLEARED", TN[ui.cur]); ui.redraw |= D_STEPS | D_LANES;
        } else { ui.rec ^= 1u; ui.rec_snap = 0; app_say("RECORD", ui.rec ? "ON" : "OFF"); }
    }
    if (bd >> B_SEQ & 1u && sel) { ui.used_combo = 1; tap_tempo(now); }
    if (bd >> B_ARP & 1u) {                     /* ARP: il rumore di fondo, acceso o spento; acceso apre la sua pagina */
        pj.g[G_NOISE] ^= 1;
        if (pj.g[G_NOISE]) { ui.page = 3; app_say("NOISE", AMB_N[pj.g[G_AMB] & 3]); } else app_say("NOISE", "OFF");
        ui.redraw |= D_KNOBS;
    }
    if (bd >> B_HOME & 1u) {
        if (sel) undo_step(0);                  /* SEL + HOME: un passo indietro */
        else if (ui.cine) { ui.cine = 0; ui.redraw = D_ALL; }
        else if (ui.page || !ui.follow || ui.perf) { ui.perf = 0; ui.fxk = ui.fxl = 0; fx_set(); ui.page = 0; ui.follow = 1; app_say("FOLLOW", "PLAYHEAD"); ui.redraw = D_ALL; }
        else { ui.cine = 1; ui.strip = 0; ui.cap_until = 0; app_say("CINEMA", "HOME: BACK"); ui.redraw = D_ALL; }   /* HOME da HOME: la scena a tutto schermo */
    }
    if (bu >> B_SEQ & 1u && !ui.used_combo) { ui.follow = 0; ui.held = 0; ui.bar = (uint8_t)((ui.bar + 1u) % bars()); ui.redraw |= D_HEAD | D_STEPS | D_LANES; }
    if (bu >> B_SAVE & 1u && !ui.used_combo) slot_save(set.slot);
    if ((bd >> B_OCTDN | bd >> B_OCTUP) & 1u) {
        int32_t d = bd >> B_OCTUP & 1u ? 1 : -1;
        if (!sel) track_rotate(d);
        else if (d < 0) bar_copy();             /* SEL + OCT-: copia la battuta; SEL + OCT+: la incolla */
        else bar_paste();
    }
    if ((e = plat_enc(EN_PRESET)) != 0) { act = 1; ui.next_slot = 0; preset_turn(e, sel); }
    if ((e = plat_enc(EN_ALGO)) != 0) {         /* il suono della traccia: tutti, a partire dalla sua famiglia */
        act = 1;
        pj.p[ui.cur][P_SOUND] = (int8_t)snd_turn((uint8_t)pj.p[ui.cur][P_SOUND], e);
        edited();
        if (!sq_play) eng_hit(ui.cur, 104, 0);
        ui.redraw |= D_CARD | D_HEAD;
    }
    if ((e = plat_enc(EN_SELECT)) != 0) { act = 1; pj.g[G_TEMPO] = (int16_t)clamp(pj.g[G_TEMPO] + e, 60, 180); edited(); ui.redraw |= D_HEAD | D_KNOBS; }
    for (i = 0; i < 4u; i++) if ((e = plat_enc((int)(EN_K1 + i))) != 0) { act = 1; knob_turn(i, e); }
    if (act) { ui.hold_t = 0; if (ui.help) { ui.help = 0; ui.redraw |= D_KNOBS; } }
    else if (ui.hold_t && !ui.help && !ui.cine && now - ui.hold_t >= 1000u) {       /* un secondo fermo sul tasto: la sua scheda */
        ui.help = (uint8_t)(ui.hold_b + 1u); ui.used_combo = 1; ui.redraw |= D_KNOBS;
    }
}
void app_input_only(void) { input(); }

static int btn_fx(void) { return (int)(ui.btn >> B_FX & 1u); }
static void leds(void)
{
    uint32_t k = 0, dk = 0, b = 0, i, now = plat_ms();
    int32_t ps = sq_play ? sq_step : -1;
    for (i = 0; i < 16u; i++) {
        uint32_t st = ui.bar * 16u + i;
        int here = ps == (int32_t)st;
        if (ui.perf || (btn_fx() && !ui.held)) { if (fx_mask >> i & 1u) k |= 1u << WK[i]; else dk |= 1u << WK[i]; continue; }
        if ((pj.s[ui.cur][st].vel != 0) != here) k |= 1u << WK[i];      /* la testina inverte il tasto */
        else if (i % 4u == 0u) dk |= 1u << WK[i];
    }
    for (i = 0; i < NT; i++) {
        int fl = now - ui.flash_t[i] < 70u && ui.flash_t[i];
        if ((i == ui.cur) != fl) k |= 1u << BK[i];
        else if (!pj.p[i][P_MUTE]) dk |= 1u << BK[i];
    }
    b |= 1u << (ui.page < 5u ? PAGE_BTN[ui.page] : ui.page == 6u ? B_GLO : B_FX);
    if (pj.g[G_NOISE]) b |= 1u << B_ARP;
    if (ui.rec) b |= 1u << B_REC;
    if (dirty) b |= 1u << B_SAVE;
    if (sq_play) b |= ps >= 0 && ps % 4 == 0 ? 1u << B_PLAY : LED_PLAY_GREEN;
    plat_lights(b | ui.btn, k, ~b & ((1u << NB) - 1u), dk, 1);
}

/* ---------------------------------------------------------------- schermo --- */
static int32_t title(int32_t x, int32_t y, const mfont_t *f, const char *s, rgb_t c, int32_t sp_)   /* lettere spaziate, con ombra */
{
    char t[2] = {0, 0};
    for (; *s; s++) { t[0] = *s; d_text(x + 1, y + 1, f, t, 0x000000u); x = d_text(x, y, f, t, c) + sp_; }
    return x - sp_;
}
static int32_t title_w(const mfont_t *f, const char *s, int32_t sp_) { int32_t n = 0; const char *q = s; while (*q++) n++; return d_width(f, s) + sp_ * (n - 1); }
static void draw_head(void)                     /* 0..25: preset o messaggio, tempo, battute */
{
    char t[8];
    uint32_t i;
    int32_t x;
    rgb_t a = scene_now()->light;
    d_begin(26, K_BG);
    if (ui.msg_until) {
        x = title(8, 6, &F_S, ui.msg[0], K_GREY, 2);
        title(x + 10, 6, &F_S, ui.msg[1], K_TEXT, 2);
    } else {
        if (sq_play) for (i = 0; i < 5u; i++) d_rect(9 + (int32_t)i, 7 + (int32_t)i, 1, 10 - 2 * (int32_t)i, a);
        else d_rect(9, 8, 7, 7, K_DIM);
        if (ui.rec) d_round(20, 8, 8, 8, K_REC);
        x = title(ui.rec ? 34 : 22, 6, &F_S, PRESETS[pj.g[G_PRESET] % (int32_t)N_PRESETS].name, K_TEXT, 3);
        if (dirty) d_rect(x + 5, 7, 2, 2, a);
        for (i = 0; i < bars(); i++) d_rect(134 + 13 * (int32_t)i, 11, 10, 2, i == ui.bar ? a : K_LINE);
        t_int(pj.g[G_TEMPO], t);
        d_right(210, 4, &F_M, t, K_TEXT);
        d_right(234, 7, &F_S, "BPM", K_DIM);
    }
    d_end(0);
}
static void draw_card(void)                     /* 26..115: la scena e, sopra, il suono scelto */
{
    const sound_t *s = cur_sound();
    const int8_t *p = pj.p[ui.cur];
    rgb_t c = TC[ui.cur], cb = d_mix(c, K_TEXT, 90);
    uint32_t i;
    int32_t dec = p[P_DECAY], w;
    float e = 1.0f, k = dec >= 100 ? 1.0f : e_exp2(-((float)s->n / 32000.0f / 96.0f) / (0.006f * e_exp2((float)dec * 0.075f)));
    char t[4];
    int lit = ui.flash_t[ui.cur] && plat_ms() - ui.flash_t[ui.cur] < 90u;
    lcd_sync();
    dc_h = 90;
    scene_step(plat_ms());
    scene_shape(90);
    scene_rows(dc, 0, 90, 90);
    scene_parts(dc, 0, 90, 90);
    t_int((int32_t)ui.cur + 1, t);
    d_rect(8, 10, 2, 21, c);
    title(16, 9, &F_L, s->name, K_TEXT, 1);
    w = 232 - title_w(&F_S, TN[ui.cur], 2);
    title(w, 10, &F_S, TN[ui.cur], p[P_MUTE] ? K_REC : cb, 2);
    if (p[P_MUTE]) d_rect(w - 2, 16, 234 - w, 1, K_REC);
    else title(232 - d_width(&F_S, t), 24, &F_S, t, K_GREY, 0);
    for (i = 0; i < 96u; i++) {                 /* la forma d'onda segue DECAY, START e LEVEL */
        int32_t h = (int32_t)((float)s->peak[i] * e * (float)p[P_LEVEL] * 0.0026f + 0.5f), x = 12 + 9 * (int32_t)(i / 4u) + 2 * (int32_t)(i % 4u);
        int off = i < (uint32_t)p[P_START] * 48u / 100u;
        if (h > 16) h = 16;
        if (h < 1) h = 1;
        if (!off) e *= k;
        d_rect(x, 69 - h, 1, 2 * h, off ? K_DIM : lit ? K_TEXT : c);
    }
    d_end(26);
}
static void draw_steps(void)                    /* 116..161: i 16 step della battuta */
{
    uint32_t i;
    int32_t ps = sq_play ? sq_step : -1;
    rgb_t c = TC[ui.cur];
    d_begin(46, K_BG);
    if (ui.perf || btn_fx()) {                  /* i 16 effetti, nell'ordine dei tasti bianchi */
        for (i = 0; i < NFX; i++) {
            int32_t x = 4 + 29 * (int32_t)(i % 8u), y = i < 8u ? 1 : 23;
            int on = (int)(fx_mask >> i & 1u);
            rgb_t a = scene_now()->light;
            d_rect(x, y, 28, 20, on ? a : i < 7u ? 0x1B2224u : 0x121617u);
            if (ui.fxl >> i & 1u) d_rect(x, y + 18, 28, 2, K_REC);
            d_center(x + 14, y + 4, &F_S, FXS[i], on ? K_BG : K_GREY);
        }
        d_end(116);
        return;
    }
    for (i = 0; i < 16u; i++) {
        int32_t x = 5 + 14 * (int32_t)i + 2 * (int32_t)(i / 4u), h, r, j;
        const step_t *s = &pj.s[ui.cur][ui.bar * 16u + i];
        int here = ps == (int32_t)(ui.bar * 16u + i), held = ui.held >> i & 1;
        d_rect(x, 2, 12, 34, here ? 0x3A4346u : i % 4u == 0u ? 0x1D2325u : 0x121617u);
        if (s->vel) {
            rgb_t v = pj.p[ui.cur][P_MUTE] ? K_DIM : here ? K_TEXT : s->pr & 15u ? d_mix(K_LINE, c, 150) : c;
            h = 8 + s->vel * 26 / 127;
            for (j = 0; j < h; j++) d_rect(x, 36 - h + j, 12, 1, d_mix(v, K_BG, (uint32_t)(j * 150 / 34)));   /* luce che sfuma in basso */
            d_rect(x, 36 - h, 12, 1, d_mix(v, K_TEXT, 150));
            r = s->pr >> 4 & 3;
            for (j = 0; j < r; j++) d_rect(x + 2, 36 - h + 5 + 5 * j, 8, 2, K_BG);     /* tagli = ripetizioni */
        }
        if (held) { d_rect(x, 0, 12, 1, K_TEXT); d_rect(x, 37, 12, 1, K_TEXT); }
        if (i % 4u == 0u) d_rect(x + 5, 40, 2, 2, K_DIM);
        if (here) d_rect(x + 1, 40, 10, 2, K_TEXT);
    }
    d_end(116);
}
static void draw_lanes(void)                    /* 162..187: tutte le tracce in piccolo */
{
    uint32_t t, i;
    d_begin(26, K_BG);
    for (t = 0; t < NT; t++) {
        rgb_t c = pj.p[t][P_MUTE] || (sq_solo && !(sq_solo >> t & 1u)) ? K_DIM : t == ui.cur ? TC[t] : d_mix(K_BG, TC[t], 170);
        for (i = 0; i < 16u; i++) {
            int32_t x = 5 + 14 * (int32_t)i + 2 * (int32_t)(i / 4u);
            uint32_t v = pj.s[t][ui.bar * 16u + i].vel;
            d_rect(x, (int32_t)t * 2, 12, 1, v ? (v < 60u ? d_mix(K_BG, c, 130) : c) : 0x0E1112u);
        }
    }
    d_end(163);
}
static int32_t d_len(const char *s) { int32_t n = 0; while (s[n]) n++; return n; }
/* Le schede d'aiuto, nell'ordine dei tasti (plat.h B_*): il nome, cosa fa da solo, cosa fa in combinazione */
static const char *const HELP[NB][3] = {
    [B_FX] = {"FX", "Space page. Again: keys play 16 effects", "Hold + white key: one effect while held"},
    [B_SEL] = {"SEL +", "Black mute. White load. REC clear track", "HOME undo. PLAY redo. SEQ tap. OCT copy"},
    [B_ENV] = {"ENV", "Feel page: start, attack, human, chance", "K1 to K4 change the selected track"},
    [B_LFO] = {"LFO", "Noise page: type, amount, tone, pump", "ARP turns the background noise on and off"},
    [B_EDIT] = {"EDIT", "Sound page: pitch, decay, tone, level", "ALGO picks the sound of the track"},
    [B_GLO] = {"GLO", "Time page: swing, echo time, repeats, tail", "Again: setup (saving, clock, click, keys)"},
    [B_HOME] = {"HOME", "Back to the first page. Again: cinema", "SEL + HOME: undo, up to 8 steps back"},
    [B_SAVE] = {"SAVE", "Save to the current slot", "Hold + white key: save to slot 1 to 16"},
    [B_ARP] = {"ARP", "Background noise on or off", "On: K1 to K4 set type, amount, tone, pump"},
    [B_SEQ] = {"SEQ", "Next bar. Hold + white 1 to 4: bars", "Hold + black: solo. SEL + SEQ: tap tempo"},
    [B_PLAY] = {"PLAY", "Start and stop", "SEL + PLAY: redo"},
    [B_REC] = {"REC", "Record the keys you play, with a click", "SEL + REC: clear the selected track"},
    [B_OCTDN] = {"OCT -", "Shift the pattern one step left", "SEL + OCT-: copy this bar of the track"},
    [B_OCTUP] = {"OCT +", "Shift the pattern one step right", "SEL + OCT+: paste the copied bar here"},
};
static void par_text(const par_t *a, int32_t v, char *t)
{
    t[0] = 0;
    switch (a->fmt) {
    case F_AMB: t_cat(t, AMB_N[v % 4]); return;
    case F_DT: t_cat(t, DT_N[v % 5]); return;
    case F_SEMI: if (v > 0) t_cat(t, "+"); { char b[8]; t_int(v, b); t_cat(t, b); } return;
    case F_TONE: if (!v) { t_cat(t, "FULL"); return; } t_cat(t, v < 0 ? "DARK " : "THIN "); { char b[8]; t_int(v < 0 ? -v : v, b); t_cat(t, b); } return;
    case F_PAN: if (!v) { t_cat(t, "CENTER"); return; } t_cat(t, v < 0 ? "L " : "R "); { char b[8]; t_int(v < 0 ? -v : v, b); t_cat(t, b); } return;
    case F_PCT: t_int(v, t); t_cat(t, "%"); return;
    case F_SAVE: t_cat(t, v ? "AUTO" : "HAND"); return;
    case F_CLOCK: t_cat(t, v ? "OUT" : "OFF"); return;
    case F_CLICK: t_cat(t, v == 2 ? "ON" : v ? "REC" : "OFF"); return;
    case F_KEYS: t_cat(t, v ? "TOUCH" : "FIXED"); return;
    default: t_int(v, t);
    }
}
static void draw_knobs(void)                    /* 189..239: pagina e quattro valori */
{
    uint32_t i;
    int32_t x = 6;
    rgb_t c = TC[ui.cur];
    d_begin(51, K_BG);
    if (ui.help) {                              /* la scheda del tasto tenuto: nome e due righe */
        const char *const *h = HELP[(ui.help - 1u) % NB];
        title(6, 0, &F_S, h[0], scene_now()->light, 2);
        d_rect(6, 15, 228, 1, K_LINE);
        d_text(6, 19, &F_S, h[1], K_TEXT);
        d_text(6, 34, &F_S, h[2], K_GREY);
        d_end(189);
        return;
    }
    if (ui.held) {
        static const char *const N[4] = {"FORCE", "CHANCE", "REPEAT", "PITCH"};
        const step_t *s;
        for (i = 0; !(ui.held >> i & 1u); i++) ;
        s = &pj.s[ui.cur][ui.bar * 16u + i];
        { char b[16] = "STEP ", n[8]; t_int((int32_t)i + 1, n); t_cat(b, n); d_text(6, 0, &F_S, b, K_TEXT); }
        for (i = 0; i < 4u; i++) {
            char t[12];
            int32_t v = i == 0 ? s->vel : i == 1 ? (s->pr & 15 ? s->pr & 15 : 8) * 125 / 10 : i == 2 ? (s->pr >> 4 & 3) + 1 : s->pitch, f;
            t[0] = 0;
            if (i == 3 && v > 0) t_cat(t, "+");
            t_int(v, t + (i == 3 && v > 0));
            if (i == 1) t_cat(t, "%");
            if (i == 2) t_cat(t, "x");
            x = 4 + 58 * (int32_t)i;
            d_rect(x + 4, 16, 48, 1, K_LINE);
            d_center(x + 28, 18, &F_S, N[i], K_GREY);
            d_center(x + 28, 30, &F_M, t, K_TEXT);
            f = i == 0 ? v * 48 / 127 : i == 1 ? v * 48 / 100 : i == 2 ? v * 12 : (v + 24);
            d_rect(x + 4, 47, 48, 2, K_LINE); d_rect(x + 4, 47, f, 2, c);
        }
        d_end(189);
        return;
    }
    if (ui.page == 5u) { title(6, 0, &F_S, "LIVE FX", K_TEXT, 1); d_right(234, 0, &F_S, "FX: BACK TO STEPS", K_DIM); }
    else if (ui.page == 6u) { title(6, 0, &F_S, "SETUP", K_TEXT, 1); d_right(234, 0, &F_S, "GLO: BACK TO TIME", K_DIM); }
    else for (i = 0; i < 5u; i++) x = title(x, 0, &F_S, PAGE[i], i == ui.page ? K_TEXT : K_DIM, 1) + 10;
    for (i = 0; i < 4u; i++) {
        const par_t *a = &PAR[ui.page][i];
        int32_t v = par_get(a), f;
        const mfont_t *fo = &F_M;
        char t[16];
        rgb_t cc = ui.page == 3u && i < 3u && !pj.g[G_NOISE] ? K_DIM : a->global ? scene_now()->light : c;
        if (ui.page == 3u && i == 0u && !pj.g[G_NOISE]) t[0] = 'O', t[1] = t[2] = 'F', t[3] = 0;
        else par_text(a, v, t);
        if (d_width(fo, t) > 52) fo = &F_S;
        x = 4 + 58 * (int32_t)i;
        d_rect(x + 4, 16, 48, 1, K_LINE);
        d_center(x + 28, 18, &F_S, a->name, K_GREY);
        d_center(x + 28, fo == &F_M ? 30 : 33, fo, t, ui.page == 3u && i < 3u && !pj.g[G_NOISE] ? K_DIM : K_TEXT);
        d_rect(x + 4, 47, 48, 2, K_LINE);
        if (a->lo < 0) {
            f = v * 24 / a->hi;
            d_rect(f < 0 ? x + 28 + f : x + 28, 47, f < 0 ? -f : f, 2, cc);
            d_rect(x + 27, 46, 2, 4, K_GREY);
        } else d_rect(x + 4, 47, (v - a->lo) * 48 / (a->hi - a->lo), 2, cc);
    }
    d_end(189);
}

/* CINEMA: la scena in 240 x 168 fra due fasce nere. Tasti e manopole suonano come sempre; una didascalia dice cosa cambia */
#define CINE_H 168
static void cine_caption(uint32_t k)
{
    const par_t *a = &PAR[ui.page][k];
    uint32_t i;
    const char *n = a->global ? PAGE[ui.page] : cur_sound()->name;
    for (i = 0; i < 19u && n[i]; i++) ui.cap[0][i] = n[i];
    ui.cap[0][i] = 0;
    ui.cap[1][0] = 0;
    t_cat(ui.cap[1], a->name); t_cat(ui.cap[1], " ");
    par_text(a, par_get(a), ui.cap[1] + d_len(ui.cap[1]));
    ui.cap_until = plat_ms() + 1500u;
}
static void draw_cine_top(void)
{
    char t[8];
    d_begin(36, 0x000000u);
    if (ui.msg_until) { int32_t x = title(10, 14, &F_S, ui.msg[0], K_GREY, 2); title(x + 10, 14, &F_S, ui.msg[1], K_TEXT, 2); }
    else {
        title(10, 14, &F_S, PRESETS[pj.g[G_PRESET] % (int32_t)N_PRESETS].name, K_TEXT, 4);
        if (ui.rec) d_round(116, 16, 8, 8, K_REC);
        t_int(pj.g[G_TEMPO], t);
        d_right(230, 14, &F_S, t, K_GREY);
    }
    d_end(0);
}
static void draw_cine_bottom(void)
{
    uint32_t i;
    int32_t ps = sq_play ? sq_step : -1;
    rgb_t c = TC[ui.cur];
    d_begin(36, 0x000000u);
    for (i = 0; i < 16u; i++) {                 /* i 16 step, sottili: la traccia scelta e la testina */
        int32_t x = 10 + 14 * (int32_t)i - (int32_t)(i / 8u), here = ps == (int32_t)(ui.bar * 16u + i);
        uint32_t v = pj.s[ui.cur][ui.bar * 16u + i].vel;
        d_rect(x, 6, 10, here ? 3 : 2, here ? K_TEXT : v ? c : K_LINE);
    }
    if (fx_mask) { i = 0; while (!(fx_mask >> i & 1u)) i++; if (fx_time < 7u) i = fx_time; title(10, 17, &F_S, FXN[i], scene_now()->light, 2); }
    else if (ui.cap_until) { title(10, 17, &F_S, ui.cap[0], c, 2); title(230 - title_w(&F_S, ui.cap[1], 1), 17, &F_S, ui.cap[1], K_TEXT, 1); }
    d_end(204);
}
static void frame_cine(uint32_t r, uint32_t now)
{
    if (ui.cap_until && now >= ui.cap_until) { ui.cap_until = 0; r |= D_STEPS; }
    if (r & D_HEAD) draw_cine_top();
    if (r & (D_STEPS | D_KNOBS | D_CARD)) draw_cine_bottom();
    if (ui.strip == 0u) {                       /* mezza scena per passata: gli ingressi restano pronti */
        if (now - ui.anim_t < 40u) return;
        ui.anim_t = now;
        scene_step(now);
        scene_shape(CINE_H);
    }
    lcd_sync();
    dc_h = 84;
    scene_rows(dc, ui.strip * 84, 84, CINE_H);
    scene_parts(dc, ui.strip * 84, 84, CINE_H);
    d_end(36 + ui.strip * 84);
    ui.strip ^= 1u;
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, 0);
    scene_init();
    ui.follow = 1;
    ui.redraw = D_ALL;
}
void app_frame(void)
{
    static uint8_t was_play, was_lit;
    uint32_t i, now, r;
    int32_t st;
    int lit;
    input();
    now = plat_ms();
    for (i = 0; i < NT; i++) if (trig_n[i] != ui.trig[i]) { ui.trig[i] = trig_n[i]; ui.flash_t[i] = now ? now : 1u; }
    lit = ui.flash_t[ui.cur] && now - ui.flash_t[ui.cur] < 90u;
    if (lit != was_lit) { was_lit = (uint8_t)lit; ui.redraw |= D_CARD; }
    sq_click = (uint8_t)(opt[S_CLICK] == 2 || (opt[S_CLICK] == 1 && ui.rec));
    if (sq_play != was_play) {
        was_play = sq_play; ui.rec_snap = 0; ui.redraw |= D_HEAD | D_STEPS;
        if (!sq_play) { work_t = now; if (ui.next_slot) slot_open(ui.next_slot - 1u); }        /* fermato: lo slot in attesa arriva subito */
    }
    st = sq_play ? sq_step : -1;
    if (st != ui.step) {
        if (ui.next_slot && st >= 0 && (st & 15) == 15) {       /* ultimo sedicesimo: lo slot in attesa entra dalla sua prima battuta */
            slot_open(ui.next_slot - 1u);
            sq_step = -1; st = -1;
        }
        ui.step = st;
        if (ui.follow && st >= 0 && !ui.held && ui.bar != (uint32_t)st / 16u) { ui.bar = (uint8_t)(st / 16); ui.redraw |= D_HEAD | D_LANES; }
        ui.redraw |= D_STEPS;
    }
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw |= D_HEAD; }
    if ((work_due || set_due) && !hold_save && !sq_play && !ui.held && now - work_t >= 2500u) {    /* da fermi, a mani ferme */
        if (set_due) settings_save();
        if (work_due && opt[S_AUTO]) work_save();
        work_due = 0;
    }
    leds();
    if (!ui.cine && now - ui.anim_t >= (sq_play ? 66u : 120u)) { ui.anim_t = now; ui.redraw |= D_CARD; }   /* la scena si muove: 15 fotogrammi al secondo */
    r = ui.redraw; ui.redraw = 0;
    if (ui.cine) { frame_cine(r, now); return; }
    if (r & D_STEPS) draw_steps();
    if (r & D_CARD) draw_card();
    if (r & D_HEAD) draw_head();
    if (r & D_LANES) draw_lanes();
    if (r & D_KNOBS) draw_knobs();
}
