/* SPDX-License-Identifier: GPL-3.0-only */
/* How long the audio interrupt takes at its busiest: the groove, WANDER, many voices, the tape overdubbing and
 * eroding, a freeze, every effect up. x86 cycles per sample (DRIFTLAND ran 170..590 here and plays fine). */
#define main host_main
#include "../firmware/src/lucidtape.c"
#undef main
#include <time.h>
#include <x86intrin.h>
int main(void)
{
    static int32_t blk[2u * HALF_FRAMES];
    uint32_t b, k, worst = 0;
    uint64_t tot = 0;
    g_dust = 120; g_space = 120; g_tone = 30; g_wander = 1; g_kit = 1;
    clk_tempo = 120; clock_start();
    post(EV_REC, 0, 0);
    for (b = 0; b < 2000u; b++) {
        if (b % 40u == 0u) for (k = 0; k < 5u; k++) post(EV_PAD_ON, (b / 40u + k * 5u) % 27u, 110);
        if (b == 700u) post(EV_REC, 0, 0);
        if (b == 1100u) { post(EV_REC, 0, 0); g_erode = 4; g_freeze = 1; g_speed = 2; g_rev = 1; }
        memset(blk, 0, sizeof blk);
        {
            uint64_t t0 = __rdtsc();
            app_audio(blk, HALF_FRAMES);
            uint64_t d = __rdtsc() - t0;
            if (b > 1100u) { tot += d; if (d > worst) worst = (uint32_t)d; }
            if (getenv("PERF_DUMP")) fprintf(stderr, "%u %llu\n", b, (unsigned long long)d);
        }
    }
    printf("busy: %u voices on, tape state %u len %u, dub %u\n", 0u, t_state, t_len, t_dub);
    for (k = 0; k < NV; k++) if (vo[k].stage) worst += 0;
    printf("mean %.0f cycles/sample, worst block %.0f cycles/sample\n", (double)tot / (899.0 * HALF_FRAMES), (double)worst / HALF_FRAMES);
    return 0;
}
