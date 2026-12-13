/* SPDX-License-Identifier: GPL-3.0-only */
/* LUCID TAPE: a dream-tape sampler for the M-VAVE FM-1.
 *
 * Play sounds, catch them on the tape, then bend the tape the way you would steer a lucid dream: backwards, slower,
 * faster, chopped, repeated, frozen, worn away. Six kits of sounds made from scratch (drums, found sounds, textures)
 * and ten instruments that always play in key. On the screen, a face cut from paper that keeps becoming someone new,
 * sleeps when nothing plays, and goes through everything the tape goes through.
 *
 *   SEL               the keys: PADS (drums, found sounds, the instrument), PLAY (the instrument), CHOP (the tape)
 *   REC               the loop: a take (in time if the beat runs), then overdub on/off; held for a second: wipe
 *   FX                the tape backwards          SAVE   PRINT: the speed and the direction, into the tape for good
 *   LFO               FREEZE: the last half second hangs in the air (record it, play over it)
 *   ARP               REPEAT (PADS), ARPEGGIO (PLAY), MANGLE (CHOP: the slices jump about in time)
 *   ENV               BLOOM: every new note swells in and stops, like tape played backwards
 *   PLAY              the groove on/off          SEQ    WANDER: it plays by itself (and starts the groove)
 *   HOME              the tape mute (and back from the help or the settings)
 *   OCT- OCT+         the instrument's octave
 *   PRESETS           the kit (CHOP: where the window sits)
 *   SELECT            the groove (CHOP: how big the window is)
 *   ALGORITHM         the instrument (CHOP: ERODE, the tape wears away as it plays)
 *   K1 SPEED  K2 DUST  K3 SPACE  K4 TONE
 *   EDIT              how to play (twice: the CHOP keys); GLO the settings (MIDI channel, sync, tempo, FADE)
 *   MIDI in           notes play the instrument; a program change picks the kit; a MIDI clock leads
 *
 * Built on Dinghy (zvenson), on Felucca (Leo Kuroshita, Hügelton Instruments) and SLOOP (isod89).
 * Integers only (no FPU), no 64-bit division. tests/host.c runs this file on a computer. */
#include <stdint.h>
#ifndef APP_NAME
#define APP_NAME "LUCID TAPE"
#endif
#define STORE_MAGIC 0x5444434Cu                 /* "LCDT": our settings, never another firmware's */
#define CV_MAX (240u * 60u)                     /* a strip of the screen; the picture goes out in four */
#define BACKUP_TAG0 'L'
#define BACKUP_TAG1 'T'
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"

#define POOL __attribute__((section(".pool")))
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif

/* =====================================================================================================================
 * Parameters (the main loop writes, the audio ISR reads) and the queues between them
 * ===================================================================================================================== */
static volatile uint8_t g_kit, g_inst, g_groove, g_speed = 5, g_dust = 40, g_space = 56, g_tone = 64;
static volatile uint8_t g_mode, g_bloom, g_rep, g_wander, g_rev, g_mute, g_freeze, g_fade, g_erode, g_win_div, g_win_pos;
static volatile int8_t g_oct;

#define EVQ 64u
static volatile uint32_t evq[EVQ], evq_w, evq_r;
static void post(uint32_t type, uint32_t a, uint32_t b)
{
    uint32_t w = evq_w;
    if (w - evq_r >= EVQ) return;
    evq[w % EVQ] = type << 16 | (a & 255u) << 8 | (b & 255u);
    evq_w = w + 1u;
}
#define VISQ 32u
static volatile uint32_t visq[VISQ], visq_w;
static void vis_push(uint32_t kind, uint32_t a, uint32_t b)
{
    uint32_t w = visq_w;
    visq[w % VISQ] = kind << 16 | (a & 255u) << 8 | (b & 255u);
    visq_w = w + 1u;
}

#include "lt_tables.h"
#include "lt_sound.h"

/* MIDI in (kit_midi.h): notes play the instrument, a program change picks the kit */
static volatile int32_t prog_req = -1;
static void midi_note_in(uint32_t on, uint32_t note, uint32_t vel);
#define MIDI_NOTE(on, note, vel) midi_note_in((on), (note), (vel))
#define MIDI_PANIC() post(12u, 0, 0)
#define MIDI_PROGRAM(n) (prog_req = (int32_t)(n))
#include "kit_midi.h"

#include "lt_tape.h"
static void midi_note_in(uint32_t on, uint32_t note, uint32_t vel) { post(on ? EV_MIDI_ON : EV_MIDI_OFF, note, vel); }

#include "kit_mirror.h"
#define BACKUP_STOP() (post(EV_PANIC, 0, 0), clock_stop())
#include "kit_backup.h"

/* =====================================================================================================================
 * Settings
 * ===================================================================================================================== */
#define SET_VER 1u
static struct {
    uint8_t ver, kit, inst, groove, speed, dust, space, tone, mode, bloom, rep, fade, erode, ch, sync_int, tempo;
    int8_t oct;
    uint8_t pad[3];
} set;

static void set_defaults(void)
{
    set.ver = SET_VER; set.kit = 0; set.inst = KITS[0].inst; set.groove = KITS[0].groove; set.speed = SPEED_ONE;
    set.dust = 40; set.space = 56; set.tone = 64; set.mode = 0; set.bloom = 0; set.rep = 0; set.fade = 0; set.erode = 0;
    set.ch = 0; set.sync_int = 0; set.tempo = KITS[0].bpm; set.oct = 0;
}
static void set_check(void)
{
    if (set.kit >= N_KIT) set.kit = 0;
    if (set.inst >= N_INST) set.inst = 0;
    if (set.groove >= N_GROOVE) set.groove = 0;
    if (set.speed >= N_SPEED) set.speed = SPEED_ONE;
    if (set.dust > 127u) set.dust = 40;
    if (set.space > 127u) set.space = 56;
    if (set.tone > 127u) set.tone = 64;
    if (set.mode > 2u) set.mode = 0;
    set.bloom &= 1u; set.rep &= 1u; set.fade &= 3u; set.sync_int &= 1u;
    if (set.erode > 4u) set.erode = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = KITS[set.kit].bpm;
    if (set.oct < -2 || set.oct > 2) set.oct = 0;
}
static void set_apply(void)
{
    g_kit = set.kit; g_inst = set.inst; g_groove = set.groove; g_speed = set.speed; g_dust = set.dust;
    g_space = set.space; g_tone = set.tone; g_mode = set.mode; g_bloom = set.bloom; g_rep = set.rep; g_fade = set.fade;
    g_erode = set.erode; g_oct = set.oct;
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
}

#include "lt_face.h"

/* =====================================================================================================================
 * Words on the screen
 * ===================================================================================================================== */
static void cv_darken(int32_t y0, int32_t y1)   /* screen rows, clipped to the strip */
{
    int32_t y, x;
    for (y = y0; y < y1; y++) {
        int32_t r = y + cv_oy;
        if (r < 0 || r >= (int32_t)cv_h) continue;
        for (x = 0; x < 240; x++) cv_px[r * 240 + x] = swap16(half565(half565(swap16(cv_px[r * 240 + x]))));
    }
}
static void text_sh(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    if (y + cv_oy > (int32_t)cv_h || y + (int32_t)f->h + 2 + cv_oy < 0) return;   /* (not in this strip) */
    cv_text(x + 1, y + 1, f, s, C_BLACK);
    cv_text(x + 2, y + 2, f, s, C_BLACK);
    cv_text(x, y, f, s, c);
}
static void text_c(int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { text_sh((240 - text_w(f, s)) / 2, y, f, s, c); }
static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}

static char pop_a[24], pop_b[24];
static int32_t pop_val = -1;
static uint32_t pop_t, pop_on, title_t, title_on = 1;
static void popup(const char *a, const char *b, int32_t val)
{
    put(pop_a, a);
    put(pop_b, b ? b : "");
    pop_val = val;
    pop_t = fm1_ms;
    pop_on = 1;
}

static const char *const MODE_NAME[3] = {"PADS", "PLAY", "CHOP"};
static const char *const REP_NAME[3] = {"REPEAT", "ARPEGGIO", "MANGLE"};
static const char *const WIN_NAME[5] = {"WHOLE", "1/2", "1/4", "1/8", "1/16"};
static const char *const HELP1[] = {
    "SEL   PADS / PLAY / CHOP", "REC   LOOP, OVERDUB", "      (HOLD: WIPE THE TAPE)", "FX REVERSE   SAVE PRINT",
    "LFO FREEZE   HOME MUTE", "ARP REPEAT   ENV BLOOM", "PLAY BEAT   SEQ WANDER", "PRESETS KIT", "ALGORITHM INSTRUMENT",
    "SELECT GROOVE", "K1 SPEED   K2 DUST", "K3 SPACE   K4 TONE"};
static const char *const HELP2[] = {
    "CHOP MODE", "F3..G#4  16 SLICES", "A4 1/4  A#4 1/8 REPEAT", "B4 1/16  C5 1/32", "C#5 REVERSE  D5 HALF",
    "D#5 DOUBLE  E5 STOP", "F5 GATE  F#5 CRUSH", "G5 FREEZE   ARP MANGLE", "PRESETS  WINDOW PLACE", "SELECT   WINDOW SIZE",
    "ALGORITHM  ERODE", "EDIT  BACK"};

static void hud(uint32_t page, uint32_t run)
{
    char s[40], *p;
    uint16_t acc = fpal[5], wh = RGB(240, 240, 240);
    if (page == 1u || page == 2u) {
        const char *const *h = page == 1u ? HELP1 : HELP2;
        uint32_t i;
        cv_darken(0, 240);
        text_c(2, &FONT_S, page == 1u ? "HOW TO PLAY" : "THE TAPE IN YOUR HANDS", acc);
        for (i = 0; i < 12u; i++) text_sh(8, 21 + (int32_t)i * 18, &FONT_S, h[i], RGB(225, 225, 225));
        return;
    }
    if (page == 3u) {
        cv_darken(0, 240);
        text_c(8, &FONT_S, "SETTINGS", acc);
        p = put(s, "K1 MIDI CH  ");
        if (set.ch) put_u(p, set.ch); else put(p, "OMNI");
        text_sh(16, 44, &FONT_S, s, wh);
        text_sh(16, 68, &FONT_S, set.sync_int ? "K2 SYNC  INTERNAL" : "K2 SYNC  AUTO", wh);
        p = put(s, "K3 TEMPO  ");
        put_u(p, (clock_bpm10() + 5u) / 10u);
        text_sh(16, 92, &FONT_S, s, wh);
        p = put(s, "K4 OVERDUB KEEPS ");
        put(p, FADE_NAME[set.fade & 3u]);
        text_sh(16, 116, &FONT_S, s, wh);
        text_sh(16, 140, &FONT_S, "REC  TAP THE TEMPO", wh);
        text_sh(16, 164, &FONT_S, "GLO  BACK", RGB(160, 160, 160));
        p = put(s, "LUCID TAPE  v");
        put(p, APP_VER);
        text_c(214, &FONT_S, s, RGB(150, 150, 150));
        return;
    }
    text_sh(6, 3, &FONT_S, KITS[set.kit].name, wh);
    {                                           /* top right: the tempo and what is on */
        int32_t x = 234;
        p = put_u(s, (clock_bpm10() + 5u) / 10u);
        x -= text_w(&FONT_S, s);
        text_sh(x, 3, &FONT_S, s, run ? acc : RGB(200, 200, 200));
        x -= 8;
        if (t_state == T_REC || t_state == T_ARMED || t_dub) {
            int32_t k;
            uint16_t red = (t_state == T_ARMED && (frame_n & 4u)) ? RGB(90, 20, 20) : RGB(235, 40, 40);
            for (k = -4; k <= 4; k++) { int32_t w = half_w(4, 4, k); cv_rect(x - 9 - w, 11 + k, 2 * w + 1, 1, red); }
            x -= 14;
        }
        if (g_wander) { x -= text_w(&FONT_S, "W"); text_sh(x, 3, &FONT_S, "W", acc); x -= 6; }
        if (g_bloom) { x -= text_w(&FONT_S, "B"); text_sh(x, 3, &FONT_S, "B", acc); x -= 6; }
        if (g_freeze) { x -= text_w(&FONT_S, "*"); text_sh(x, 3, &FONT_S, "*", RGB(180, 220, 255)); }
    }
    if (title_on) {
        if (fm1_ms - title_t > 2600u) title_on = 0;
        else {
            p = put(s, "KEY OF ");
            p = put(p, NOTE_NAME[KITS[set.kit].root]);
            p = put(p, "   ");
            p = put_u(p, clk_tempo);
            put(p, " BPM");
            text_c(96, &FONT_L, frame_n < 60u ? APP_NAME : KITS[set.kit].name, C_WHITE);
            text_c(134, &FONT_S, frame_n < 60u ? "EDIT: HOW TO PLAY" : s, RGB(235, 235, 235));
        }
    }
    cv_darken(214, 240);
    if (pop_on && fm1_ms - pop_t > 1800u) pop_on = 0;
    if (pop_on) {
        p = put(s, pop_a);
        if (pop_b[0]) { p = put(p, "  "); put(p, pop_b); }
        if (pop_val >= 0) {
            int32_t k, w = text_w(&FONT_S, s);
            text_sh(8, 219, &FONT_S, s, wh);
            for (k = 0; k < 10; k++) cv_rect(18 + w + k * 10, 223, 7, 10, k * 127 < pop_val * 10 + 6 ? acc : RGB(70, 70, 70));
        } else text_c(219, &FONT_S, s, wh);
    } else {                                    /* the mode, and what it plays */
        p = put(s, MODE_NAME[set.mode]);
        p = put(p, "  ");
        if (set.mode == 2u) { p = put(p, "WIN "); p = put(p, WIN_NAME[g_win_div % 5u]); if (set.erode) { p = put(p, " "); put(p, ERODE_NAME[set.erode]); } }
        else { p = put(p, INST[set.inst].name); p = put(p, " "); put(p, set.groove == G_OFF ? "" : GROOVE_NAME[set.groove]); }
        text_c(219, &FONT_S, s, RGB(215, 215, 215));
    }
}

/* =====================================================================================================================
 * SAVE: PRINT. The speed and the direction go into the tape itself (the interrupt lets go of it meanwhile)
 * ===================================================================================================================== */
static void tape_print(void)
{
    uint32_t sp = SPEEDS[set.speed], len = t_len, nl, pos, t0, j;
    if (t_state != T_PLAY) { popup("PRINT", "NO LOOP YET", -1); return; }
    if (sp == 4096u && !g_rev) { popup("PRINT", "NOTHING TO BAKE", -1); return; }
    nl = (len << 12) / sp;                      /* (200000 << 12 fits in 32 bits: no 64-bit division on the chip) */
#ifdef DINGHY_HOST
    printf("%6u ms  print: speed %u (%u), rev %u, len %u -> %u\n", fm1_ms, set.speed, sp, g_rev, len, nl);
#endif
    if (nl > TAPE_MAX) { popup("TOO LONG", "TO SLOW DOWN", -1); return; }
    if (nl < 512u) { popup("TOO SHORT", "TO SPEED UP", -1); return; }
    print_req = 1;
    RING_PUBLISH();
    t0 = fm1_ms;
    while (!print_ack && fm1_ms - t0 < 300u) platform_poll();
    if (!print_ack) { print_req = 0; popup("PRINT", "TRY AGAIN", -1); return; }
    RING_PUBLISH();
    pos = (uint32_t)tp >> 12;
    if (g_rev) {                                /* backwards for good */
        uint32_t a = 0, b = len - 1u;
        while (a < b) { uint8_t t = tape[a]; tape[a] = tape[b]; tape[b] = t; a++; b--; }
        pos = len - 1u - (pos < len ? pos : 0u);
    }
    if (sp != 4096u) {                          /* longer or shorter, in place: the side it never reads first */
        if (nl > len) {
            for (j = nl; j-- > 0u;) {
                uint32_t q = (uint32_t)(((uint64_t)j * sp)), i = q >> 12, i2 = i + 1u < len ? i + 1u : i;
                int32_t a = ULAW[tape[i]], b = ULAW[tape[i2]];
                tape[j] = ulaw_enc(a + (((b - a) * (int32_t)(q & 4095u)) >> 12));
            }
        } else {
            for (j = 0; j < nl; j++) {
                uint32_t q = (uint32_t)(((uint64_t)j * sp)), i = q >> 12, i2 = i + 1u < len ? i + 1u : i;
                int32_t a = ULAW[tape[i]], b = ULAW[tape[i2]];
                tape[j] = ulaw_enc(a + (((b - a) * (int32_t)(q & 4095u)) >> 12));
            }
        }
        pos = (pos << 12) / sp;
        if (pos >= nl) pos = 0;
        t_beats = (t_beats * 4096u + sp / 2u) / sp;
    }
    t_len = nl;
    tp = gh = (int32_t)(pos << 12);
    t_widx = pos;
    xf_n = 0; rg_len = 0; slip = 0; t_win_s = 0; t_win_l = 0;
    t_spd = 4096;
    set.speed = SPEED_ONE; g_speed = SPEED_ONE;
    g_rev = 0;
    RING_PUBLISH();
    print_req = 0;
    popup("PRINTED", "INTO THE TAPE", -1);
    vis_push(V_TAPE, T_PLAY, 0);
}

/* =====================================================================================================================
 * The main loop
 * ===================================================================================================================== */
static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

static void kit_set(uint32_t k, uint32_t defaults)
{
    set.kit = (uint8_t)(k % N_KIT);
    if (defaults) { set.inst = KITS[set.kit].inst; set.groove = KITS[set.kit].groove; set.tempo = KITS[set.kit].bpm; }
    set_apply();
    post(EV_KIT, 0, 0);
    title_t = fm1_ms;
    title_on = 1;
    face_new(1);
    last_act = fm1_ms;
}

static int32_t clamp127(int32_t v) { return v < 0 ? 0 : v > 127 ? 127 : v; }

static void keys_release_all(uint32_t mode, uint32_t held)  /* a mode change: what was held lets go */
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (held >> k & 1u) post(mode == 0u ? EV_PAD_OFF : mode == 1u ? EV_KEY_OFF : EV_CHOP_OFF, k, 0);
}

static void app_main(void)
{
    uint32_t prev = 0, k, t_change = 0, dirty = 0, page = 0, last_frame = 0, vis_r = 0, rec_t = 0, rec_held = 0;
    uint32_t tempo_seen = 0, flash_t[27] = {0}, mangle_t = 0;
    uint8_t held_note[27] = {0};
    set_defaults();
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) set_defaults();
    set_check();
    set.speed = SPEED_ONE;                      /* (the tape is empty at power-on: no point keeping its speed) */
    set_apply();
    kit_set(set.kit, 0);
    tempo_seen = t_tempo_seq;
    lcd_fill(0, 0, 240, 240, C_BLACK);

    for (;;) {
        uint32_t keys, down, up, rel, b, run, edges;
        int32_t e;
        if (mirror_poll()) last_frame = fm1_ms - 1000u;
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        clock_poll();
        run = clk_run;

        /* the keys */
        keys = fm1_in.notes;
        edges = fm1_input_note_edges();
        down = (keys & ~prev) | (edges & ~prev);
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {
            uint32_t tap = (down >> k & 1u) && !(keys >> k & 1u);   /* pressed and let go between two passes */
            if (down >> k & 1u) {
                last_act = fm1_ms;
                if (set.mode == 0u) {
                    post(EV_PAD_ON, k, 100);
                    held_note[k] = (uint8_t)(53u + k);
                    if (k < N_PAD) popup(KITS[set.kit].pad[k].name, 0, -1);
                } else if (set.mode == 1u) {
                    post(EV_KEY_ON, k, 100);
                    held_note[k] = (uint8_t)inst_pitch(k, set.oct);
                } else { post(EV_CHOP_ON, k, 0); vis_chop |= 1u << k; held_note[k] = (uint8_t)(53u + k); if (k < 16u) vis_slice = k; }
                midi_send(0x90u | midi_out_ch(), held_note[k], 100);
            }
            if ((up >> k & 1u) || tap) {
                post(set.mode == 0u ? EV_PAD_OFF : set.mode == 1u ? EV_KEY_OFF : EV_CHOP_OFF, k, 0);
                if (set.mode == 2u) vis_chop &= ~(1u << k);
                midi_send(0x80u | midi_out_ch(), held_note[k], 0);
            }
        }

        /* the buttons */
        b = fm1_input_edges(&rel);
        if (b & (1u << BTN_REC)) {
            if (page == 3u) { clock_tap(); set.tempo = (uint8_t)clk_tempo; dirty = 1; t_change = fm1_ms; }
            else {
                post(EV_REC, 0, 0); rec_t = fm1_ms; rec_held = 1; last_act = fm1_ms;
                popup(t_state == T_EMPTY ? (run ? "REC ON THE BEAT" : "RECORDING") : t_state == T_ARMED ? "REC" : t_state == T_REC ? "LOOP CLOSED" : t_dub ? "OVERDUB OFF" : "OVERDUB ON",
                      t_state == T_ARMED ? "CANCELLED" : 0, -1);
            }
        }
        if (rel & (1u << BTN_REC)) rec_held = 0;
        if (rec_held && fm1_ms - rec_t > 900u) { rec_held = 0; post(EV_CLEAR, 0, 0); popup("TAPE", "WIPED", -1); }
        if (b & (1u << BTN_PLAY)) {
            if (run) { clock_stop(); popup("BEAT", "OFF", -1); }
            else { clock_start(); popup("BEAT", GROOVE_NAME[set.groove], -1); }
        }
        if (b & (1u << BTN_SEQ)) {
            g_wander = !g_wander;
            if (g_wander && !run) clock_start();
            popup("WANDER", g_wander ? "ON" : "OFF", -1);
        }
        if (b & (1u << BTN_FX)) { g_rev = !g_rev; popup("TAPE", g_rev ? "BACKWARDS" : "FORWARDS", -1); }
        if (b & (1u << BTN_LFO)) { g_freeze = !g_freeze; popup("FREEZE", g_freeze ? "ON" : "OFF", -1); last_act = fm1_ms; }
        if (b & (1u << BTN_ARP)) { set.rep ^= 1u; g_rep = set.rep; popup(REP_NAME[set.mode], set.rep ? "ON" : "OFF", -1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_ENV)) { set.bloom ^= 1u; g_bloom = set.bloom; popup("BLOOM", set.bloom ? "ON" : "OFF", -1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_SEL)) {
            keys_release_all(set.mode, prev);
            vis_chop = 0;
            set.mode = (uint8_t)((set.mode + 1u) % 3u); g_mode = set.mode;
            prev = 0;                           /* (held keys start again in the new mode) */
            popup("KEYS", MODE_NAME[set.mode], -1); dirty = 1; t_change = fm1_ms;
        }
        if (b & (1u << BTN_OCT_DOWN) && set.oct > -2) { set.oct--; g_oct = set.oct; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && set.oct < 2) { set.oct++; g_oct = set.oct; dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP)) {
            char s[4];
            s[0] = set.oct < 0 ? '-' : '+'; s[1] = (char)('0' + (set.oct < 0 ? -set.oct : set.oct)); s[2] = 0;
            popup("OCTAVE", s, -1);
        }
        if (b & (1u << BTN_SAVE)) tape_print();
        if (b & (1u << BTN_HOME)) {
            if (page) page = 0;
            else { g_mute = !g_mute; popup("TAPE", g_mute ? "MUTED" : "BACK", -1); }
        }
        if (b & (1u << BTN_EDIT)) page = page == 1u ? 2u : page == 2u ? 0u : 1u;
        if (b & (1u << BTN_GLO)) page = page == 3u ? 0u : 3u;

        /* the encoders */
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            if (set.mode == 2u) { g_win_pos = (uint8_t)(((int32_t)g_win_pos + e) & 15); { char s[12]; put_u(s, g_win_pos + 1u); popup("WINDOW AT", s, -1); } }
            else { kit_set((uint32_t)(((int32_t)set.kit + e % (int32_t)N_KIT + (int32_t)N_KIT) % (int32_t)N_KIT), 1); dirty = 1; t_change = fm1_ms; }
        }
        if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
            if (set.mode == 2u) { int32_t d = (int32_t)g_win_div + e; g_win_div = (uint8_t)(d < 0 ? 0 : d > 4 ? 4 : d); popup("WINDOW", WIN_NAME[g_win_div], -1); }
            else { set.groove = (uint8_t)(((int32_t)set.groove + e % (int32_t)N_GROOVE + (int32_t)N_GROOVE) % (int32_t)N_GROOVE); g_groove = set.groove; popup("GROOVE", GROOVE_NAME[set.groove], -1); dirty = 1; t_change = fm1_ms; }
        }
        if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {
            if (set.mode == 2u) { int32_t d = (int32_t)set.erode + e; set.erode = (uint8_t)(d < 0 ? 0 : d > 4 ? 4 : d); g_erode = set.erode; popup("ERODE", ERODE_NAME[set.erode], -1); }
            else { set.inst = (uint8_t)(((int32_t)set.inst + e % (int32_t)N_INST + (int32_t)N_INST) % (int32_t)N_INST); g_inst = set.inst; popup("INSTRUMENT", INST[set.inst].name, -1); }
            dirty = 1; t_change = fm1_ms;
        }
        if (page == 3u) {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { int32_t c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); midi_ch = set.ch; dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { int32_t c = (int32_t)set.tempo + e; set.tempo = (uint8_t)(c < 40 ? 40 : c > 240 ? 240 : c); clk_tempo = set.tempo; dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { int32_t c = (int32_t)set.fade + e; set.fade = (uint8_t)(c < 0 ? 0 : c > 3 ? 3 : c); g_fade = set.fade; dirty = 1; t_change = fm1_ms; }
        } else {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) {
                int32_t c = (int32_t)set.speed + e;
                set.speed = (uint8_t)(c < 0 ? 0 : c >= (int32_t)N_SPEED ? (int32_t)N_SPEED - 1 : c); g_speed = set.speed;
                popup("SPEED", SPEED_NAME[set.speed], -1);
            }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.dust = (uint8_t)clamp127((int32_t)set.dust + e * 4); g_dust = set.dust; popup("DUST", 0, set.dust); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.space = (uint8_t)clamp127((int32_t)set.space + e * 4); g_space = set.space; popup("SPACE", 0, set.space); dirty = 1; t_change = fm1_ms; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) {
                int32_t c = (int32_t)set.tone + e * 4;
                if ((set.tone < 64u && c > 64) || (set.tone > 64u && c < 64)) c = 64;   /* (it stops in the middle: flat) */
                set.tone = (uint8_t)clamp127(c); g_tone = set.tone;
                popup(set.tone == 64u ? "TONE  FLAT" : set.tone < 64u ? "TONE  DARKER" : "TONE  THINNER", 0, set.tone);
                dirty = 1; t_change = fm1_ms;
            }
        }

        midi_poll(0);
        if (prog_req >= 0) { kit_set((uint32_t)prog_req % N_KIT, 1); prog_req = -1; dirty = 1; t_change = fm1_ms; }
        if (t_tempo_seq != tempo_seen) {        /* a free take set the tempo */
            tempo_seen = t_tempo_seq;
            clk_tempo = (t_tempo_val + 5u) / 10u;
            set.tempo = (uint8_t)clk_tempo;
            { char s[12]; put_u(s, clk_tempo); popup("LOOP CLOSED  TEMPO", s, -1); }
        }

        /* what the music did: the face hears it */
        while (vis_r != visq_w) {
            uint32_t ev = visq[vis_r % VISQ], kind = ev >> 16, a = ev >> 8 & 255u, v = ev & 255u;
            vis_r = visq_w - vis_r > VISQ ? visq_w - VISQ + 1u : vis_r + 1u;
            if (kind == V_TAPE) {
#ifdef DINGHY_HOST
                printf("%6u ms  tape event %u %u: state %u len %u (%u ms) dub %u beats %u spbeat %u\n", fm1_ms, a, v, t_state, t_len,
                       t_len * 10u / 221u, t_dub, t_beats, t_spbeat);
#endif
                if (a >= 10u && a < 26u) { vis_slice = a - 10u; vis_perm_seed = vr(); mangle_t = fm1_ms; }
                continue;
            }
            face_event(kind, a, v);
            if ((kind == V_PAD || kind == V_GROOVE) && a < 27u) flash_t[a] = fm1_ms;
        }

        /* the lights */
        {
            uint32_t sl = ui_slice, st = t_state;
            for (k = 0; k < 27u; k++) {
                uint32_t on = keys >> k & 1u;
                if (set.mode == 2u) {
                    if (k < 16u && st == T_PLAY && sl == k) on = 1;
                    fm1_led_key_glow(KEY_LED(k), st == T_PLAY && k < 16u);
                } else {
                    if (set.mode == 0u && fm1_ms - flash_t[k] < 110u) on = 1;
                    fm1_led_key_glow(KEY_LED(k), set.mode == 0u && k < 8u);
                }
                fm1_led_key(KEY_LED(k), (int)on);
            }
            {
                static uint32_t beat_seen, beat_t;
                if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
                fm1_led_key(BTN_PLAY, run && fm1_ms - beat_t > 90u);
            }
            fm1_led_key(BTN_REC, st == T_REC || t_dub || (st == T_ARMED && (fm1_ms & 256u)));
            fm1_led_key(BTN_SEQ, g_wander);
            fm1_led_key(BTN_FX, g_rev);
            fm1_led_key(BTN_LFO, g_freeze);
            fm1_led_key(BTN_ARP, set.rep);
            fm1_led_key(BTN_ENV, set.bloom);
            fm1_led_key(BTN_SEL, set.mode == 1u || (set.mode == 2u && (fm1_ms & 512u)));
            fm1_led_key(BTN_SAVE, st == T_PLAY && (set.speed != SPEED_ONE || g_rev));
            fm1_led_key(BTN_HOME, g_mute);
            fm1_led_key(BTN_OCT_DOWN, set.oct < 0);
            fm1_led_key(BTN_OCT_UP, set.oct > 0);
            fm1_led_key(BTN_EDIT, page == 1u || page == 2u);
            fm1_led_key(BTN_GLO, page == 3u);
        }

        /* the picture, ~20 frames a second, in four strips */
        if (fm1_ms - last_frame >= 50u) {
            uint32_t s, vc = vis_chop;
            last_frame = fm1_ms;
            idle_ok = 1;
            frame_n++;
            face_tick(run);
            render_world(set.kit, run);
            if (set.mode == 2u && set.rep && fm1_ms - mangle_t < 400u) vc |= 1u << 15;   /* MANGLE: the strips jump too */
            if (!(vc & 65535u)) vis_slice = 99;
            for (s = 0; s < 4u; s++) {
                uint32_t sv = vis_chop;
                vis_chop = vc;
                expand_strip(s, set.speed, g_rev, set.dust, set.space, set.tone);
                vis_chop = sv;
                hud(page, run);
                cv_oy = 0;
                cv_blit(0, s * 60u);
            }
            idle_ok = 0;
        }

        if (dirty && !run && fm1_ms - t_change > 2000u && (t_state == T_EMPTY || g_mute)) {   /* saved when silent */
            uint32_t v, quiet = 1;
            for (v = 0; v < NV; v++) if (vo[v].stage) quiet = 0;
            if (quiet) { set_check(); settings_save(&set, sizeof set); dirty = 0; }
        }
    }
}
