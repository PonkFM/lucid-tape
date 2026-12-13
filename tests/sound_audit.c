/* SPDX-License-Identifier: GPL-3.0-only */
/* Every sound of LUCID TAPE, one at a time, through the real audio interrupt (dry: no space, no dust): its peak, its
 * loudness and how long it rings, so the kits sit together and nothing is silent, broken or clipped. Then the tape:
 * a note recorded and played back at speed 1 and 1/2 must come back at its pitch and an octave down.
 *   cc -O2 -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/sound_audit tests/sound_audit.c -lm */
#define main host_main
#include "../firmware/src/lucidtape.c"
#undef main
#include <math.h>

static int32_t blk[2u * HALF_FRAMES];
static void render(uint32_t blocks, double *pk, double *rms, uint32_t *ring_ms, int16_t *rec, uint32_t rec_max)
{
    uint32_t b, i, last = 0, n = 0, wn = 0;
    double p = 0, w2 = 0, best = 0;
    for (b = 0; b < blocks; b++) {
        memset(blk, 0, sizeof blk);
        app_audio(blk, HALF_FRAMES);
        for (i = 0; i < HALF_FRAMES; i++) {
            double l = blk[2u * i], r = blk[2u * i + 1u], a = fabs(l) > fabs(r) ? fabs(l) : fabs(r);
            if (a > p) p = a;
            w2 += (l * l + r * r) / 2;
            if (++wn == 2205u) { double v = sqrt(w2 / wn); if (v > best) best = v; w2 = 0; wn = 0; }   /* 50 ms */
            if (a > 300) last = b * HALF_FRAMES + i;
            if (rec && n < rec_max) rec[n] = (int16_t)(l > 32767 ? 32767 : l < -32767 ? -32767 : l);
            n++;
        }
    }
    *pk = p;
    *rms = best;                                       /* the loudest 50 ms */
    *ring_ms = last * 1000u / FS;
}

static double pitch_of(const int16_t *x, uint32_t n)          /* autocorrelation: the strongest period 40..1000 Hz */
{
    uint32_t lag, best = 0, i;
    double bv = 0;
    for (lag = 44; lag < 1100; lag++) {
        double s = 0;
        for (i = 0; i + lag < n; i++) s += (double)x[i] * x[i + lag];
        if (s > bv) { bv = s; best = lag; }
    }
    return best ? (double)FS / best : 0;
}

int main(int argc, char **argv)
{
    FILE *audit = argc > 1 ? fopen(argv[1], "w") : 0;
    uint32_t k, p, ms;
    double pk, rms;
    static int16_t rec[FS * 2];
    g_space = 0; g_dust = 0; g_tone = 64;
    for (k = 0; k < 40u; k++) { memset(blk, 0, sizeof blk); app_audio(blk, HALF_FRAMES); }
    printf("%-10s %-14s %7s %7s %6s\n", "kit", "sound", "peak", "rms", "rings");
    for (k = 0; k < N_KIT; k++) {
        g_kit = (uint8_t)k;
        for (p = 0; p < N_PAD; p++) {
            post(EV_PAD_ON, p, 100);
            render(172, &pk, &rms, &ms, 0, 0);          /* 1 s held */
            post(EV_PAD_OFF, p, 0);
            { double pk2, rms2; uint32_t ms2; render(1200, &pk2, &rms2, &ms2, 0, 0); if (pk2 > pk) pk = pk2; if (rms2 > rms) rms = rms2; ms = ms2 ? 998u + ms2 : ms; }
            printf("%-10s %-14s %7.0f %7.0f %5ums%s\n", KITS[k].name, KITS[k].pad[p].name, pk, rms, ms,
                   rms < 1200 ? "  QUIET" : pk > 30000 ? "  LOUD" : "");
            if (audit) fprintf(audit, "%u %u %u %.0f %.0f\n", k, p, KITS[k].pad[p].lvl, pk, rms);
            post(EV_PANIC, 0, 0);
            render(40, &pk, &rms, &ms, 0, 0);
        }
    }
    g_kit = 0;
    for (k = 0; k < N_INST; k++) {
        double f;
        g_inst = (uint8_t)k;
        post(EV_KEY_ON, 7, 100);                        /* the octave above the root */
        render(160, &pk, &rms, &ms, rec, FS);
        post(EV_KEY_OFF, 7, 0);
        f = pitch_of(rec + 4410, 8820);
        printf("%-10s %-14s %7.0f %7.0f  pitch %.1f Hz (want %.1f)\n", "INST", INST[k].name, pk, rms, f,
               440.0 * pow(2.0, ((double)inst_pitch(7, 0) - 69.0) / 12.0));
        post(EV_PANIC, 0, 0);
        render(300, &pk, &rms, &ms, 0, 0);
    }
    /* the tape: a long glass note recorded free, then played at 1 and at 1/2 */
    {
        double f1, f2;
        g_inst = I_FLUTE;
        post(EV_REC, 0, 0);
        post(EV_KEY_ON, 7, 100);
        render(300, &pk, &rms, &ms, 0, 0);
        post(EV_KEY_OFF, 7, 0);
        post(EV_REC, 0, 0);
        render(20, &pk, &rms, &ms, 0, 0);
        printf("tape: state %u, %u samples (%u ms), %u beats, tempo asked %u.%u\n", t_state, t_len, t_len * 1000u / TFS,
               t_beats, t_tempo_val / 10u, t_tempo_val % 10u);
        post(EV_PANIC, 0, 0);
        render(120, &pk, &rms, &ms, 0, 0);
        tp = gh = 22050 << 12;
        render(100, &pk, &rms, &ms, rec, FS);
        f1 = pitch_of(rec + 2000, 8820);
        g_speed = 2;                                    /* 1/2 */
        render(200, &pk, &rms, &ms, 0, 0);
        tp = gh = 22050 << 12;
        render(100, &pk, &rms, &ms, rec, FS);
        f2 = pitch_of(rec + 2000, 8820);
        printf("tape pitch at 1: %.1f Hz, at 1/2: %.1f Hz (ratio %.3f, want 0.500)\n", f1, f2, f2 / f1);
    }
    if (audit) fclose(audit);
    return 0;
}
