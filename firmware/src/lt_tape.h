/* SPDX-License-Identifier: GPL-3.0-only */
/* LUCID TAPE: the tape, the frozen moment, the lo-fi chain and the audio interrupt.
 *
 * The tape is 9 seconds of 8-bit mu-law at 22.05 kHz (an old sampler's grain). It behaves like tape: it plays at any
 * speed in either direction, and an overdub is written where the head is, at the speed the tape runs, so what you
 * record at half speed plays back an octave up at normal speed, and what you record backwards plays forwards.
 *
 *   REC          the first take (in time with the beat when it runs: it starts on the next beat and closes on a bar);
 *                then overdub on / off. Held for a second: the tape is wiped
 *   speed        1/4 .. 2, gliding like a motor; FX reverses; SAVE prints both into the tape for good
 *   window       a part of the tape loops (1, 1/2, 1/4, 1/8, 1/16 of it, at any 16th)
 *   chop         16 slices on the keys (held: the slice loops), and tricks (repeats, reverse, half, double, a tape
 *                stop, a gate, a crush, a freeze): all "slip", the tape runs on underneath and comes back in time
 *   mangle       the slices jump about by themselves, in time
 *   erode        every pass wears the tape a little: darker, quieter, flakes missing
 *   freeze       the last half second becomes a cloud of grains that hangs in the air (and can be recorded)
 */
#pragma once

/* ---- the beat: 24 ticks a quarter from kit_clock while it runs; our own while it stands (REPEAT, the arpeggio) */
#define TQ 16u
static uint32_t tq_tick[TQ], tq_ofs[TQ], tq_n;
static void app_tick(uint32_t tick, uint32_t ofs) { if (tq_n < TQ) { tq_tick[tq_n] = tick; tq_ofs[tq_n] = ofs; tq_n++; } }
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

#define TAPE_MAX 200000u                        /* 9.07 s */
#define TFS 22050u
static uint8_t tape[TAPE_MAX] POOL;
enum { T_EMPTY, T_ARMED, T_REC, T_PLAY };
static volatile uint32_t t_state, t_len, t_dub, t_posv, t_win_s, t_win_l;   /* the ISR writes; the screen reads */
static volatile int32_t tp, gh;                 /* the head and the ghost (where it would be), Q12 samples */
static volatile uint32_t print_req, print_ack;  /* SAVE: the main loop asks, the ISR lets go of the tape */
static volatile uint32_t t_tempo_seq, t_tempo_val;   /* a free take's tempo (BPM x 10) for the main loop */
static volatile uint32_t ui_level, ui_slice, ui_frozen;
static uint32_t t_target, t_beats, t_spbeat, t_b0;
static uint32_t slip, tricks, chop_held, mangle_on, stop_q16 = 65536u, cur_tick;
static int32_t rg_lo, rg_len;                   /* a part that loops (Q12), 0: none */
static int32_t xf_pos, xf_n;                    /* a crossfade from where the head was */
static int32_t t_spd = 4096, t_gain, er_lp, dub_acc, rec_acc;
static uint32_t t_widx, dub_n, rec_n;

enum { TR_R4 = 1, TR_R8 = 2, TR_R16 = 4, TR_R32 = 8, TR_REV = 16, TR_HALF = 32, TR_DOUBLE = 64, TR_STOP = 128,
       TR_GATE = 256, TR_CRUSH = 512, TR_FREEZE = 1024 };
#define TR_REPEAT (TR_R4 | TR_R8 | TR_R16 | TR_R32)
#define TR_MOVE (TR_REPEAT | TR_REV | TR_HALF | TR_DOUBLE | TR_STOP)

static const uint16_t SPEEDS[] = {1024, 1365, 2048, 2731, 3072, 4096, 5461, 6144, 8192};
static const char *const SPEED_NAME[] = {"1/4", "1/3", "1/2", "2/3", "3/4", "1", "4/3", "3/2", "2"};
#define N_SPEED 9u
#define SPEED_ONE 5u
static const uint16_t FADES[4] = {32767, 29490, 24575, 16384};          /* an overdub keeps 100, 90, 75, 50 % */
static const char *const FADE_NAME[4] = {"KEEP", "90%", "75%", "50%"};
static const uint16_t ERODE_K[5] = {32767, 30000, 25000, 19000, 13000};
static const uint16_t ERODE_G[5] = {32767, 32720, 32600, 32300, 31600};
static const char *const ERODE_NAME[5] = {"OFF", "DUST", "WEAR", "DECAY", "RUIN"};

static uint8_t ulaw_enc(int32_t x)
{
    uint32_t sign = 0, e, m, ax;
    if (x < 0) { x = -x; sign = 128u; }
    if (x > 32635) x = 32635;
    ax = (uint32_t)x + 132u;
    e = ULAW_EXP[(ax >> 7) & 255u];
    m = (ax >> (e + 3u)) & 15u;
    return (uint8_t)~(sign | e << 4 | m);
}

static int32_t t_read(int32_t q, uint32_t len)  /* the tape at q (Q12), between two samples */
{
    uint32_t i = (uint32_t)q >> 12, j = i + 1u;
    int32_t a, b;
    if (i >= len) i = 0;
    if (j >= len) j = 0;
    a = ULAW[tape[i]];
    b = ULAW[tape[j]];
    return a + (((b - a) * (q & 4095)) >> 12);
}

static int32_t wrap(int32_t q, int32_t lo, int32_t n)   /* into [lo, lo + n) */
{
    if (n <= 0) return lo;
    while (q >= lo + n) q -= n;
    while (q < lo) q += n;
    return q;
}

static void jump_to(int32_t q)                  /* the head goes there, with a 1.5 ms crossfade */
{
    xf_pos = tp;
    xf_n = 64;
    tp = q;
}

/* the beat in tape samples now (for repeats), whatever plays */
static uint32_t beat_len(void)
{
    if (t_spbeat) return t_spbeat;
    return (clock_quarter() >> 1);
}

static void t_wipe(void)
{
    t_state = T_EMPTY; t_len = 0; t_dub = 0; tp = gh = 0;
    t_beats = t_spbeat = 0; t_target = 0;
    slip = 0; tricks = 0; chop_held = 0; mangle_on = 0; rg_len = 0; xf_n = 0;
    vis_push(V_TAPE, T_EMPTY, 0);
}

static void t_play_from(int32_t q)
{
    t_state = T_PLAY;
    tp = gh = q;
    t_widx = (uint32_t)q >> 12;
    dub_acc = 0; dub_n = 0;
    vis_push(V_TAPE, T_PLAY, 0);
}

static void t_close(uint32_t run)
{
    uint32_t len = t_len;
    if (len < 2205u) { t_wipe(); return; }      /* (under 0.1 s: a slip of the finger) */
    if (run) {                                  /* in time: whole bars, the nearest unless pressed well early */
        uint32_t spb = clock_quarter() >> 1, bar = spb * 4u, bars;
        if (!bar) bar = 1;
        bars = (len + bar * 3u / 4u) / bar;
        if (!bars) bars = 1;
        while (bars > 1u && bars * bar > TAPE_MAX) bars--;
        if (bars * bar > TAPE_MAX) { bars = 0; }
        if (bars) {
            t_beats = bars * 4u;
            t_spbeat = spb;
            if (bars * bar > len) { t_target = bars * bar; return; }   /* records on to the bar line */
            t_len = bars * bar;
            t_play_from((int32_t)((len - bars * bar) << 12));          /* (late: in step with the beat) */
            return;
        }
    }
    {                                           /* free: its length sets the tempo, in whole bars if it can */
        uint32_t tempo = clk_tempo < 40u ? 40u : clk_tempo, spb = TFS * 60u / tempo, beats, bars, bpm10;
        beats = (len + spb / 2u) / spb;
        bars = (len + spb * 2u) / (spb * 4u);
        if (bars) {
            bpm10 = bars * 4u * 13230000u / len;
            if (bpm10 >= 550u && bpm10 <= 1700u) beats = bars * 4u;
        }
        if (!beats) beats = 1;
        while (beats * 13230000u / len > 2400u && beats > 1u) beats >>= 1;
        while (beats * 13230000u / len < 400u && beats < 64u) beats <<= 1;
        bpm10 = beats * 13230000u / len;
        t_beats = beats;
        t_spbeat = len / beats;
        t_b0 = 0;
        t_tempo_val = bpm10;
        t_tempo_seq = t_tempo_seq + 1u;
    }
    t_play_from(0);
}

static void region_set(int32_t lo_samples, int32_t n_samples)
{
    if (n_samples < 64) n_samples = 64;
    if (n_samples > (int32_t)t_len) n_samples = (int32_t)t_len;
    if (lo_samples < 0) lo_samples = 0;
    if (lo_samples + n_samples > (int32_t)t_len) lo_samples = (int32_t)t_len - n_samples;
    rg_lo = lo_samples << 12;
    rg_len = n_samples << 12;
}

static void slice_region(uint32_t s, uint32_t jump)
{
    uint32_t wl = t_win_l ? t_win_l : t_len, sl = wl / 16u;
    int32_t lo = (int32_t)(t_win_s + s * sl);
    region_set(lo, (int32_t)sl);
    if (jump) jump_to(g_rev ? ((lo + (int32_t)sl) << 12) - 1 : lo << 12);
    slip = 1;
}

static void region_update(void)                 /* after keys change: which part loops, if any */
{
    uint32_t k;
    if (chop_held) {
        for (k = 15u; k < 16u; k--) if (chop_held >> k & 1u) break;     /* the highest held */
        slice_region(k, 0);
    } else if (tricks & TR_REPEAT) {
        /* keeps the region it made */
    } else if (mangle_on) {
    } else rg_len = 0;
    if (!rg_len && !(tricks & TR_MOVE) && !mangle_on && slip) {         /* back in step: to the ghost */
        jump_to(gh);
        slip = 0;
        stop_q16 = 65536u;
    }
}

static void chop_on(uint32_t key)
{
    if (t_state != T_PLAY) {
        if (key == 26u) tricks |= TR_FREEZE;    /* (a freeze needs no tape) */
        return;
    }
    if (key < 16u) {
        chop_held |= 1u << key;
        slice_region(key, 1);
        vis_push(V_TAPE, 10u + key, 0);
        return;
    }
    tricks |= 1u << (key - 16u);
    if (key <= 19u) {                           /* a repeat: from here, a beat's part */
        uint32_t n = beat_len() >> (key - 16u);
        int32_t at = tp >> 12;
        region_set(g_rev ? at - (int32_t)n : at, (int32_t)n);
        slip = 1;
    }
    if (tricks & (TR_REV | TR_HALF | TR_DOUBLE | TR_STOP)) slip = 1;
    if (key == 23u) stop_q16 = 65536u;
    vis_push(V_TAPE, 30u + key, 0);
}

static void chop_off(uint32_t key)
{
    if (key < 16u) chop_held &= ~(1u << key);
    else tricks &= ~(1u << (key - 16u));
    if (t_state == T_PLAY) region_update();
}

/* ---- the frozen moment: the last half second, kept as grains */
#define RING 11264u
static uint8_t ring[RING] POOL;
static uint32_t ring_w, ring_n;
static int32_t ring_acc, fz_g;
typedef struct { uint32_t pos, inc, w, wstep; int32_t pl; } grain_t;
static grain_t grn[4];
static uint32_t gr_wait;

static void grain_start(grain_t *g)
{
    uint32_t r = rnd(), len = 1800u + (r & 2047u), span, rel, pr = (r >> 12) & 15u;
    g->inc = pr < 9u ? 2048u : pr < 13u ? 4096u : 1024u;                /* as it was, an octave up, an octave down */
    g->inc += (uint32_t)((int32_t)((r >> 16) & 63u) - 32);              /* (a hair off: it shimmers) */
    span = (len * g->inc) >> 12;
    rel = 400u + rnd() % (RING - 800u - span);
    g->pos = ((ring_w + rel) % RING) << 12;
    g->w = 0;
    g->wstep = (256u << 16) / len;
    g->pl = (r & 1u) ? 1 : -1;
    gr_wait = len / 3u;
}

static void freeze_chunk(int32_t *L, int32_t *R, uint32_t on)
{
    uint32_t i, k;
    int32_t target = on ? 22000 : 0;
    if (!fz_g && !on) return;
    for (i = 0; i < 16u; i++) {
        int32_t sl = 0, sr = 0;
        if (gr_wait) gr_wait--;
        else {
            for (k = 0; k < 4u; k++) if (!grn[k].wstep || grn[k].w >= (256u << 16)) break;
            grain_start(&grn[k < 4u ? k : rnd() & 3u]);
        }
        for (k = 0; k < 4u; k++) {
            grain_t *g = &grn[k];
            uint32_t wi;
            int32_t s, win, a, b, ix;
            if (!g->wstep || g->w >= (256u << 16)) continue;
            wi = g->w >> 16;
            win = HANN[wi] + (((HANN[wi + 1u] - HANN[wi]) * (int32_t)((g->w >> 8) & 255u)) >> 8);
            ix = (int32_t)(g->pos >> 12);
            a = ULAW[ring[(uint32_t)ix % RING]];
            b = ULAW[ring[(uint32_t)(ix + 1) % RING]];
            s = a + (((b - a) * (int32_t)(g->pos & 4095u)) >> 12);
            s = (s * win) >> 15;
            if (g->pl > 0) { sr += s; sl += s >> 1; } else { sl += s; sr += s >> 1; }
            g->pos += g->inc;
            if (g->pos >= (RING << 12)) g->pos -= RING << 12;
            g->w += g->wstep;
        }
        fz_g += (target - fz_g) >> 9;
        L[i] += (sl * fz_g) >> 15;
        R[i] += (sr * fz_g) >> 15;
    }
    if (!on && fz_g < 64) fz_g = 0;
}

/* ---- the tape, 16 frames at a time. live: what is played (L, R), recorded; out: the tape's sound */
static int32_t live_l[256], live_r[256], grv_l[256], grv_r[256], tape_o[256];

static void tape_chunk(uint32_t c, uint32_t fol, uint32_t run)
{
    uint32_t i, len = t_len, st = t_state, fade = FADES[g_fade & 3u], er = g_erode % 5u;
    int32_t base, eff, dir = g_rev ? -1 : 1, edir, wlo, wn, rlo, rn, gate = 1, h = tp, g2 = gh;
    int32_t tg = (g_mute || print_req) ? 0 : 32767;
    if (print_req && st == T_PLAY && t_gain == 0) { print_ack = 1; for (i = 0; i < 16u; i++) tape_o[c + i] = 0; return; }
    print_ack = 0;
    if (st == T_REC) {                          /* the first take */
        for (i = 0; i < 16u; i++) {
            rec_acc += (live_l[c + i] + live_r[c + i]) >> 1;
            tape_o[c + i] = 0;
            if (++rec_n == 2u) {
                if (len < TAPE_MAX) tape[len++] = ulaw_enc(rec_acc >> 1);
                rec_acc = 0; rec_n = 0;
            }
        }
        t_len = len;
        if ((t_target && len >= t_target) || len >= TAPE_MAX) {
            if (len >= TAPE_MAX && !t_target) t_close(run);
            else { if (t_target) t_len = t_target; t_target = 0; t_play_from(0); }
        }
        return;
    }
    if (st != T_PLAY || !len) { for (i = 0; i < 16u; i++) tape_o[c + i] = 0; t_gain = 0; return; }

    /* the window: a part of the tape loops */
    {
        uint32_t div = g_win_div % 5u, wl = len >> div, ws;
        if (wl < 512u) wl = len < 512u ? len : 512u;
        ws = div ? (len >> 4) * (g_win_pos & 15u) : 0u;
        if (ws + wl > len) ws = len - wl;
        if (ws != t_win_s || wl != t_win_l) {
            t_win_s = ws; t_win_l = wl;
            if (!slip && ((uint32_t)h >> 12 < ws || (uint32_t)h >> 12 >= ws + wl)) { jump_to((int32_t)ws << 12); h = tp; g2 = h; }
            rg_len = 0; chop_held = 0;
        }
        wlo = (int32_t)ws << 12; wn = (int32_t)wl << 12;
    }
    /* the motor */
    t_spd += ((int32_t)SPEEDS[g_speed % N_SPEED] - t_spd) >> 3;
    base = (int32_t)(((uint32_t)t_spd * fol) >> 13);                     /* (x 1/2: the tape runs at 22.05 kHz) */
    base += ((base >> 8) * wdev) >> 8;
    eff = base;
    if (tricks & TR_HALF) eff >>= 1;
    if (tricks & TR_DOUBLE) eff <<= 1;
    if (tricks & TR_STOP) {
        stop_q16 = stop_q16 > 40u ? stop_q16 - 40u : 0u;
        eff = (int32_t)(((int64_t)eff * stop_q16) >> 16);
    }
    edir = (tricks & TR_REV) ? -dir : dir;
    if (rg_len) { rlo = rg_lo; rn = rg_len; } else { rlo = wlo; rn = wn; }
    if (tricks & TR_GATE) gate = (cur_tick % 6u) < 3u;
    for (i = 0; i < 16u; i++) {
        int32_t s, m;
        uint32_t idx;
        g2 = wrap(g2 + dir * base, wlo, wn);
        if (slip) h = wrap(h + edir * eff, rlo, rn);
        else h = g2;
        s = t_read(h, len);
        if (xf_n) {                             /* the old place fades as the new comes in */
            int32_t o;
            xf_pos = wrap(xf_pos + edir * eff, 0, (int32_t)len << 12);
            o = t_read(xf_pos, len);
            s = (s * (64 - xf_n) + o * xf_n) >> 6;
            xf_n--;
        }
        if (tricks & TR_CRUSH) { static int32_t hold; static uint32_t hc; if (++hc >= 6u) { hc = 0; hold = s & ~2047; } s = hold; }
        if (!gate) s = 0;
        t_gain += (tg - t_gain) >> 6;
        tape_o[c + i] = (s * t_gain) >> 15;
        /* overdub and erosion, where the head leaves a sample (only when it runs in step) */
        m = (live_l[c + i] + live_r[c + i]) >> 1;
        dub_acc += m; dub_n++;
        idx = (uint32_t)h >> 12;
        if (idx != t_widx) {
            uint32_t w = t_widx < len ? t_widx : 0u;
            if (!slip && (t_dub || er)) {
                int32_t old = ULAW[tape[w]], nv = old;
                if (er) {
                    er_lp += ((old - er_lp) * (int32_t)ERODE_K[er]) >> 15;
                    nv = (er_lp * (int32_t)ERODE_G[er]) >> 15;
                    if (er >= 3u && (rnd() & 4095u) < er * er) nv >>= 2;            /* a flake gone */
                }
                if (t_dub) {
                    nv = (nv * (int32_t)fade) >> 15;
                    nv += (dub_acc * (int32_t)RECIP[dub_n < 32u ? dub_n : 32u]) >> 15;
                }
                tape[w] = ulaw_enc(nv);
            }
            t_widx = idx;
            dub_acc = 0; dub_n = 0;
        }
    }
    tp = h; gh = g2;
    t_posv = (uint32_t)h >> 12;
    if (t_win_l) ui_slice = ((uint32_t)(h >> 12) - t_win_s) * 16u / t_win_l;
}

/* ---- events from the main loop */
enum { EV_PAD_ON = 1, EV_PAD_OFF, EV_KEY_ON, EV_KEY_OFF, EV_MIDI_ON, EV_MIDI_OFF, EV_CHOP_ON, EV_CHOP_OFF, EV_REC,
       EV_CLEAR, EV_KIT, EV_PANIC, EV_REC_CANCEL };
static uint32_t held_rep;                       /* keys held for REPEAT / the arpeggio */
static uint32_t arp_i, arp_k;

static void on_event(uint32_t e)
{
    uint32_t ty = e >> 16, a = e >> 8 & 255u, b = e & 255u;
    switch (ty) {
    case EV_PAD_ON: pad_hit(a, b, SRC_PAD, 0, 0); held_rep |= 1u << a; break;
    case EV_PAD_OFF:
        held_rep &= ~(1u << a);
        voice_release(SRC_PAD, a);              /* (only held sounds care) */
        break;
    case EV_KEY_ON:
        held_rep |= 1u << a;
        if (!g_rep) note_play(inst_pitch(a, g_oct), b, SRC_KEY, a);
        break;
    case EV_KEY_OFF: held_rep &= ~(1u << a); voice_release(SRC_KEY, a); break;
    case EV_MIDI_ON: note_play(a, b, SRC_MIDI, a); break;
    case EV_MIDI_OFF: voice_release(SRC_MIDI, a); break;
    case EV_CHOP_ON: chop_on(a); break;
    case EV_CHOP_OFF: chop_off(a); break;
    case EV_REC:
        switch (t_state) {
        case T_EMPTY:
            if (clk_run) { t_state = T_ARMED; vis_push(V_TAPE, T_ARMED, 0); }
            else { t_state = T_REC; t_len = 0; rec_acc = 0; rec_n = 0; t_b0 = 0; t_target = 0; vis_push(V_TAPE, T_REC, 0); }
            break;
        case T_ARMED: t_state = T_EMPTY; vis_push(V_TAPE, T_EMPTY, 0); break;
        case T_REC: if (!t_target) t_close(clk_run); break;
        default: t_dub = !t_dub; t_widx = (uint32_t)tp >> 12; dub_acc = 0; dub_n = 0; vis_push(V_TAPE, T_PLAY, t_dub); break;
        }
        break;
    case EV_CLEAR: t_wipe(); break;
    case EV_REC_CANCEL: if (t_state == T_ARMED) { t_state = T_EMPTY; vis_push(V_TAPE, T_EMPTY, 0); } break;
    case EV_KIT: held_rep = 0; break;
    default: {                                  /* EV_PANIC */
        uint32_t i;
        for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 3;
        held_rep = 0;
        break;
    }
    }
}


static uint32_t bar_n, free_acc, free_tick, last_run;

static void sixteenth(uint32_t s16, uint32_t run)
{
    if (run) {
        if (s16 == 0u) bar_n++;
        groove_step(s16, bar_n);
        if (g_wander) wander_step(s16);
    }
    if (g_rep && held_rep) {
        if (g_mode == 0u) {                     /* PADS: the held pads again */
            uint32_t k;
            for (k = 0; k < 27u; k++) if (held_rep >> k & 1u) pad_hit(k, 84u + (rnd() & 15u), SRC_PAD, 0, 0);
        } else if (g_mode == 1u) {              /* PLAY: the held keys, upwards */
            uint32_t k, n = 0;
            for (k = 0; k < 27u; k++) if (held_rep >> k & 1u) n++;
            if (n) {
                uint32_t want = arp_i++ % n, j = 0;
                for (k = 0; k < 27u; k++) if (held_rep >> k & 1u) { if (j++ == want) break; }
                voice_release(SRC_ARP, arp_k);
                note_play(inst_pitch(k, g_oct), 84u + (rnd() & 15u), SRC_ARP, k);
                arp_k = k;
            }
        }
    }
    if (g_mode == 2u && g_rep && t_state == T_PLAY && !chop_held && !(tricks & TR_MOVE)) {   /* MANGLE */
        if ((rnd() & 255u) < 120u) {
            mangle_on = 1;
            slice_region(rnd() & 15u, 1);
            vis_push(V_TAPE, 10u + ((uint32_t)(rg_lo >> 12) - t_win_s) * 16u / (t_win_l ? t_win_l : 1u), 0);
        } else if (mangle_on) { mangle_on = 0; region_update(); }
    } else if (mangle_on && (!g_rep || g_mode != 2u)) { mangle_on = 0; region_update(); }
}

static void on_tick(uint32_t t, uint32_t run)
{
    uint32_t pos = t % 96u, s = pos / 6u, off = pos - s * 6u, sw = run ? GROOVES[g_groove % N_GROOVE].swing : 0u;
    cur_tick = t;
    if (run && t_state == T_ARMED && t % 24u == 0u) {   /* the take starts on the beat */
        t_state = T_REC; t_len = 0; rec_acc = 0; rec_n = 0; t_target = 0; t_b0 = (t / 24u) % 4u;
        vis_push(V_TAPE, T_REC, 0);
    }
    if (run && t == 0u && t_state == T_PLAY && t_beats && !g_win_div && !slip) {   /* PLAY: the tape lines up */
        uint32_t at = ((4u - t_b0) % 4u) * t_spbeat;
        jump_to((int32_t)((at < t_len ? at : 0u) << 12));
        gh = tp;
    }
    if (off == ((s & 3u) == 2u ? sw : (s & 1u) ? sw >> 1 : 0u)) sixteenth(s, run);
}

/* ---- the lo-fi chain: TONE (a DJ filter), DUST (wobble, saturation, hiss, crackle, crush), SPACE (echo, reverb) */
#define DLEN 12000u
static int16_t dl_buf[DLEN] POOL, dr_buf[DLEN] POOL;
static const uint16_t CLEN[8] = {557, 593, 641, 677, 569, 605, 653, 689};
static const uint16_t ALEN[4] = {277, 219, 283, 227};
static int16_t comb_mem[557 + 593 + 641 + 677 + 569 + 605 + 653 + 689] POOL;
static int16_t ap_mem[277 + 219 + 283 + 227] POOL;
/* fixed at build time: the audio interrupt runs before app_main, so nothing it touches may wait for set-up */
static int16_t *const comb_b[8] = {comb_mem, comb_mem + 557, comb_mem + 1150, comb_mem + 1791,
                                   comb_mem + 2468, comb_mem + 3037, comb_mem + 3642, comb_mem + 4295};
static int16_t *const ap_b[4] = {ap_mem, ap_mem + 277, ap_mem + 496, ap_mem + 779};
static uint16_t comb_i[8], ap_i[4];
static int32_t comb_f[8];
static uint32_t wow_ph, flut_ph, dw, fx_rng = 0xC0FFEE11u, crush_c;
static int32_t f_l1, f_l2, f_r1, f_r2, hiss_lp, crk, d_fl, d_fr, wet_l, wet_r, wet_pl, wet_pr, half_x, crush_l, crush_r;

static void reverb_half(int32_t in, uint32_t room, int32_t *ol, int32_t *or_)
{
    uint32_t c;
    int32_t sum[2] = {0, 0};
    for (c = 0; c < 8u; c++) {
        int16_t *b = comb_b[c];
        uint32_t i = comb_i[c];
        int32_t y = b[i];
        comb_f[c] = (y * 21299 + comb_f[c] * 11469) >> 15;
        b[i] = sat16(in + ((comb_f[c] * (int32_t)room) >> 15));
        if (++i >= CLEN[c]) i = 0;
        comb_i[c] = (uint16_t)i;
        sum[c >> 2] += y;
    }
    for (c = 0; c < 4u; c++) {
        int16_t *b = ap_b[c];
        uint32_t i = ap_i[c];
        int32_t x = sum[c >> 1], y = b[i];
        b[i] = sat16(x + (y >> 1));
        sum[c >> 1] = y - x;
        if (++i >= ALEN[c]) i = 0;
        ap_i[c] = (uint16_t)i;
    }
    *ol = sum[0];
    *or_ = sum[1];
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, c, q = 0, run, bpm, dust = g_dust, space = g_space, tone = g_tone, room, dt, fbk, cth, fol = 4096, fz;
    int32_t vol, norm, drive, dry, tf, lvl = 0;
    while (evq_r != evq_w) { on_event(evq[evq_r % EVQ]); evq_r = evq_r + 1u; }
    tq_n = 0;
    clock_audio(n);
    run = clk_run;
    if (last_run && !run) {                     /* stopped: what the band and WANDER play stops */
        for (i = 0; i < NV; i++) if (vo[i].stage && (vo[i].src == SRC_AUTO || vo[i].src == SRC_GROOVE) && vo[i].stage != 3u) vo[i].stage = 3;
        if (t_state == T_ARMED) { t_state = T_EMPTY; vis_push(V_TAPE, T_EMPTY, 0); }
    }
    last_run = run;
    bpm = clk_tempo < 40u ? 40u : clk_tempo > 240u ? 240u : clk_tempo;
    if (!run) {
        uint32_t per = (FS * 60u) / (bpm * 24u);
        free_acc += n;
        while (free_acc >= per && tq_n < TQ) { free_acc -= per; tq_tick[tq_n] = free_tick++; tq_ofs[tq_n] = n - 1u - (free_acc < n ? free_acc : n - 1u); tq_n++; }
    }
    if (run && t_beats && t_spbeat) {           /* the tape follows the tempo, as tape does */
        uint32_t cur = clock_quarter() >> 1;
        if (cur) fol = (t_spbeat << 12) / cur;
        if (fol < 2048u) fol = 2048u;
        if (fol > 8192u) fol = 8192u;
    }
    fz = g_freeze || (tricks & TR_FREEZE);
    ui_frozen = fz;
    for (i = 0; i < n; i++) live_l[i] = live_r[i] = grv_l[i] = grv_r[i] = 0;
    for (c = 0; c < n; c += 16u) {
        uint32_t v;
        while (q < tq_n && tq_ofs[q] < c + 16u) { on_tick(tq_tick[q], run); q++; }
        wow_ph += 1243000u * 16u; flut_ph += 9300000u * 16u;           /* 0.29 Hz and 2.2 Hz */
        wdev = ((sine(wow_ph) * (int32_t)dust * 4) >> 15) + ((sine(flut_ph) * (int32_t)dust) >> 16);
        for (v = 0; v < NV; v++)
            if (vo[v].stage) {
                if (vo[v].bus) voice_chunk(&vo[v], grv_l + c, grv_r + c);
                else voice_chunk(&vo[v], live_l + c, live_r + c);
            }
        freeze_chunk(live_l + c, live_r + c, fz);
        tape_chunk(c, fol, run);
        if (!fz && !fz_g) {                     /* the last half second, kept for a freeze */
            for (i = c; i < c + 16u; i++) {
                ring_acc += ((live_l[i] + live_r[i] + grv_l[i] + grv_r[i]) >> 2) + (tape_o[i] >> 1);
                if (++ring_n == 2u) { ring[ring_w] = ulaw_enc(ring_acc >> 1); ring_w = ring_w + 1u < RING ? ring_w + 1u : 0u; ring_acc = 0; ring_n = 0; }
            }
        }
    }
    /* the chain's settings for this block */
    tf = tone == 64u ? 0 : TONE_F[tone & 127u];
    drive = 32768 + (int32_t)dust * 180;
    norm = (int32_t)((21845u << 15) / (uint32_t)drive);
    room = 25559u + space * 41u;
    fbk = 11000u + space * 60u;
    dt = 992250u / bpm;
    if (dt > DLEN - 2u) dt = DLEN - 2u;
    dry = 32767 - (int32_t)space * 55;
    cth = dust / 9u;
    vol = midi_vol_q15();
    for (i = 0; i < n; i++) {
        int32_t L = live_l[i] + grv_l[i] + tape_o[i], R = live_r[i] + grv_r[i] + tape_o[i], d;
        L = L > 65535 ? 65535 : L < -65535 ? -65535 : L;
        R = R > 65535 ? 65535 : R < -65535 ? -65535 : R;
        lvl += (live_l[i] < 0 ? -live_l[i] : live_l[i]) + (tape_o[i] < 0 ? -tape_o[i] : tape_o[i]);
        if (tf) {                               /* TONE: below the middle a low-pass, above a high-pass */
            int32_t hl, hr;
            f_l1 += (tf * f_l2) >> 15; hl = L - f_l1 - ((f_l2 * 23000) >> 15);
            hl = hl > 65535 ? 65535 : hl < -65535 ? -65535 : hl;
            f_l2 += (tf * hl) >> 15;
            f_r1 += (tf * f_r2) >> 15; hr = R - f_r1 - ((f_r2 * 23000) >> 15);
            hr = hr > 65535 ? 65535 : hr < -65535 ? -65535 : hr;
            f_r2 += (tf * hr) >> 15;
            f_l2 = f_l2 > 65535 ? 65535 : f_l2 < -65535 ? -65535 : f_l2;
            f_r2 = f_r2 > 65535 ? 65535 : f_r2 < -65535 ? -65535 : f_r2;
            f_l1 = f_l1 > 65535 ? 65535 : f_l1 < -65535 ? -65535 : f_l1;
            f_r1 = f_r1 > 65535 ? 65535 : f_r1 < -65535 ? -65535 : f_r1;
            if (tone < 64u) { L = f_l1; R = f_r1; } else { L = hl; R = hr; }
        }
        /* DUST: a soft saturation, hiss, crackle, and past 90 a sampler's crush */
        L = L > 38000 ? 38000 : L < -38000 ? -38000 : L;
        R = R > 38000 ? 38000 : R < -38000 ? -38000 : R;
        L = (L * drive) >> 15; R = (R * drive) >> 15;
        if (L > 32767) L = 32767;
        if (L < -32767) L = -32767;
        if (R > 32767) R = 32767;
        if (R < -32767) R = -32767;
        d = (((L * L) >> 15) * L) >> 15; L = (((3 * L - d) >> 1) * norm) >> 15;
        d = (((R * R) >> 15) * R) >> 15; R = (((3 * R - d) >> 1) * norm) >> 15;
        fx_rng ^= fx_rng << 13; fx_rng ^= fx_rng >> 17; fx_rng ^= fx_rng << 5;
        hiss_lp += (((int32_t)fx_rng >> 22) - hiss_lp) >> 2;
        if ((fx_rng >> 16) < cth) crk = (((int32_t)(fx_rng << 16) >> 20) * (int32_t)dust) >> 7;
        L += ((hiss_lp * (int32_t)dust) >> 9) + crk;
        R += ((hiss_lp * (int32_t)dust) >> 9) + crk;
        crk = (crk * -14000) >> 15;
        if (dust > 90u) {
            uint32_t hold = 1u + (dust - 90u) / 12u;
            if (++crush_c >= hold) { crush_c = 0; crush_l = L & ~511; crush_r = R & ~511; }
            L = crush_l; R = crush_r;
        }
        /* SPACE: echo and reverb, on the pair of frames */
        if (i & 1u) {
            int32_t hin = (half_x + ((L + R) >> 1)) >> 1, rd, l_out, r_out, nl, rin;
            rd = (int32_t)dw - (int32_t)dt;
            if (rd < 0) rd += (int32_t)DLEN;
            l_out = dl_buf[rd];
            r_out = dr_buf[rd];
            d_fl += ((l_out - d_fl) * 14000) >> 15;
            d_fr += ((r_out - d_fr) * 14000) >> 15;
            nl = ((hin * (int32_t)space) >> 8) + ((d_fr * (int32_t)fbk) >> 15);
            dl_buf[dw] = sat16(nl);
            dr_buf[dw] = sat16((d_fl * (int32_t)fbk) >> 15);
            if (++dw >= DLEN) dw = 0;
            rin = (((hin * (int32_t)space) >> 7) + ((l_out + r_out) >> 2)) >> 4;
            wet_pl = wet_l; wet_pr = wet_r;
            reverb_half(rin, room, &wet_l, &wet_r);
            wet_l = (wet_l * 3) / 2 + l_out;
            wet_r = (wet_r * 3) / 2 + r_out;
        } else half_x = (L + R) >> 1;
        {
            int32_t wl = (i & 1u) ? wet_l : (wet_l + wet_pl) >> 1, wr = (i & 1u) ? wet_r : (wet_r + wet_pr) >> 1;
            int32_t ol = ((L * dry) >> 15) + wl, or_ = ((R * dry) >> 15) + wr;
            out[2u * i] += (ol * vol) >> 15;
            out[2u * i + 1u] += (or_ * vol) >> 15;
        }
    }
    ui_level = (ui_level * 3u + (uint32_t)(lvl / (int32_t)n)) >> 2;
}
