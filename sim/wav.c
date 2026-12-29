#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#define ENG_POOL
#include "../app/engine.h"
#include "../app/presets.h"
int main(int c, char **v) {
    int p = atoi(v[1]); float secs = atof(v[2]); FILE *f = fopen(v[3], "wb"); int solo = c > 4 ? atoi(v[4]) : -1;
    static int32_t b[512]; double pk = 0, sq = 0; long N = 0; double worst = 0, tot = 0;
    preset_load(&pj, p, 0); if (solo >= 0) for (int t = 0; t < 11; t++) if (t != solo) pj.p[t][P_MUTE] = 1;
    if (c > 5) { pj.g[G_NOISE] = 1; pj.g[G_AMB] = atoi(v[5]); }
    want_play = 1; long blocks = secs * 44100 / 256; uint32_t len = blocks * 1024;
    uint32_t h[11] = {0x46464952, 36 + len, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, len}; fwrite(h, 1, 44, f);
    for (long i = 0; i < blocks; i++) {
        struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); eng_render(b, 256, 4096); clock_gettime(CLOCK_MONOTONIC, &z);
        double us = (z.tv_sec - a.tv_sec) * 1e6 + (z.tv_nsec - a.tv_nsec) / 1e3; tot += us; if (us > worst) worst = us;
        int16_t o[512]; for (int k = 0; k < 512; k++) { double x = b[k] / 8388608.0; if (!(fabs(x) <= 1)) { puts("BAD"); return 1; } if (fabs(x) > pk) pk = fabs(x); sq += x * x; N++; o[k] = x * 32767; } fwrite(o, 2, 512, f);
    }
    printf("%-8s picco %.1f dB rms %.1f dB  medio %.0f us/blocco (limite 5805)\n", PRESETS[p].name, 20 * log10(pk + 1e-9), 10 * log10(sq / N + 1e-12), tot / blocks);
}
