/* Sostituto minimo della piattaforma per il banco di prova: stessi nomi dell'interfaccia di fm1-base. */
#pragma once
#include <stdint.h>
#define PLAT_POOL
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
#define NKEYS 27
#define PLAT_WHITE_KEYS {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}
#define PLAT_BLACK_KEYS {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25}
#define LED_PLAY_GREEN (1u << NB)
#define TO_USB 1u
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
uint32_t plat_ms(void); uint32_t plat_buttons(void); uint32_t plat_keys(void); int32_t plat_enc(int);
void plat_lights(uint32_t, uint32_t, uint32_t, uint32_t, int);
int plat_midi_in(uint32_t *, int *); void plat_midi_send(uint32_t, uint32_t);
int plat_store_load(uint32_t, void *, uint32_t); int plat_store_save(uint32_t, const void *, uint32_t);
/* la forza dei tasti (base/lib/touch.h), finta: il banco decide la forza con s_vel */
void touch_on(int); int touch_is_on(void); void touch_poll(void); uint32_t touch_keys(void);
int touch_sensed(uint32_t); uint8_t touch_vel(uint32_t); uint8_t touch_vel_contact(uint32_t);
