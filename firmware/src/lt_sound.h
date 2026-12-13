/* SPDX-License-Identifier: GPL-3.0-only */
/* LUCID TAPE: the sounds. Six engines, every sound made here from sines, noise and a plucked string: no samples.
 *
 *   DRUM   a sine that falls (or rises) in pitch, a second partial, filtered noise, a click
 *   MODAL  three sines with their own ratios and decays (bells, glass, tines, wood, cups), a strike
 *   PLUCK  a plucked string (Karplus-Strong): brightness, damping, a twang, a buzz, where it is picked
 *   NOISE  noise through a state-variable filter that glides, crackle, a slow or fast swell
 *   PART   particles: many little blips (rain, bubbles, chimes, birds, clocks, insects)
 *   PAD    held tones: sine and breath, saws, pulses, a triangle; vibrato, a scoop, a reversed swell
 *
 * Included by lucidtape.c, after the parameters and the queues. */
#pragma once

enum { E_DRUM, E_MODAL, E_PLUCK, E_NOISE, E_PART, E_PAD };

typedef struct {
    uint8_t eng, note, lvl;
    int8_t pan;                                 /* -64 .. 63 */
    uint16_t att, dec, sus, rel;                /* attack step, decay to sus, release (Q16 a chunk of 16 frames) */
    uint16_t p[8];                              /* the engine's own */
    const char *name;
} snd_t;

/* times, made for 16-frame chunks at 44.1 kHz: AT(ms) an attack, DK(ms) a decay to -60 dB */
#define AT(ms) ((uint16_t)((ms) ? 23778u / ((ms) + !(ms)) : 65535u))   /* (+ !(ms): no division by zero, even unused) */
#define DK(ms) ((uint16_t)(65536u - 164234u / (ms)))
#define RT(x100) ((uint16_t)((x100) * 4096u / 100u))     /* a frequency ratio, Q12 */
#define LV(pct) ((uint16_t)((pct) * 327u))                 /* a level, Q15 */
#define FH(hz) ((uint16_t)((hz) * 4669u / 1000u))         /* a state-variable filter's f for hz (low hz) */
#define HZC(mhz) ((uint16_t)((mhz) * 380u / 1000u))       /* an LFO's step per chunk (x 4096) for mhz millihertz */

#define DRUM(nm, n0, n1, glide, r2, a2, nz, nf, nd, clk, dec, lvl, pan) \
    {E_DRUM, n0, lvl, pan, 65535u, dec, 0, DK(40), {n1, glide, r2, a2, nz, nf, nd, clk}, nm}
#define MODAL(nm, n, r2, a2, d2, r3, a3, d3, strike, det, att, dec, lvl, pan) \
    {E_MODAL, n, lvl, pan, att, dec, 0, DK(300), {r2, a2, d2, r3, a3, d3, strike, det}, nm}
#define PLUCK(nm, n, bright, damp, gain, tw, twd, buzz, pick, dec, rel, lvl, pan) \
    {E_PLUCK, n, lvl, pan, 65535u, dec, 0, rel, {bright, damp, gain, tw, twd, buzz, pick, 0}, nm}
#define NOISE(nm, mode, f0, f1, glide, q, crk, lfo, lfod, att, dec, lvl, pan) \
    {E_NOISE, 60, lvl, pan, att, dec, 0, DK(120), {mode, f0, f1, glide, q, crk, lfo, lfod}, nm}
#define PART(nm, n, range, dens, densd, bdec, chirp, r2, period, flags, dec, lvl, pan) \
    {E_PART, n, lvl, pan, 65535u, dec, 0, DK(150), {range, dens, densd, bdec, chirp, r2, period, flags}, nm}
#define PAD(nm, n, wave, det, lp, breath, vib, flags, scoop, att, dec, sus, rel, lvl, pan) \
    {E_PAD, n, lvl, pan, att, dec, sus, rel, {wave, det, lp, breath, vib, flags, scoop, 0}, nm}

enum { PF_SCALE = 1, PF_ALT = 2, PF_TRILL = 4 };   /* PART flags */
enum { WF_BLOOM = 1 };                             /* PAD flags: swell, then cut (a reversed note) */

/* ---- the instruments (PLAY mode, and the right twelve keys in PADS mode). note: the octave above the kit's root */
enum { I_HARP, I_LUTE, I_NYLON, I_KALIMBA, I_MUSICBOX, I_GLASS, I_FELT, I_FLUTE, I_BLOOM, I_SUB, N_INST };
static const snd_t INST[N_INST] = {
    PLUCK("HARP", 12, 30000, 30500, 32700, 0, 0, 0, 40, DK(4000), DK(1500), 250, 0),
    PLUCK("LUTE", 12, 31500, 27000, 32640, 320, DK(90), 70, 72, DK(3000), DK(700), 124, 0),
    PLUCK("NYLON", 12, 17000, 22000, 32660, 60, DK(40), 0, 64, DK(3000), DK(500), 246, 0),
    MODAL("KALIMBA", 24, RT(593), LV(25), DK(80), RT(1300), LV(8), DK(30), LV(14), 0, AT(1), DK(1100), 130, 0),
    MODAL("MUSIC BOX", 24, RT(299), LV(30), DK(350), RT(540), LV(14), DK(120), LV(8), 0, AT(1), DK(1300), 124, 0),
    MODAL("GLASS", 24, RT(276), LV(20), DK(1600), RT(540), LV(9), DK(800), 0, 6, AT(20), DK(3800), 182, 0),
    MODAL("FELT KEYS", 12, RT(200), LV(35), DK(500), RT(300), LV(18), DK(250), LV(12), 0, AT(3), DK(2300), 119, 0),
    PAD("TAPE FLUTE", 24, 0, 0, 14000, 2600, 60, 0, 180, AT(70), DK(800), 52000, DK(300), 118, 0),
    PAD("BLOOM", 12, 1, 260, 6000, 0, 20, WF_BLOOM, 0, AT(450), DK(100), 65535u, DK(60), 255, 0),
    PAD("SUB", 0, 3, 0, 9000, 0, 0, 0, 0, AT(5), DK(1500), 30000, DK(200), 153, 0),
};

/* ---- the kits: a key, a tempo, a palette for the face, and fifteen sounds of their own:
 *   keys 0..7   drums: kick, low, snare, rim, hat, shaker, perc A, perc B (the groove plays these)
 *   keys 8..14  found sounds and textures
 *   keys 15..26 the instrument, in the kit's key */
#define N_PAD 15u
enum { M_IONIAN, M_DORIAN, M_LYDIAN, M_MIXO, M_AEOLIAN };
static const uint8_t MODES[5][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10}};
static const uint8_t GOOD[5] = {0x37, 0x5D, 0x37, 0x37, 0x5D};    /* the degrees a wandering melody leans on */
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
enum { G_DUSTY, G_TABLA, G_SHUFFLE, G_HEART, G_BROKEN, G_OFF, N_GROOVE };
static const char *const GROOVE_NAME[N_GROOVE] = {"DUSTY", "TABLA", "SHUFFLE", "HEARTBEAT", "BROKEN", "NO DRUMS"};

typedef struct {
    const char *name;
    uint8_t root, mode, bpm, inst, groove;
    uint8_t pal[8][3];                          /* paper, scrap, skin, ink, accent, accent 2, hair, cloth */
    snd_t pad[N_PAD];
} kit_t;

static const kit_t KITS[] = {
    {"PORCH", 2, M_IONIAN, 78, I_LUTE, G_DUSTY,
     {{238, 226, 200}, {214, 190, 150}, {232, 176, 140}, {58, 40, 40}, {200, 90, 60}, {40, 120, 130}, {110, 60, 110}, {220, 170, 50}},
     {DRUM("PORCH KICK", 50, 33, DK(35), 0, 0, LV(12), FH(1200), DK(20), LV(25), DK(260), 226, 0),
      DRUM("PILLOW TOM", 50, 43, DK(80), RT(150), LV(20), LV(10), FH(800), DK(40), LV(10), DK(350), 181, -20),
      DRUM("BRUSH SNARE", 57, 55, DK(20), RT(180), LV(30), LV(90), FH(3500), DK(180), LV(20), DK(90), 190, 6),
      DRUM("RIM CLICK", 84, 82, DK(10), RT(250), LV(50), LV(30), FH(4000), DK(15), LV(60), DK(40), 201, 10),
      NOISE("DUSTY HAT", 2, FH(5000), FH(5000), 0, 30000, 0, 0, 0, 65535u, DK(60), 144, 18),
      NOISE("SHAKER", 1, FH(4500), FH(4500), 0, 20000, 0, 0, 0, AT(12), DK(90), 151, -18),
      DRUM("TABLA NA", 76, 74, DK(30), RT(200), LV(45), LV(5), FH(3000), DK(20), LV(30), DK(500), 79, 22),
      PART("TAMBOURINE", 96, 8, 50000, DK(80), DK(25), 4096, RT(270), 0, 0, DK(200), 94, -25),
      PART("WINDCHIMES", 86, 10, 22000, DK(1500), DK(2500), 4096, RT(276), 0, PF_SCALE, DK(4000), 54, 0),
      PART("CRICKETS", 109, 1, 0, 0, DK(8), 4096, 0, 60, PF_ALT, DK(1800), 255, 30),
      NOISE("BREEZE", 1, FH(400), FH(1800), DK(1500), 9000, 0, HZC(300), LV(50), AT(400), DK(2500), 79, -10),
      NOISE("SCREEN DOOR", 1, FH(900), FH(600), DK(600), 3000, 3000, 0, 0, AT(5), DK(700), 170, 12),
      PART("RAINSTICK", 96, 14, 60000, DK(1800), DK(6), 4096, 0, 0, 0, DK(2200), 179, 10),
      PAD("BOTTLE", 62, 0, 0, 9000, 6000, 30, 0, 0, AT(60), DK(400), 40000, DK(250), 91, -6),
      PAD("SLOW SWELL", 57, 1, 200, 5000, 0, 20, WF_BLOOM, 0, AT(900), DK(100), 65535u, DK(60), 140, 6)}},
    {"KITCHEN", 9, M_DORIAN, 88, I_KALIMBA, G_BROKEN,
     {{215, 230, 220}, {190, 205, 195}, {235, 190, 160}, {50, 50, 55}, {215, 70, 55}, {40, 70, 160}, {50, 50, 55}, {235, 205, 60}},
     {DRUM("DOOR THUMP", 45, 30, DK(40), RT(271), LV(15), LV(35), FH(500), DK(60), LV(50), DK(220), 240, 0),
      DRUM("STOCKPOT", 55, 50, DK(60), RT(232), LV(50), LV(10), FH(2000), DK(30), LV(40), DK(500), 148, -15),
      DRUM("DRAWER SLAM", 60, 52, DK(25), RT(330), LV(30), LV(100), FH(2200), DK(120), LV(70), DK(60), 236, 4),
      MODAL("SPOON CLINK", 91, RT(276), LV(60), DK(200), RT(540), LV(30), DK(90), LV(30), 0, AT(0), DK(350), 73, 20),
      NOISE("GRATER", 2, FH(4500), FH(4500), 0, 25000, 20000, 0, 0, 65535u, DK(70), 52, 15),
      NOISE("RICE JAR", 1, FH(3000), FH(3000), 0, 16000, 0, HZC(12000), LV(60), AT(25), DK(150), 216, -15),
      MODAL("CUP TAP", 76, RT(253), LV(50), DK(150), RT(400), LV(25), DK(80), LV(25), 0, AT(0), DK(300), 97, 25),
      PART("BOTTLECAPS", 93, 10, 40000, DK(60), DK(15), 4096, RT(310), 0, 0, DK(150), 137, -25),
      NOISE("KETTLE", 1, FH(300), FH(3500), DK(5000), 4000, 0, HZC(6000), LV(20), AT(800), DK(4000), 50, 0),
      NOISE("TAPE PEEL", 2, FH(800), FH(3000), DK(500), 20000, 12000, 0, 0, AT(30), DK(700), 68, 10),
      PART("MICROWAVE", 95, 0, 0, 0, DK(90), 4096, RT(300), 300, 0, DK(700), 140, -8),
      PAD("FRIDGE HUM", 33, 1, 30, 1500, 1000, 0, 0, 0, AT(300), DK(300), 50000, DK(400), 121, 0),
      MODAL("WINE GLASS", 81, RT(266), LV(15), DK(2000), RT(510), LV(5), DK(1000), 0, 4, AT(250), DK(4500), 135, -10),
      PART("TIMER TICK", 100, 5, 0, 0, DK(10), 4096, 0, 1378, PF_ALT, DK(4000), 255, 18),
      NOISE("SIZZLE", 2, FH(2000), FH(2000), 0, 26000, 6000, HZC(500), LV(30), AT(200), DK(3000), 115, -18)}},
    {"TIDEPOOL", 4, M_LYDIAN, 70, I_HARP, G_HEART,
     {{205, 225, 228}, {175, 205, 210}, {225, 190, 170}, {25, 60, 120}, {240, 120, 100}, {40, 140, 120}, {25, 60, 120}, {215, 190, 140}},
     {DRUM("DEEP KICK", 45, 28, DK(50), 0, 0, LV(5), FH(400), DK(30), LV(15), DK(600), 173, 0),
      DRUM("WATER DRUM", 38, 50, DK(120), RT(160), LV(20), 0, FH(400), DK(30), LV(20), DK(300), 192, -12),
      DRUM("SHELL SNAP", 67, 64, DK(15), RT(290), LV(35), LV(80), FH(2800), DK(90), LV(50), DK(50), 255, 4),
      MODAL("PEBBLE", 88, RT(240), LV(40), DK(30), RT(530), LV(20), DK(20), LV(40), 0, AT(0), DK(45), 204, 15),
      NOISE("SPRAY", 2, FH(5500), FH(5500), 0, 30000, 0, 0, 0, 65535u, DK(45), 164, 20),
      NOISE("SHELL SHAKER", 1, FH(3800), FH(3800), 0, 15000, 0, HZC(18000), LV(40), AT(15), DK(110), 173, -20),
      DRUM("UDU", 52, 46, DK(90), RT(300), LV(15), LV(5), FH(600), DK(30), LV(10), DK(400), 90, 25),
      MODAL("CLAVE", 86, RT(250), LV(30), DK(40), 0, 0, DK(20), LV(30), 0, AT(0), DK(90), 110, -25),
      NOISE("OCEAN", 0, FH(900), FH(900), 0, 26000, 0, HZC(120), LV(90), AT(1500), DK(8000), 255, 0),
      PART("BUBBLES", 70, 14, 20000, DK(1500), DK(60), 4106, 0, 0, 0, DK(1800), 89, -8),
      PART("DROPLETS", 84, 12, 6000, DK(3000), DK(120), 4120, 0, 0, 0, DK(3500), 91, 15),
      PART("GULL", 88, 3, 0, 0, DK(200), 4072, 0, 700, PF_TRILL, DK(1500), 75, -30),
      PAD("WHALE", 45, 0, 0, 4000, 0, 120, 0, 600, AT(600), DK(2000), 40000, DK(800), 84, 0),
      MODAL("BUOY BELL", 69, RT(276), LV(40), DK(2500), RT(540), LV(20), DK(1200), LV(10), 3, AT(0), DK(6000), 87, 10),
      NOISE("UNDERTOW", 1, FH(200), FH(700), DK(3000), 5000, 0, HZC(200), LV(50), AT(700), DK(5000), 94, -6)}},
    {"ATTIC", 5, M_IONIAN, 84, I_MUSICBOX, G_SHUFFLE,
     {{225, 210, 180}, {200, 180, 145}, {230, 185, 150}, {130, 40, 50}, {50, 90, 60}, {40, 50, 90}, {120, 70, 40}, {190, 140, 60}},
     {DRUM("DUSTY KICK", 52, 34, DK(30), 0, 0, LV(20), FH(600), DK(40), LV(30), DK(200), 252, 0),
      DRUM("SUITCASE", 48, 40, DK(50), 0, 0, LV(50), FH(400), DK(100), LV(40), DK(150), 255, -15),
      DRUM("OLD SNARE", 58, 55, DK(20), RT(170), LV(25), LV(80), FH(1800), DK(140), LV(30), DK(80), 205, 4),
      MODAL("FLOORBOARD", 64, RT(260), LV(30), DK(60), RT(470), LV(15), DK(30), LV(50), 0, AT(0), DK(120), 123, 12),
      NOISE("VINYL HAT", 2, FH(4800), FH(4800), 0, 28000, 0, 0, 0, 65535u, DK(50), 169, 18),
      NOISE("BRUSH SWIRL", 1, FH(2500), FH(2500), 0, 18000, 0, HZC(3000), LV(50), AT(120), DK(400), 193, -18),
      DRUM("TOY DRUM", 72, 67, DK(30), RT(160), LV(30), LV(20), FH(2500), DK(40), LV(30), DK(180), 122, 25),
      MODAL("BICYCLE BELL", 93, RT(147), LV(60), DK(800), RT(271), LV(30), DK(400), LV(20), 10, AT(0), DK(1200), 62, -25),
      PART("CLOCK", 96, 5, 0, 0, DK(8), 4096, 0, 1378, PF_ALT, DK(6000), 255, 10),
      NOISE("VINYL", 0, FH(3000), FH(3000), 0, 30000, 600, 0, 0, AT(50), DK(5000), 171, 0),
      PART("WIND-UP", 103, 2, 0, 0, DK(6), 4096, 0, 90, 0, DK(900), 255, 12),
      NOISE("CREAKY STAIR", 1, FH(700), FH(450), DK(900), 2500, 2500, 0, 0, AT(10), DK(900), 163, -12),
      NOISE("OLD RADIO", 1, FH(1500), FH(1500), 0, 8000, 0, HZC(7000), LV(70), AT(50), DK(2500), 188, 8),
      PAD("MUSICAL SAW", 77, 0, 0, 20000, 0, 140, 0, 300, AT(350), DK(1500), 50000, DK(500), 84, 0),
      NOISE("MOTH", 2, FH(3000), FH(3000), 0, 24000, 4000, HZC(22000), LV(80), AT(80), DK(1200), 171, 30)}},
    {"ORCHARD", 7, M_MIXO, 92, I_NYLON, G_TABLA,
     {{222, 232, 200}, {200, 215, 170}, {238, 195, 160}, {40, 60, 40}, {200, 50, 50}, {90, 150, 210}, {90, 60, 30}, {230, 170, 40}},
     {DRUM("ROUND KICK", 54, 35, DK(35), 0, 0, LV(8), FH(500), DK(20), LV(20), DK(280), 219, 0),
      DRUM("BAYAN GE", 38, 45, DK(200), RT(200), LV(30), 0, FH(400), DK(20), LV(20), DK(500), 160, -15),
      DRUM("CRISP SNARE", 62, 58, DK(20), RT(190), LV(30), LV(90), FH(4000), DK(110), LV(40), DK(70), 217, 4),
      MODAL("WOODBLOCK", 84, RT(269), LV(35), DK(30), RT(450), LV(10), DK(15), LV(30), 0, AT(0), DK(70), 164, 15),
      NOISE("LEAF HAT", 2, FH(5000), FH(5000), 0, 26000, 0, 0, 0, 65535u, DK(55), 153, 20),
      NOISE("SEED SHAKER", 1, FH(3200), FH(3200), 0, 15000, 0, HZC(14000), LV(40), AT(20), DK(130), 175, -20),
      DRUM("TABLA TIN", 79, 79, DK(10), RT(200), LV(50), LV(4), FH(3000), DK(20), LV(35), DK(700), 72, 25),
      PART("ANKLE BELLS", 98, 6, 45000, DK(50), DK(40), 4096, RT(260), 0, 0, DK(180), 89, -25),
      PART("SONGBIRD", 93, 8, 0, 0, DK(70), 4160, 0, 260, PF_TRILL, DK(1400), 118, 30),
      PAD("BEES", 46, 1, 400, 3000, 0, 200, 0, 0, AT(300), DK(500), 40000, DK(500), 187, -10),
      PART("RAINSTICK", 98, 12, 55000, DK(1500), DK(5), 4096, 0, 0, 0, DK(2000), 208, 10),
      NOISE("LEAVES", 1, FH(2500), FH(2500), 0, 12000, 9000, HZC(800), LV(60), AT(150), DK(1800), 110, -12),
      NOISE("WIND", 0, FH(300), FH(1200), DK(2000), 12000, 0, HZC(250), LV(60), AT(800), DK(4000), 123, 0),
      PART("CUCKOO", 79, 4, 0, 0, DK(250), 4096, RT(200), 800, PF_ALT, DK(900), 72, 20),
      PART("BROOK", 72, 12, 40000, DK(4000), DK(40), 4110, 0, 0, 0, DK(3500), 74, -6)}},
    {"NIGHTSWIM", 1, M_AEOLIAN, 64, I_GLASS, G_DUSTY,
     {{28, 30, 48}, {48, 44, 78}, {150, 160, 210}, {230, 225, 200}, {150, 110, 210}, {80, 200, 200}, {230, 120, 160}, {60, 70, 120}},
     {DRUM("SUB BOOM", 45, 25, DK(60), 0, 0, 0, FH(400), DK(20), LV(10), DK(900), 156, 0),
      DRUM("DEEP TOM", 47, 37, DK(100), RT(150), LV(20), 0, FH(400), DK(20), LV(10), DK(500), 162, -15),
      DRUM("SNAP", 64, 60, DK(15), 0, 0, LV(100), FH(2500), DK(70), LV(60), DK(40), 255, 4),
      MODAL("GLASS RIM", 96, RT(276), LV(50), DK(60), 0, 0, DK(20), LV(40), 0, AT(0), DK(80), 147, 15),
      NOISE("NIGHT HAT", 2, FH(5200), FH(5200), 0, 30000, 0, 0, 0, 65535u, DK(40), 174, 20),
      NOISE("NIGHT SHAKER", 1, FH(4000), FH(4000), 0, 18000, 0, 0, 0, AT(15), DK(100), 144, -20),
      MODAL("METAL TING", 98, RT(253), LV(40), DK(400), RT(593), LV(30), DK(250), LV(20), 8, AT(0), DK(700), 77, 25),
      NOISE("SWOOSH", 2, FH(1000), FH(5000), DK(800), 20000, 0, 0, 0, AT(700), DK(40), 34, -25),
      PART("STARS", 97, 14, 9000, DK(5000), DK(1500), 4096, 0, 0, PF_SCALE, DK(6000), 52, 0),
      MODAL("SONAR", 73, 0, 0, DK(20), 0, 0, DK(20), 0, 3, AT(2), DK(3000), 90, -10),
      NOISE("NIGHT WIND", 1, FH(500), FH(1500), DK(3000), 6000, 0, HZC(150), LV(70), AT(900), DK(5000), 74, 0),
      NOISE("STATIC", 1, FH(2000), FH(2000), 0, 14000, 8000, HZC(4000), LV(50), AT(30), DK(1500), 170, 12),
      PAD("DRONE", 37, 1, 250, 2500, 0, 10, 0, 0, AT(1200), DK(500), 60000, DK(1500), 199, 0),
      PART("SATELLITE", 100, 0, 0, 0, DK(60), 4150, 0, 520, 0, DK(2500), 137, 25),
      PAD("SHIMMER", 80, 0, 0, 25000, 1500, 50, WF_BLOOM, 0, AT(800), DK(100), 65535u, DK(80), 87, -4)}},
};
#define N_KIT (sizeof KITS / sizeof KITS[0])

/* =====================================================================================================================
 * Voices
 * ===================================================================================================================== */
static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (Dinghy's parabola) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}
static const uint32_t INC_C9[12] = {            /* MIDI 120..131; lower octaves shift right */
    815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};
static uint32_t note_inc(uint32_t n) { if (n > 127u) n = 127u; return INC_C9[n % 12u] >> (10u - n / 12u); }
static uint32_t ratio(uint32_t inc, uint32_t r)  /* inc x r (Q12); 0 when it would pass the Nyquist */
{
    uint64_t v = ((uint64_t)inc * r) >> 12;
    return v >= 2147483647u ? 0u : (uint32_t)v;
}

static uint32_t a_rng = 0x2545F491u;            /* the ISR's dice */
static uint32_t rnd(void) { a_rng ^= a_rng << 13; a_rng ^= a_rng >> 17; a_rng ^= a_rng << 5; return a_rng; }
static int16_t sat16(int32_t x) { return (int16_t)(x > 32767 ? 32767 : x < -32767 ? -32767 : x); }

typedef struct {
    const snd_t *s;
    uint8_t stage, src, key, bus, eng, flags, note;
    int8_t pan;
    uint16_t delay, att, dec, sus, rel, w;
    uint32_t env, age, gain;
    int32_t amp, gl, gr;
    uint32_t ph0, ph1, ph2, ph3, inc0, inc1, inc2, inc3, base;
    uint32_t e1, e2, e3, rng, t, cnt;
    int32_t z1, z2, z3, z4;
    uint32_t L;                                 /* PLUCK: the string's length, Q8 samples */
    uint32_t bph[4], bph2[4], binc[4], benv[4]; /* PART: the blips */
} voice_t;
enum { SRC_PAD, SRC_KEY, SRC_MIDI, SRC_AUTO, SRC_GROOVE, SRC_ARP };
enum { VF_BLOOM = 1 };
#define NV 16u
#define NKS 8u                                  /* voices 0..7 can be strings */
static voice_t vo[NV];
static int16_t ks_mem[NKS][1024];
static uint32_t v_age;
static int32_t wdev;                            /* the tape's wobble now (DUST): Q16 - 1, about +-600 */

static uint32_t wob(uint32_t inc) { return inc + (uint32_t)((((int32_t)(inc >> 8)) * wdev) >> 8); }

static uint32_t env_next(voice_t *v)
{
    uint32_t e = v->env;
    switch (v->stage) {
    case 1:
        e += v->att;
        if (e >= 65535u) {
            e = 65535u;
            if (v->flags & VF_BLOOM) { v->stage = 3; v->rel = DK(45); }   /* a reversed note ends at its peak */
            else v->stage = 2;
        }
        break;
    case 2: e = e > v->sus ? v->sus + (((e - v->sus) * v->dec) >> 16) : v->sus; break;
    case 3: e = (e * v->rel) >> 16; break;
    default: e = 0; break;
    }
    if (v->stage >= 2u && e < 24u && (v->stage == 3u || !v->sus)) { e = 0; v->stage = 0; }
    v->env = e;
    return e;
}

/* ---- the engines: 16 frames into t[] (raw, about +-32767) */
static void eng_drum(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    uint32_t i, inc, inc2;
    int32_t d10, g2 = p[3], gn, f = p[5], low = v->z1, band = v->z2, clk = v->t ? 0 : p[7];
    v->e2 = (v->e2 * p[1]) >> 16;
    d10 = (int32_t)(v->inc0 >> 10) - (int32_t)(v->inc1 >> 10);     /* start - end */
    inc = wob(v->inc1 + (uint32_t)(d10 * (int32_t)(v->e2 >> 6)));
    inc2 = p[2] ? ratio(inc, p[2]) : 0u;
    v->e3 = (v->e3 * p[6]) >> 16;
    gn = (int32_t)((v->e3 * p[4]) >> 16);
    for (i = 0; i < 16u; i++) {
        int32_t s;
        v->ph0 += inc;
        s = sine(v->ph0);
        if (inc2) { v->ph1 += inc2; s += (sine(v->ph1) * g2) >> 15; }
        if (gn) {
            int32_t n, high;
            v->rng = v->rng * 1664525u + 1013904223u;
            n = (int32_t)v->rng >> 17;
            low += (f * band) >> 15;
            high = n - low - ((band * 20000) >> 15);
            if (high > 60000) high = 60000;
            if (high < -60000) high = -60000;
            band += (f * high) >> 15;
            if (band > 50000) band = 50000;
            if (band < -50000) band = -50000;
            if (low > 50000) low = 50000;
            if (low < -50000) low = -50000;
            s += (band * gn) >> 15;
        }
        if (clk) { v->rng = v->rng * 1664525u + 1013904223u; s += ((((int32_t)v->rng >> 16) * clk) >> 15) * (int32_t)(16u - i) >> 4; }
        t[i] = s;
    }
    v->z1 = low; v->z2 = band;
    v->t++;
}

static void eng_modal(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    uint32_t i, inc0 = wob(v->inc0), inc1 = v->inc1 ? wob(v->inc1) : 0u, inc2 = v->inc2 ? wob(v->inc2) : 0u;
    uint32_t inc3 = v->inc3 ? wob(v->inc3) : 0u;
    int32_t g2, g3, gs;
    v->e2 = (v->e2 * p[2]) >> 16;
    v->e3 = (v->e3 * p[5]) >> 16;
    v->e1 = (v->e1 * DK(5)) >> 16;
    g2 = (int32_t)((v->e2 * p[1]) >> 16);
    g3 = (int32_t)((v->e3 * p[4]) >> 16);
    gs = (int32_t)((v->e1 * p[6]) >> 16);
    for (i = 0; i < 16u; i++) {
        int32_t s;
        v->ph0 += inc0;
        s = sine(v->ph0);
        if (inc3) { v->ph3 += inc3; s = (s + sine(v->ph3)) >> 1; }
        if (g2 && inc1) { v->ph1 += inc1; s += (sine(v->ph1) * g2) >> 15; }
        if (g3 && inc2) { v->ph2 += inc2; s += (sine(v->ph2) * g3) >> 15; }
        if (gs) { v->rng = v->rng * 1664525u + 1013904223u; s += (((int32_t)v->rng >> 16) * gs) >> 15; }
        t[i] = s;
    }
}

static void eng_pluck(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    int16_t *b = ks_mem[v - vo];
    uint32_t i, w = v->w, Lc = v->L;
    int32_t lp = v->z1, damp = p[1], gain = p[2], buzz = p[5];
    if (p[3]) {                                 /* the twang: starts sharp, settles */
        uint32_t d;
        v->e2 = (v->e2 * p[4]) >> 16;
        d = (p[3] * (v->e2 >> 8)) >> 8;
        Lc -= (Lc >> 12) * d;
    }
    Lc = (uint32_t)((int32_t)Lc - ((((int32_t)(Lc >> 8)) * wdev) >> 8));
    if (Lc > (1020u << 8)) Lc = 1020u << 8;
    if (Lc < (4u << 8)) Lc = 4u << 8;
    for (i = 0; i < 16u; i++) {
        uint32_t rp = (w << 8) - Lc, i0 = (rp >> 8) & 1023u, fr = rp & 255u;
        int32_t a = b[i0], c = b[(i0 + 1u) & 1023u], y = a + (((c - a) * (int32_t)fr) >> 8);
        lp += ((y - lp) * damp) >> 15;
        y = (lp * gain) >> 15;
        if (buzz) { int32_t ay = y < 0 ? -y : y; y += ((((ay * y) >> 15)) * buzz) >> 9; }
        b[w] = sat16(y);
        w = (w + 1u) & 1023u;
        t[i] = y;
    }
    v->w = (uint16_t)w;
    v->z1 = lp;
}

static void eng_noise(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    uint32_t i, mode = p[0], crk = p[5], mk = p[1] < FH(700) ? 2u : p[1] < FH(2000) ? 1u : 0u;   /* (low filters let little through) */
    int32_t f, q = p[4], low = v->z1, band = v->z2, g = 32767;
    v->z3 = (int32_t)p[2] + ((((int32_t)v->z3 - (int32_t)p[2]) * (int32_t)(p[3] >> 1)) >> 15);   /* the glide */
    f = v->z3;
    if (p[7]) { v->ph1 += (uint32_t)p[6] << 12; g = 32767 - ((((sine(v->ph1) + 32767) >> 1) * (int32_t)p[7]) >> 15); }
    for (i = 0; i < 16u; i++) {
        int32_t n, high, o;
        v->rng = v->rng * 1664525u + 1013904223u;
        if (crk) n = (v->rng >> 16) < crk ? ((int32_t)(v->rng << 16) >> 15) : 0;
        else n = (int32_t)v->rng >> 18;
        n *= 1 << mk;
        low += (f * band) >> 15;
        high = n - low - ((band * q) >> 15);
        if (high > 60000) high = 60000;
        if (high < -60000) high = -60000;
        band += (f * high) >> 15;
        if (band > 40000) band = 40000;
        if (band < -40000) band = -40000;
        if (low > 40000) low = 40000;
        if (low < -40000) low = -40000;
        o = mode == 0u ? low : mode == 1u ? band : high;
        t[i] = ((o * g) >> 15) * 2;
    }
    v->z1 = low; v->z2 = band;
}

static uint32_t kit_note(uint32_t kit, uint32_t base, uint32_t deg)     /* a degree of the kit's scale above base */
{
    const kit_t *k = &KITS[kit % N_KIT];
    return base + 12u * (deg / 7u) + MODES[k->mode][deg % 7u];
}

static void part_spawn(voice_t *v)
{
    const uint16_t *p = v->s->p;
    uint32_t k, best = 0, n = v->note;
    for (k = 1; k < 4u; k++) if (v->benv[k] < v->benv[best]) best = k;
    if (p[7] & PF_ALT) { v->t ^= 1u; n = v->t ? n : n - p[0]; }
    else if (p[7] & PF_SCALE) n = kit_note(v->cnt >> 16, n, rnd() % (p[0] + 1u));
    else if (p[0]) n += rnd() % (p[0] + 1u);
    v->binc[best] = note_inc(n);
    v->binc[best] += (uint32_t)((((int32_t)(v->binc[best] >> 8)) * ((int32_t)(rnd() & 31u) - 16)) >> 6);
    v->benv[best] = 36000u + (rnd() & 16383u);
    v->bph[best] = 0;
    v->bph2[best] = 0;
}

static void eng_part(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    uint32_t i, k, period = p[6];
    int32_t g[4];
    uint32_t inc[4], inc2[4];
    if (period) { if ((v->cnt & 65535u) == 0u) { part_spawn(v); v->cnt += period; } v->cnt--; }
    else {
        if ((rnd() >> 16) < (v->e2 >> 0) && v->e2) part_spawn(v);
        v->e2 = (v->e2 * p[2]) >> 16;
    }
    if (p[7] & PF_TRILL) v->ph1 += 50000000u;
    for (k = 0; k < 4u; k++) {
        v->benv[k] = (v->benv[k] * p[3]) >> 16;
        if (p[4] != 4096u && v->benv[k]) {
            uint32_t ni = ratio(v->binc[k], p[4]);
            v->binc[k] = ni > 600000000u || !ni ? v->binc[k] : ni;
        }
        g[k] = (int32_t)(v->benv[k] >> 1);
        inc[k] = wob(v->binc[k]);
        if (p[7] & PF_TRILL) inc[k] += (uint32_t)((((int32_t)(inc[k] >> 8)) * (sine(v->ph1) >> 4)) >> 9);
        inc2[k] = p[5] ? ratio(inc[k], p[5]) : 0u;
    }
    for (i = 0; i < 16u; i++) {
        int32_t s = 0;
        for (k = 0; k < 4u; k++) {
            if (!g[k]) continue;
            v->bph[k] += inc[k];
            s += (sine(v->bph[k]) * g[k]) >> 15;
            if (inc2[k]) { v->bph2[k] += inc2[k]; s += (sine(v->bph2[k]) * g[k]) >> 17; }
        }
        t[i] = s;
    }
}

static void eng_pad(voice_t *v, int32_t *t)
{
    const uint16_t *p = v->s->p;
    uint32_t i, wave = p[0], inc, inc2;
    int32_t lp = v->z1, k = p[2], br = p[3], m;
    v->ph2 += 8572000u;                         /* vibrato, 5.5 Hz */
    m = (sine(v->ph2) * (int32_t)p[4]) >> 15;
    inc = v->base + (uint32_t)((((int32_t)(v->base >> 8)) * m) >> 8);
    if (p[6]) {                                 /* the scoop: from below */
        v->e3 = (v->e3 * DK(160)) >> 16;
        inc -= (v->base >> 12) * ((p[6] * (v->e3 >> 8)) >> 8);
    }
    inc = wob(inc);
    inc2 = inc + (inc >> 16) * p[1];
    for (i = 0; i < 16u; i++) {
        int32_t s;
        v->ph0 += inc;
        switch (wave) {
        case 0: s = sine(v->ph0) + ((sine(v->ph0 << 1) * 9000) >> 15); break;
        case 1: v->ph1 += inc2; s = (((int32_t)(v->ph0 >> 16) - 32768) + ((int32_t)(v->ph1 >> 16) - 32768)) >> 1; break;
        case 2: v->ph1 += inc2; s = (v->ph0 < 2147483648u ? 14000 : -14000) + (v->ph1 < 1288490189u ? 12000 : -6000); break;
        default: { uint32_t q = v->ph0 >> 16; s = (int32_t)(q < 32768u ? q : 65535u - q) * 2 - 32767; break; }
        }
        if (br) { v->rng = v->rng * 1664525u + 1013904223u; s += (((int32_t)v->rng >> 16) * br) >> 15; }
        lp += ((s - lp) * k) >> 15;
        t[i] = lp;
    }
    v->z1 = lp;
}

/* ---- starting a voice */
static voice_t *pick(uint32_t strings)
{
    uint32_t i, n = strings ? NKS : NV, best = 0xFFFFFFFFu, pk = 0;
    for (i = 0; i < n; i++) {
        const voice_t *v = &vo[i];
        uint32_t score = !v->stage ? 0u : v->stage == 3u ? 1u + (v->env >> 4) : 4096u + (v->age & 0x0FFFFFFFu);
        if (!strings && i < NKS && v->stage == 0u) score = 2u;       /* keep the strings free for strings */
        if (score < best) { best = score; pk = i; }
    }
    return &vo[pk];
}

static void voice_start(const snd_t *s, uint32_t pitch, uint32_t vel, uint32_t src, uint32_t key, uint32_t bus,
                        uint32_t bloom, uint32_t delay, uint32_t kit)
{
    voice_t *v = pick(s->eng == E_PLUCK);
    int32_t pan = s->pan;
    uint32_t k;
    v->stage = 0;
    v->s = s;
    v->eng = s->eng;
    v->note = (uint8_t)pitch;
    v->src = (uint8_t)src; v->key = (uint8_t)key; v->bus = (uint8_t)bus;
    v->flags = bloom || (s->eng == E_PAD && (s->p[5] & WF_BLOOM)) ? VF_BLOOM : 0u;
    v->att = bloom && s->att > AT(380) ? AT(380) : s->att;
    v->dec = s->dec; v->sus = s->sus; v->rel = s->rel;
    v->delay = (uint16_t)delay;
    v->env = 0; v->amp = 0; v->t = 0; v->cnt = 0;
    v->gain = vel * s->lvl;                     /* Q15 */
    v->ph0 = v->ph1 = v->ph2 = v->ph3 = 0;
    v->z1 = v->z2 = v->z3 = v->z4 = 0;
    v->e1 = v->e2 = v->e3 = 65535u;
    v->rng = rnd() | 1u;
    if (bus == 0u && src != SRC_GROOVE) pan += (int32_t)(rnd() & 15u) - 8;   /* a little air between hits */
    if (pan < -64) pan = -64;
    if (pan > 63) pan = 63;
    v->gl = 23170 - pan * 150; v->gr = 23170 + pan * 150;
    if (v->gl > 32767) v->gl = 32767;
    if (v->gr > 32767) v->gr = 32767;
    switch (s->eng) {
    case E_DRUM:
        v->inc0 = note_inc(pitch);              /* the start */
        v->inc1 = note_inc(s->p[0]);            /* the end */
        break;
    case E_MODAL:
        v->inc0 = note_inc(pitch);
        v->inc1 = s->p[0] ? ratio(v->inc0, s->p[0]) : 0u;
        v->inc2 = s->p[3] ? ratio(v->inc0, s->p[3]) : 0u;
        v->inc3 = s->p[7] ? v->inc0 + (v->inc0 >> 12) * s->p[7] : 0u;
        v->ph3 = rnd();
        break;
    case E_PLUCK: {
        int16_t *b = ks_mem[v - vo];
        uint32_t n = pitch < 29u ? 29u : pitch, j, pk;
        int32_t e = 0, br = s->p[0], amp = 26000 + ((32767 - br) >> 1);
        v->L = PER_Q8[n % 12u] >> ((n - 12u) / 12u);
        v->w = 0;
        for (j = 0; j < 1024u; j++) { e += ((((int32_t)rnd() >> 16) - e) * br) >> 15; b[j] = sat16((e * amp) >> 15); }
        pk = ((v->L >> 8) * s->p[6]) >> 8;      /* where it is picked: a comb on the excitation */
        if (pk > 1u && pk < 1000u)
            for (j = 1023u; j >= pk; j--) b[j] = sat16(b[j] - b[j - pk]);
        break;
    }
    case E_NOISE:
        v->z3 = s->p[1];
        v->ph1 = 3221225472u;                   /* (the swell starts at its low point) */
        break;
    case E_PART:
        for (k = 0; k < 4u; k++) v->benv[k] = 0;
        v->e2 = s->p[1];
        v->cnt = kit << 16;
        if (s->p[6]) part_spawn(v), v->cnt += s->p[6];
        else part_spawn(v);
        break;
    default:                                    /* E_PAD */
        v->base = note_inc(pitch);
        v->ph1 = rnd();
        break;
    }
    v->age = ++v_age;
    v->stage = 1;
}

static uint32_t held_sound(const snd_t *s)      /* a sound that lasts while its key is held (else it plays out) */
{
    return s->sus && !(s->eng == E_PAD && (s->p[5] & WF_BLOOM));
}
static void voice_release(uint32_t src, uint32_t key)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (vo[i].stage && vo[i].stage != 3u && vo[i].src == src && vo[i].key == key && (src != SRC_PAD || held_sound(vo[i].s)))
            vo[i].stage = 3;
}

static int32_t tmp16[16];
static void voice_chunk(voice_t *v, int32_t *L, int32_t *R)
{
    uint32_t i, e0, e1;
    int32_t a, end, st;
    if (v->delay) { if (v->delay > 16u) { v->delay -= 16u; return; } v->delay = 0; }
    e0 = v->env;
    e1 = env_next(v);
    a = (int32_t)((e0 * v->gain) >> 16);
    end = (int32_t)((e1 * v->gain) >> 16);
    st = (end - a) >> 4;
    switch (v->eng) {
    case E_DRUM: eng_drum(v, tmp16); break;
    case E_MODAL: eng_modal(v, tmp16); break;
    case E_PLUCK: eng_pluck(v, tmp16); break;
    case E_NOISE: eng_noise(v, tmp16); break;
    case E_PART: eng_part(v, tmp16); break;
    default: eng_pad(v, tmp16); break;
    }
    for (i = 0; i < 16u; i++) {
        int32_t s, x = tmp16[i];
        a += st;
        x = x > 65535 ? 65535 : x < -65535 ? -65535 : x;
        s = (x * a) >> 15;
        L[i] += (s * v->gl) >> 15;
        R[i] += (s * v->gr) >> 15;
    }
    v->amp = end;
}

/* =====================================================================================================================
 * Playing: pads, the instrument, the groove, WANDER
 * ===================================================================================================================== */
enum { V_PAD, V_NOTE, V_GROOVE, V_TAPE };

static uint32_t inst_pitch(uint32_t step, int32_t oct)          /* a step of the scale, from the instrument's octave */
{
    const kit_t *k = &KITS[g_kit % N_KIT];
    const snd_t *s = &INST[g_inst % N_INST];
    int32_t p = 36 + k->root + s->note + 12 * oct + 12 * (int32_t)(step / 7u) + MODES[k->mode][step % 7u];
    return (uint32_t)(p < 24 ? 24 : p > 115 ? 115 : p);
}

static void pad_hit(uint32_t key, uint32_t vel, uint32_t src, uint32_t bus, uint32_t delay)
{
    uint32_t kit = g_kit % N_KIT, bloom = g_bloom && bus == 0u;
    if (key < N_PAD) {
        const snd_t *s = &KITS[kit].pad[key];
        voice_start(s, s->note, vel, src, key, bus, bloom, delay, kit);
    } else {
        uint32_t step = key - N_PAD + 7u;
        voice_start(&INST[g_inst % N_INST], inst_pitch(step, g_oct), vel, src, key, bus, bloom, delay, kit);
    }
    vis_push(bus ? V_GROOVE : V_PAD, key, vel);
}

static void note_play(uint32_t pitch, uint32_t vel, uint32_t src, uint32_t key)
{
    voice_start(&INST[g_inst % N_INST], pitch, vel, src, key, 0, g_bloom, 0, g_kit % N_KIT);
    vis_push(V_NOTE, pitch, vel);
}

/* ---- the grooves: who plays on which sixteenth (on: always, maybe: half the time) */
typedef struct { uint16_t on[8], maybe[8]; uint8_t swing, jitter; } groove_t;
#define S(a) ((uint16_t)(a))
static const groove_t GROOVES[N_GROOVE] = {
    /* DUSTY: boom bap, lazy hats, a ghost or two */
    {{S(1 << 0 | 1 << 10), 0, S(1 << 4 | 1 << 12), 0, S(0x5555), 0, 0, 0},
     {S(1 << 7), S(1 << 13), 0, S(1 << 15), S(1 << 3 | 1 << 11), S(1 << 14), S(1 << 6 | 1 << 9), 0}, 3, 2},
    /* TABLA: a rolling hand drum over a soft kick */
    {{S(1 << 0 | 1 << 8), S(1 << 0 | 1 << 6 | 1 << 10), 0, S(1 << 4 | 1 << 12), 0, S(0x5555),
      S(1 << 2 | 1 << 3 | 1 << 5 | 1 << 9 | 1 << 11 | 1 << 13 | 1 << 14), 0},
     {0, S(1 << 3), 0, 0, 0, S(0xAAAA), S(1 << 7 | 1 << 15), S(1 << 8)}, 1, 1},
    /* SHUFFLE: brushes, swung hard */
    {{S(1 << 0 | 1 << 9), 0, S(1 << 4 | 1 << 12), 0, 0, S(0x5555), 0, 0},
     {0, 0, 0, S(1 << 7), S(1 << 2 | 1 << 6 | 1 << 10 | 1 << 14), 0, S(1 << 15), 0}, 4, 2},
    /* HEARTBEAT: a kick, a rim, a lot of room */
    {{S(1 << 0 | 1 << 3), 0, 0, S(1 << 8), 0, 0, 0, 0},
     {0, 0, 0, 0, S(1 << 4), S(1 << 12), S(1 << 14), 0}, 2, 1},
    /* BROKEN: everything a little off where it should be */
    {{S(1 << 0 | 1 << 5 | 1 << 11), 0, S(1 << 6 | 1 << 13), 0, S(1 << 1 | 1 << 2 | 1 << 5 | 1 << 7 | 1 << 9 | 1 << 10 | 1 << 13 | 1 << 15), 0, 0, 0},
     {S(1 << 14), S(1 << 7), 0, S(1 << 3 | 1 << 10), 0, S(1 << 15), S(1 << 4 | 1 << 12), S(1 << 8)}, 3, 6},
    {{0}, {0}, 0, 0},
};

static uint32_t mel_pos = 4, wander_bar;

static void wander_step(uint32_t s16)
{
    const kit_t *k = &KITS[g_kit % N_KIT];
    uint32_t r = rnd();
    if (!(s16 & 1u) && (r & 255u) < (s16 == 0u ? 90u : (s16 & 3u) == 0u ? 60u : 28u)) {   /* a note */
        static const int8_t STEP[8] = {-2, -1, -1, 1, 1, 2, -3, 3};
        int32_t pos = (int32_t)mel_pos + STEP[(r >> 8) & 7u];
        if (pos < 0) pos = 1;
        if (pos > 13) pos = 12;
        if (!(GOOD[k->mode] >> ((uint32_t)pos % 7u) & 1u)) pos += pos < 7 ? 1 : -1;
        mel_pos = (uint32_t)pos;
        pad_hit(N_PAD + mel_pos, 70u + (rnd() & 31u), SRC_AUTO, 0, (rnd() & 7u) * 16u);
    }
    if (s16 == 0u) {
        wander_bar++;
        if ((rnd() & 255u) < 90u) pad_hit(8u + rnd() % 7u, 70u + (rnd() & 31u), SRC_AUTO, 0, 0);   /* a found sound */
    }
    if ((s16 == 6u || s16 == 14u) && (rnd() & 255u) < 20u) pad_hit((rnd() & 1u) ? 3u : 7u, 60u + (rnd() & 15u), SRC_AUTO, 0, 0);
}

static void groove_step(uint32_t s16, uint32_t bar)
{
    const groove_t *g = &GROOVES[g_groove % N_GROOVE];
    uint32_t r;
    for (r = 0; r < 8u; r++) {
        uint32_t hit = (g->on[r] >> s16) & 1u, vel;
        if (!hit && ((g->maybe[r] >> s16) & 1u) && (rnd() & 1u)) hit = 2;
        if (!hit) continue;
        vel = hit == 2u ? 55u + (rnd() & 31u) : s16 == 0u ? 112u : (s16 & 3u) == 0u ? 96u + (rnd() & 15u) : 74u + (rnd() & 23u);
        if (r == 4u && (s16 & 2u)) vel -= 20u;  /* the off-hats softer */
        pad_hit(r, vel, SRC_GROOVE, 1, g->jitter ? (rnd() % (g->jitter * 4u + 1u)) * 16u : 0u);
    }
    (void)bar;
}
