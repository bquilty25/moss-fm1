/* Banco di prova: lo stesso app.c del firmware, su una piattaforma finta. Nativo (test) o WebAssembly (pagina). */
#include "../app/app.h"
#ifdef __wasm__
#define EX(n) __attribute__((export_name(#n)))
void *memcpy(void *d, const void *s, unsigned long n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned long n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }
#else
#define EX(n)
#include <string.h>
#endif
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) fb[j * 240 + i] = c; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t j = 0; j < h; j++) for (uint32_t i = 0; i < w; i++) fb[(y + j) * 240 + x + i] = p[j * w + i]; }
static uint32_t h_ms, s_btn, s_keys, s_led[4]; static int32_t s_enc[NE];
static uint8_t s_store[OBJ_NOBJ][3840]; static uint32_t s_len[OBJ_NOBJ];
static uint32_t s_midi[64], s_mw, s_mr, s_out, s_rt[3], s_writes;   /* s_rt: FA, F8, FC usciti */
static int s_touch; static uint8_t s_vel = 90;
uint32_t plat_ms(void) { return h_ms; }
uint32_t plat_buttons(void) { return s_btn; }
uint32_t plat_keys(void) { return s_keys; }
int32_t plat_enc(int r) { int32_t v = s_enc[r]; s_enc[r] = 0; return v; }
void plat_lights(uint32_t b, uint32_t k, uint32_t db, uint32_t dk, int g) { (void)g; s_led[0] = b; s_led[1] = k; s_led[2] = db; s_led[3] = dk; }
int plat_midi_in(uint32_t *p, int *port) { if (s_mr == s_mw) return 0; *p = s_midi[s_mr++ & 63]; if (port) *port = 0; return 1; }
void plat_midi_send(uint32_t p, uint32_t to) { uint32_t st = p >> 8 & 255u; (void)to; s_out++; if (st == 0xFAu) s_rt[0]++; else if (st == 0xF8u) s_rt[1]++; else if (st == 0xFCu) s_rt[2]++; }
int plat_store_load(uint32_t o, void *d, uint32_t m) { if (!s_len[o] || s_len[o] > m) return -1; memcpy(d, s_store[o], s_len[o]); return (int)s_len[o]; }
int plat_store_save(uint32_t o, const void *s, uint32_t n) { if (n > 3840) return -1; memcpy(s_store[o], s, n); s_len[o] = n; s_writes++; return 0; }
void touch_on(int on) { s_touch = on != 0; }
int touch_is_on(void) { return s_touch; }
void touch_poll(void) {}
uint32_t touch_keys(void) { return s_keys; }
int touch_sensed(uint32_t k) { return k < 20u; }
uint8_t touch_vel(uint32_t k) { (void)k; return s_vel; }
uint8_t touch_vel_contact(uint32_t k) { (void)k; return s_vel; }
#include "../app/app.c"
static int32_t s_lr[512]; static float s_f[512]; static uint8_t s_rgba[240 * 240 * 4];
EX(boot) void boot(void) { app_init(); app_ui_init(); app_frame(); }
EX(render) float *render(uint32_t master) { app_render(s_lr, 256, master); for (int i = 0; i < 512; i++) s_f[i] = (float)s_lr[i] / 8388608.0f; return s_f; }
EX(frame) uint8_t *frame(uint32_t ms) { h_ms = ms; app_frame(); for (int i = 0; i < 240 * 240; i++) { uint32_t v = (uint32_t)(fb[i] >> 8 | fb[i] << 8) & 0xFFFF; s_rgba[4 * i] = (uint8_t)((v >> 11) * 255 / 31); s_rgba[4 * i + 1] = (uint8_t)((v >> 5 & 63) * 255 / 63); s_rgba[4 * i + 2] = (uint8_t)((v & 31) * 255 / 31); s_rgba[4 * i + 3] = 255; } return s_rgba; }
static uint16_t s_hero[240 * 90]; static uint8_t s_hrgba[240 * 90 * 4];
EX(hero) uint8_t *hero(void) { scene_shape(90); scene_rows(s_hero, 0, 90, 90); scene_parts(s_hero, 0, 90, 90); for (int i = 0; i < 240 * 90; i++) { uint32_t v = (uint32_t)(s_hero[i] >> 8 | s_hero[i] << 8) & 0xFFFF; s_hrgba[4 * i] = (uint8_t)((v >> 11) * 255 / 31); s_hrgba[4 * i + 1] = (uint8_t)((v >> 5 & 63) * 255 / 63); s_hrgba[4 * i + 2] = (uint8_t)((v & 31) * 255 / 31); s_hrgba[4 * i + 3] = 255; } return s_hrgba; }
EX(button) void button(uint32_t b, int d) { if (d) s_btn |= 1u << b; else s_btn &= ~(1u << b); }
EX(key) void key(uint32_t k, int d) { if (d) s_keys |= 1u << k; else s_keys &= ~(1u << k); }
EX(turn) void turn(uint32_t e, int32_t n) { s_enc[e] += n; }
EX(led) uint32_t led(uint32_t i) { return s_led[i & 3]; }
EX(midi) void midi(uint32_t p) { s_midi[s_mw++ & 63] = p; }
