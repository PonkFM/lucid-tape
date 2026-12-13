/* SPDX-License-Identifier: GPL-3.0-only */
/* LUCID TAPE: the picture. A face cut from paper, on a collage that keeps rearranging itself. It is nobody: every
 * few bars it becomes someone new. It sleeps when nothing plays and dreams in scraps when you play; the tape is the
 * halo behind its head, and when a loop runs it goes lucid: a third eye opens. Whatever you do to the tape you do to
 * the face: reversed it is mirrored, slowed it melts, chopped it is cut into strips, repeated it tiles, frozen it
 * turns to frosted glass, crushed it loses colours.
 *
 * Drawn at 120 x 120 into lb, then sent twice the size in four strips of 240 x 60 (cv_oy: the strip's own place),
 * so the whole picture needs 57 KB, not 141. */
#pragma once

#define LW 120u
static uint16_t lb[LW * LW] POOL;
static uint32_t v_rng = 0x51F15EEDu, frame_n;
static uint32_t vr(void) { v_rng ^= v_rng << 13; v_rng ^= v_rng >> 17; v_rng ^= v_rng << 5; return v_rng; }
static uint16_t c565(const uint8_t *c) { return RGB(c[0], c[1], c[2]); }
static uint16_t mix565(uint16_t a, uint16_t b) { return (uint16_t)(((a >> 1) & 0x7BEFu) + ((b >> 1) & 0x7BEFu)); }
static uint16_t dark565(uint16_t c) { return (uint16_t)(c - ((c >> 2) & 0x39E7u)); }
static uint16_t half565(uint16_t c) { return (uint16_t)((c >> 1) & 0x7BEFu); }
static uint16_t light565(uint16_t c) { return mix565(c, 0xFFFFu); }

static inline void px(int32_t x, int32_t y, uint16_t c)
{
    if ((uint32_t)x < LW && (uint32_t)y < LW) lb[(uint32_t)y * LW + (uint32_t)x] = c;
}
static void hline(int32_t x0, int32_t x1, int32_t y, uint16_t c)
{
    int32_t x;
    if ((uint32_t)y >= LW) return;
    if (x0 < 0) x0 = 0;
    if (x1 > (int32_t)LW - 1) x1 = (int32_t)LW - 1;
    for (x = x0; x <= x1; x++) lb[(uint32_t)y * LW + (uint32_t)x] = c;
}
static void rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t j;
    for (j = 0; j < h; j++) hline(x, x + w - 1, y + j, c);
}
static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, err = dx + dy, guard = 400;
    while (guard--) {
        int32_t e2 = 2 * err;
        px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static int32_t half_w(int32_t rx, int32_t ry, int32_t dy)  /* an ellipse's half width at dy */
{
    int32_t t;
    if (ry <= 0) return 0;
    t = 256 - (dy * dy * 256) / (ry * ry);
    if (t < 0) return -1;
    return (rx * SQRT_Q8[t > 256 ? 256 : t]) >> 8;
}
static void ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    int32_t dy;
    for (dy = -ry; dy <= ry; dy++) {
        int32_t w = half_w(rx, ry, dy);
        if (w >= 0) hline(cx - w, cx + w, cy + dy, c);
    }
}
static void ellipse_dither(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    int32_t dy, x;
    for (dy = -ry; dy <= ry; dy++) {
        int32_t w = half_w(rx, ry, dy);
        for (x = cx - w; x <= cx + w; x++) if (((uint32_t)x + (uint32_t)(cy + dy)) & 1u) px(x, cy + dy, c);
    }
}
static void ring_o(int32_t cx, int32_t cy, int32_t r, uint16_t c)  /* a circle's outline */
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        px(cx + x, cy + y, c); px(cx - x, cy + y, c); px(cx + x, cy - y, c); px(cx - x, cy - y, c);
        px(cx + y, cy + x, c); px(cx - y, cy + x, c); px(cx + y, cy - x, c); px(cx - y, cy - x, c);
        y++;
        if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}

/* ---- the face: it glides toward someone new every few bars */
typedef struct { int32_t hw, hh, jaw, ey, ex, ew, eh, by, bt, nl, nw, my, mw, smile, hair, neck; } face_t;   /* Q8 px */
static face_t fc, ft;
static uint32_t f_hair, f_patch, f_bandc, f_seed = 1, f_blush, f_skin, f_hairc = 6, f_clothc = 7, f_iris = 5;
static int32_t tilt, tilt_t;
static int32_t band_dx[3], band_tx[3];         /* Q8: the three paper strips of the face, out of line */
static int32_t eye_open = 256, eye_t = 256, blink_until, gaze_x, gaze_tx, gaze_y, mouth, brow_up, zoomq = 256, bob,
               third = 0;
static uint32_t last_act, asleep = 1, next_morph, scraps_seed = 7;

static int32_t fr(int32_t lo, int32_t hi) { return (lo + (int32_t)(vr() % (uint32_t)(hi - lo + 1))) * 256; }

static void face_new(uint32_t big)
{
    ft.hw = fr(22, 30); ft.hh = fr(28, 36); ft.jaw = fr(0, 1) / 4 + (int32_t)(vr() & 127u);
    ft.ey = -fr(3, 7); ft.ex = fr(9, 13); ft.ew = fr(5, 8); ft.eh = fr(3, 5);
    ft.by = fr(5, 8); ft.bt = (int32_t)(vr() % 5u) * 64 - 128;
    ft.nl = fr(7, 12); ft.nw = fr(1, 3); ft.my = fr(12, 18); ft.mw = fr(5, 10); ft.smile = (int32_t)(vr() % 7u) * 128 - 384;
    ft.hair = fr(6, 14); ft.neck = fr(7, 11);
    band_tx[0] = (int32_t)(vr() % 11u) * 256 - 1280;
    band_tx[1] = (int32_t)(vr() % 17u) * 256 - 2048;
    band_tx[2] = (int32_t)(vr() % 13u) * 256 - 1536;
    if (big) {
        f_hair = vr() % 5u;
        f_patch = vr() % 5u;
        f_bandc = vr() % 3u;
        f_blush = vr() & 1u;
        f_skin = vr() % 4u;
        { static const uint8_t H[4] = {6, 3, 4, 5}, C[4] = {7, 4, 5, 1}, I[3] = {5, 4, 3}; f_hairc = H[vr() & 3u]; f_clothc = C[vr() & 3u]; f_iris = I[vr() % 3u]; }
    }
    scraps_seed = vr();
    f_seed = vr();
}

static void glide(int32_t *c, const int32_t *t, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) c[i] += (t[i] - c[i]) / 10;
}

/* ---- things that float off the face: dreams */
enum { FL_DOT, FL_STAR, FL_MOON, FL_RING, FL_TRI, FL_SQUARE, FL_EYE, FL_Z, FL_NOTE, FL_SPIRAL };
#define NFLOAT 28u
typedef struct { int16_t x, y, vx, vy; uint8_t kind, col, life, max; } floater_t;   /* x, y in 1/16 px */
static floater_t fl[NFLOAT];
static void float_add(uint32_t kind, int32_t x, int32_t y, int32_t vx, int32_t vy, uint32_t col, uint32_t life)
{
    uint32_t i, pk = 0, low = 999;
    for (i = 0; i < NFLOAT; i++) { if (!fl[i].life) { pk = i; break; } if (fl[i].life < low) { low = fl[i].life; pk = i; } }
    fl[pk].x = (int16_t)(x * 16); fl[pk].y = (int16_t)(y * 16); fl[pk].vx = (int16_t)vx; fl[pk].vy = (int16_t)vy;
    fl[pk].kind = (uint8_t)kind; fl[pk].col = (uint8_t)col; fl[pk].life = (uint8_t)life; fl[pk].max = (uint8_t)life;
}

/* ---- scraps of paper pasted on by the found sounds */
#define NSCRAP 4u
static struct { int8_t x, y, w, h; uint8_t col, pat, life; } scr[NSCRAP];
static void scrap_add(void)
{
    uint32_t i, pk = 0;
    for (i = 0; i < NSCRAP; i++) if (scr[i].life < scr[pk].life) pk = i;
    scr[pk].w = (int8_t)(14 + vr() % 30u); scr[pk].h = (int8_t)(8 + vr() % 22u);
    scr[pk].x = (int8_t)(vr() % (LW - (uint32_t)scr[pk].w)); scr[pk].y = (int8_t)(vr() % (LW - (uint32_t)scr[pk].h));
    scr[pk].col = (uint8_t)(1u + vr() % 7u); scr[pk].pat = (uint8_t)(vr() % 3u); scr[pk].life = 70;
}

static uint16_t fpal[8];
static uint32_t pal_kit = 999;
static uint8_t grain[LW * LW / 8u];             /* the paper's grain, a bit a pixel, made once */

static inline uint32_t hash2(uint32_t x, uint32_t y, uint32_t s)
{
    uint32_t h = x * 374761393u + y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static void paper_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t pat, uint32_t seed)
{
    int32_t j, i;
    uint16_t d = dark565(c);
    for (j = 0; j < h; j++) {
        uint32_t hh = hash2((uint32_t)j, seed, 3u);
        int32_t l = x + (int32_t)(hh & 3u) - 1, r = x + w - 1 - (int32_t)((hh >> 2) & 3u);   /* torn edges */
        if ((uint32_t)(y + j) >= LW) continue;
        for (i = l; i <= r; i++) {
            uint16_t q = c;
            if (pat == 1u && ((i & 3) == 1) && ((j & 3) == 1)) q = d;            /* halftone */
            else if (pat == 2u && ((i + j) & 7) < 2) q = d;                     /* stripes */
            px(i, y + j, q);
        }
    }
}

/* the tape's outline for the halo: 48 peaks */
static uint8_t peak[48];
static uint32_t peak_k;
static void peaks_step(void)
{
    uint32_t len = t_len, k, n;
    if (!len || t_state == T_REC) return;
    for (n = 0; n < 6u; n++) {
        uint32_t a = (len * peak_k) / 48u, b = (len * (peak_k + 1u)) / 48u, i, m = 0, step = (b - a) / 24u + 1u;
        for (i = a; i < b; i += step) { int32_t v = ULAW[tape[i]]; uint32_t av = (uint32_t)(v < 0 ? -v : v); if (av > m) m = av; }
        k = m >> 7;
        peak[peak_k] = (uint8_t)(k > 255u ? 255u : k);
        peak_k = (peak_k + 1u) % 48u;
    }
}

/* ---- what the music and the hands did */
static void face_event(uint32_t kind, uint32_t a, uint32_t vel)
{
    int32_t mx = 60 + (band_dx[2] >> 8), my = 56 + (fc.my >> 8);
    last_act = fm1_ms;
    if (kind == V_PAD || kind == V_GROOVE) {
        uint32_t live = kind == V_PAD;
        if (a == 0u) zoomq = 256 + (int32_t)vel / 3;
        else if (a == 1u) bob = 3;
        else if (a == 2u) { band_dx[(vr() % 3u)] += (int32_t)((vr() & 7u) * 256) - 896; brow_up = 6; }
        else if (a == 3u && live) blink_until = (int32_t)fm1_ms + 90;
        else if (a == 4u || a == 5u) { if (live || (vr() & 3u) == 0u) float_add(FL_DOT, (int32_t)(vr() % LW), 100 + (int32_t)(vr() % 18u), (int32_t)(vr() % 9u) - 4, -6, 4 + (vr() & 1u), 20); }
        else if (a < 8u) float_add((vr() & 1u) ? FL_TRI : FL_STAR, (vr() & 1u) ? 10 + (int32_t)(vr() % 20u) : 90 + (int32_t)(vr() % 20u), 90, 0, -10, 4 + (vr() & 1u), 40);
        else if (a < 15u) {                     /* a found sound: a scrap pasted on, a dream let go */
            static const uint8_t K[7] = {FL_MOON, FL_RING, FL_SPIRAL, FL_EYE, FL_SQUARE, FL_MOON, FL_SPIRAL};
            if (live) scrap_add();
            float_add(K[a - 8u], 20 + (int32_t)(vr() % 80u), 30 + (int32_t)(vr() % 50u), (int32_t)(vr() % 7u) - 3, -4, 4 + (vr() % 3u), 90);
        } else {
            gaze_tx = ((int32_t)a - 20) * 40;
            float_add((vr() & 1u) ? FL_NOTE : FL_STAR, mx, my, ((int32_t)a - 20) * 2, -14, 4 + (a & 1u), 50);
        }
    } else if (kind == V_NOTE) {
        gaze_tx = ((int32_t)a - 64) * 12;
        float_add((vr() & 1u) ? FL_NOTE : FL_DOT, mx, my, (int32_t)(vr() % 11u) - 5, -14, 4 + (a & 1u), 50);
    }
}

/* ---- drawing the world into lb */
static void draw_halo(int32_t cx, int32_t cy)
{
    uint32_t j, st = t_state, len = t_len, head = len ? (t_posv * 48u) / len : 0u;
    int32_t r0 = (fc.hh >> 8) + 9;
    uint16_t ink = fpal[3], acc = fpal[4], lit = fpal[5];
    for (j = 0; j < 48u; j++) {
        int32_t c = RING_C[j * 2u], s = RING_S[j * 2u], a, x0, y0, x1, y1;
        if (st == T_EMPTY || st == T_ARMED) {
            if ((j & 1u) && (st == T_EMPTY || (frame_n & 4u))) px(cx + ((c * r0) >> 12), cy + ((s * r0) >> 12), st == T_ARMED ? RGB(220, 40, 40) : half565(mix565(ink, fpal[0])));
            continue;
        }
        if (st == T_REC) {                      /* the take, growing like a clock hand */
            uint32_t done = (t_len * 48u) / (t_target ? t_target : TAPE_MAX);
            if (j <= done) line(cx + ((c * r0) >> 12), cy + ((s * r0) >> 12), cx + ((c * (r0 + 5)) >> 12), cy + ((s * (r0 + 5)) >> 12), RGB(220, 40, 40));
            continue;
        }
        a = 1 + (peak[j] * 12) / 255;
        x0 = cx + ((c * r0) >> 12); y0 = cy + ((s * r0) >> 12);
        x1 = cx + ((c * (r0 + a)) >> 12); y1 = cy + ((s * (r0 + a)) >> 12);
        line(x0, y0, x1, y1, g_mute ? half565(ink) : (t_dub ? RGB(230, 70, 50) : (j == head ? lit : acc)));
    }
    if (st == T_PLAY) {                         /* the head */
        int32_t c = RING_C[(head * 2u) % 96u], s = RING_S[(head * 2u) % 96u];
        ellipse(cx + ((c * (r0 - 3)) >> 12), cy + ((s * (r0 - 3)) >> 12), 1, 1, lit);
    }
}

static void draw_eye(int32_t x, int32_t y, int32_t w, int32_t h, int32_t open, uint32_t patch)
{
    int32_t hh = (h * open) >> 8, ix = x + ((gaze_x * w) >> 9), iy = y + ((gaze_y * h) >> 9);
    uint16_t ink = fpal[3];
    if (patch) { paper_rect(x - w - 3, y - h - 3, 2 * w + 7, 2 * h + 7, fpal[1], 1, f_seed + (uint32_t)x); w += w >> 1; }
    if (hh <= 0 || ui_frozen) {                 /* closed: a lid and lashes */
        hline(x - w, x + w, y, ink);
        px(x - w + 1, y + 1, ink); px(x, y + 2, ink); px(x + w - 1, y + 1, ink);
        return;
    }
    ellipse(x, y, w, hh, RGB(246, 242, 230));
    if (hh >= 2) {
        int32_t r = h;
        ellipse(ix, iy, r, r < hh ? r : hh, fpal[f_iris & 7u]);
        px(ix, iy, RGB(20, 18, 28)); px(ix + 1, iy, RGB(20, 18, 28));
        px(ix - 1, iy - 1, RGB(255, 255, 255));
    }
    hline(x - w, x + w, y - hh - 1, ink);       /* the upper lid */
}

static void draw_face(void)
{
    int32_t cx = 60, cy = 56 + bob, hw = fc.hw >> 8, hh = fc.hh >> 8, ey = cy + (fc.ey >> 8), my = cy + (fc.my >> 8);
    int32_t y1 = ey + (fc.eh >> 8) + 3, y2 = my - 3, dy, d0 = band_dx[0] >> 8, d1 = band_dx[1] >> 8, d2 = band_dx[2] >> 8;
    int32_t ex = fc.ex >> 8, ew = fc.ew >> 8, eh = fc.eh >> 8;
    uint16_t skin = f_skin == 0u ? fpal[2] : f_skin == 1u ? mix565(fpal[2], fpal[1]) : f_skin == 2u ? mix565(fpal[2], fpal[5]) : light565(fpal[2]);
    uint16_t ink = fpal[3], hair = fpal[f_hairc & 7u], cloth = fpal[f_clothc & 7u];
    uint16_t bc[3];
    bc[0] = skin;
    bc[1] = f_bandc == 0u ? mix565(skin, fpal[1]) : f_bandc == 1u ? light565(skin) : skin;
    bc[2] = f_bandc == 2u ? mix565(skin, fpal[0]) : dark565(light565(skin));
    /* shoulders and neck */
    {
        int32_t nk = fc.neck >> 8, yb = cy + hh - 4, y;
        rect(cx - nk / 2 + d2, yb, nk, 14, dark565(skin));
        for (y = yb + 10; y < (int32_t)LW; y++) {
            int32_t w = 18 + (y - yb - 10) * 3;
            hline(cx - w + d2, cx + w + d2, y, ((y >> 2) & 1) && f_hair == 2u ? dark565(cloth) : cloth);
        }
    }
    /* hair at the back */
    switch (f_hair) {
    case 0: ellipse(cx + d0, cy - 4, hw + 4, hh + 2, hair); break;                       /* a bob */
    case 1: ellipse(cx + d0, cy - hh - 3, 8, 7, hair); ellipse(cx + d0, cy - 6, hw + 1, hh - 2, hair); break;   /* a bun */
    case 3: ellipse(cx + d0, cy + 6, hw + 6, hh + 10, hair); break;                      /* long */
    default: break;
    }
    /* the head, in three strips of paper */
    for (dy = -hh; dy <= hh; dy++) {
        int32_t y = cy + dy, w = half_w(hw, hh, dy), b = y < y1 ? 0 : y < y2 ? 1 : 2, o = b == 0 ? d0 : b == 1 ? d1 : d2;
        if (w < 0) continue;
        if (dy > 0) w -= (w * dy * (fc.jaw >> 2)) / (hh * 256 + 1);
        hline(cx - w + o, cx + w + o, y, bc[b]);
        if (y == y1 || y == y2) hline(cx - w + o, cx + w + o, y, dark565(bc[b]));         /* where the strips meet */
    }
    /* hair in front */
    {
        int32_t h = fc.hair >> 8, y;
        if (f_hair == 2u) {                     /* spikes */
            int32_t k;
            for (k = -3; k <= 3; k++) line(cx + d0 + k * (hw / 3), cy - hh + 4, cx + d0 + k * (hw / 3) + k, cy - hh - h / 2, hair);
            for (y = cy - hh; y < cy - hh + h / 2; y++) { int32_t w = half_w(hw, hh, y - cy); if (w > 0) hline(cx - w + d0, cx + w + d0, y, hair); }
        } else if (f_hair == 4u) {              /* a hat */
            rect(cx - hw - 6 + d0, cy - hh + h / 2, 2 * hw + 12, 3, hair);
            rect(cx - hw + 4 + d0, cy - hh - h / 2, 2 * hw - 8, h, hair);
        } else {
            for (y = cy - hh; y < cy - hh + h; y++) { int32_t w = half_w(hw, hh, y - cy); if (w > 0) hline(cx - w + d0, cx + w + d0, y, hair); }
        }
    }
    /* the third eye: lucid */
    if (third > 16) {
        int32_t tx = cx + d0, ty = ey - 9, th = (4 * third) >> 8;
        ellipse(tx, ty, 2, th, RGB(246, 242, 230));
        if (th >= 2) { ellipse(tx, ty, 1, th - 1, fpal[4]); px(tx, ty, ink); }
        if (third > 200 && (frame_n & 2u)) { px(tx, ty - th - 2, fpal[5]); px(tx - 4, ty - 2, fpal[5]); px(tx + 4, ty - 2, fpal[5]); }
    }
    /* eyes and brows */
    {
        int32_t op = eye_open, lb_ = (fc.bt >> 6), bu = brow_up >> 1, byy = ey - (fc.by >> 8) - bu;
        draw_eye(cx - ex + d0, ey, ew, eh, op, f_patch == 1u);
        draw_eye(cx + ex + d0, ey, ew, eh, op, f_patch == 3u);
        line(cx - ex - ew + d0, byy + lb_, cx - ex + ew + d0, byy - lb_, ink);
        line(cx - ex - ew + d0, byy + lb_ + 1, cx - ex + ew + d0, byy - lb_ + 1, ink);
        line(cx + ex - ew + d0, byy - lb_, cx + ex + ew + d0, byy + lb_, ink);
        line(cx + ex - ew + d0, byy - lb_ + 1, cx + ex + ew + d0, byy + lb_ + 1, ink);
    }
    /* the nose */
    {
        int32_t nx = cx + d1, n0 = ey + 3, n1 = n0 + (fc.nl >> 8), nw = fc.nw >> 8;
        line(nx, n0, nx - 1, n1, dark565(bc[1]));
        hline(nx - nw, nx + 1, n1, ink);
        px(nx - nw - 1, n1 - 1, ink);
    }
    /* the mouth: open with the sound */
    {
        int32_t mx = cx + d2, mw = fc.mw >> 8, op = (mouth * 5) >> 8, sm = fc.smile >> 8;
        if (f_patch == 2u) { paper_rect(mx - mw - 4, my - 5, 2 * mw + 9, 11, fpal[1], 2, f_seed); mw += 2; }
        if (op >= 1) {
            ellipse(mx, my, mw, op, RGB(60, 20, 30));
            hline(mx - mw + 1, mx + mw - 1, my - op - 1, fpal[4]);
            hline(mx - mw + 2, mx + mw - 2, my + op + 1, fpal[4]);
        } else {
            int32_t x;
            for (x = -mw; x <= mw; x++) { int32_t yy = my - (sm * (mw * mw - x * x)) / (mw * mw + 1) / 2; px(mx + x, yy, fpal[4]); px(mx + x, yy + 1, dark565(fpal[4])); }
        }
        if (f_blush) { ellipse_dither(cx - ex - 1 + d2, my - 5, 3, 2, fpal[4]); ellipse_dither(cx + ex + 1 + d2, my - 5, 3, 2, fpal[4]); }
    }
}

static void draw_floaters(void)
{
    uint32_t i;
    for (i = 0; i < NFLOAT; i++) {
        floater_t *f = &fl[i];
        int32_t x, y;
        uint16_t c;
        if (!f->life) continue;
        f->life--;
        f->x = (int16_t)(f->x + f->vx); f->y = (int16_t)(f->y + f->vy);
        if (f->kind != FL_Z) f->vy = (int16_t)(f->vy + (f->vy < -2 ? 1 : 0));
        x = f->x >> 4; y = f->y >> 4;
        c = fpal[f->col & 7u];
        if (f->life < 8u && (f->life & 1u)) continue;               /* (fading out) */
        switch (f->kind) {
        case FL_DOT: px(x, y, c); px(x + 1, y, c); break;
        case FL_STAR: px(x, y, c); px(x - 1, y, c); px(x + 1, y, c); px(x, y - 1, c); px(x, y + 1, c); if (frame_n & 2u) { px(x - 2, y, c); px(x + 2, y, c); } break;
        case FL_MOON: ellipse(x, y, 4, 4, c); ellipse(x + 2, y - 1, 3, 3, fpal[0]); break;
        case FL_RING: ring_o(x, y, 3 + (int32_t)(f->max - f->life) / 12, c); break;
        case FL_TRI: line(x - 3, y + 2, x + 3, y + 2, c); line(x - 3, y + 2, x, y - 3, c); line(x + 3, y + 2, x, y - 3, c); break;
        case FL_SQUARE: rect(x - 2, y - 2, 5, 5, c); break;
        case FL_EYE: ellipse(x, y, 4, 2, RGB(246, 242, 230)); ellipse(x, y, 1, 1, c); break;
        case FL_Z: line(x, y, x + 3, y, c); line(x + 3, y, x, y + 3, c); line(x, y + 3, x + 3, y + 3, c); break;
        case FL_NOTE: rect(x, y - 4, 1, 5, c); ellipse(x - 1, y + 1, 1, 1, c); px(x + 1, y - 4, c); px(x + 2, y - 3, c); break;
        default: ring_o(x, y, 1, c); ring_o(x + 1, y, 3, c); break;                       /* FL_SPIRAL */
        }
    }
}

static void render_world(uint32_t kit, uint32_t run)
{
    uint32_t i, s = scraps_seed;
    if (kit != pal_kit) {
        for (i = 0; i < 8u; i++) fpal[i] = c565(KITS[kit].pal[i]);
        if (pal_kit == 999u) for (i = 0; i < LW * LW; i++) if (!(hash2(i % LW, i / LW, 9u) & 15u)) grain[i >> 3] |= (uint8_t)(1u << (i & 7u));
        pal_kit = kit;
    }
    /* paper, with its grain */
    {
        uint16_t p = fpal[0], pd = dark565(p);
        for (i = 0; i < LW * LW; i++) lb[i] = (grain[i >> 3] >> (i & 7u)) & 1u ? pd : p;
    }
    /* the collage behind: six scraps that move on every few bars */
    for (i = 0; i < 6u; i++) {
        uint32_t h = hash2(i, s, 1u);
        int32_t w = 20 + (int32_t)(h % 50u), hh = 14 + (int32_t)((h >> 8) % 40u);
        int32_t xx = (int32_t)((h >> 16) % (LW + 20u)) - 20, yy = (int32_t)((h >> 4) % (LW + 10u)) - 10;
        uint16_t c = i == 0u ? fpal[1] : i == 1u ? mix565(fpal[4], fpal[0]) : i == 2u ? mix565(fpal[5], fpal[0]) : i == 3u ? fpal[1] : mix565(fpal[7], fpal[0]);
        paper_rect(xx, yy, w, hh, c, h % 3u, h);
    }
    draw_halo(60, 56 + bob);
    draw_face();
    for (i = 0; i < NSCRAP; i++) if (scr[i].life) {
        scr[i].life--;
        if (scr[i].life > 6u || (scr[i].life & 1u))
            paper_rect(scr[i].x, scr[i].y, scr[i].w, scr[i].h, mix565(fpal[scr[i].col & 7u], fpal[0]), scr[i].pat, (uint32_t)i * 77u + scr[i].col);
    }
    draw_floaters();
    (void)run;
}

/* ---- the face's life, once a frame */
static void face_tick(uint32_t run)
{
    uint32_t now = fm1_ms, lucid = t_state == T_PLAY && !g_mute;
    if (!next_morph) { face_new(1); fc = ft; next_morph = now + 4000u; }
    if ((int32_t)(now - next_morph) >= 0) { face_new((vr() & 1u) == 0u); next_morph = now + (run ? 60000u / (clk_tempo ? clk_tempo : 80u) * 8u : asleep ? 9000u : 4000u); }
    {                                           /* the head nods with the beat, and leans over when it sleeps */
        static uint32_t beat_seen;
        if (run && clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; tilt_t = (beat_seen & 1u) ? 22 : -22; }
        if (!run) tilt_t = asleep ? 46 : (sine(frame_n * 60000000u) * 14) >> 15;
        tilt += (tilt_t - tilt) / 4;
    }
    glide(&fc.hw, &ft.hw, sizeof fc / sizeof(int32_t));
    {
        uint32_t k;
        for (k = 0; k < 3u; k++) band_dx[k] += (band_tx[k] - band_dx[k]) / 8;
    }
    asleep = now - last_act > 5000u && !lucid;
    eye_t = asleep ? 0 : 256;
    if (!asleep && (vr() % 70u) == 0u) blink_until = (int32_t)now + 110;
    if ((int32_t)(now - (uint32_t)blink_until) < 0) eye_t = 0;
    eye_open += (eye_t - eye_open) / 3;
    gaze_x += (gaze_tx - gaze_x) / 6;
    if ((vr() & 63u) == 0u) gaze_tx = (int32_t)(vr() % 400u) - 200;
    gaze_y = asleep ? 0 : (int32_t)((frame_n >> 5) & 1u) * 60 - 30;
    {
        int32_t want = (int32_t)(ui_level >> 4);
        if (want > 256) want = 256;
        if (asleep) want = 0;
        mouth += (want - mouth) / 2;
    }
    if (brow_up) brow_up--;
    zoomq += (256 - zoomq) / 4;
    if (bob) bob--;
    third += ((lucid ? 256 : 0) - third) / 8;
    if (asleep && (frame_n % 40u) == 0u) float_add(FL_Z, 74, 40, 4, -5, 3, 60);
    peaks_step();
}

/* ---- the manipulations, as the tape gets them: drawn while lb goes out twice the size */
static uint32_t vis_chop, vis_slice = 99, vis_perm_seed;
static void expand_strip(uint32_t strip, uint32_t speed_i, uint32_t rev, uint32_t dust, uint32_t space, uint32_t tone)
{
    uint32_t my0 = strip * 30u, myy, mx;
    uint32_t tile = 1, pix = ui_frozen ? 4u : (vis_chop & (1u << 25)) ? 2u : 1u, crush = (vis_chop >> 25) & 1u;
    int32_t izx = 65536 / zoomq, izy = izx, gdx = space > 72u ? ((int32_t)space - 64) / 10 : 0;
    uint32_t melt = speed_i < SPEED_ONE ? SPEED_ONE - speed_i : 0u, fast = speed_i > SPEED_ONE ? speed_i - SPEED_ONE : 0u;
    uint32_t gate_dark = (vis_chop & (1u << 24)) && (frame_n & 1u);
    if (vis_chop & (1u << 16)) tile = 2;
    if (vis_chop & (1u << 17)) tile = 2;
    if (vis_chop & (1u << 18)) tile = 3;
    if (vis_chop & (1u << 19)) tile = 4;
    if (vis_chop & (1u << 21)) izy = izy * 2 / 3;           /* HALF: it stretches */
    if (vis_chop & (1u << 22)) izx = izx * 3 / 2;           /* DOUBLE: it squeezes */
    if (vis_chop & (1u << 23)) izy = izy * (int32_t)(1u + (frame_n & 7u)) / 2;   /* STOP: it falls flat */
    izy = izy * 8 / (int32_t)(8u + melt) ;                  /* slower: taller */
    izx = izx * (int32_t)(8u + fast) / 8;                   /* faster: narrower */
    if (vis_chop & (1u << 20)) rev ^= 1u;
    lcd_sync();
    cv_w = 240; cv_h = 60; cv_oy = -(int32_t)(strip * 60u);
    for (myy = my0; myy < my0 + 30u; myy++) {
        uint16_t *d0 = cv_px + (2u * (myy - my0)) * 240u, *d1 = d0 + 240u;
        int32_t syq = 60 * 256 + ((int32_t)myy - 60) * izy, jit = 0, shear = ((int32_t)myy - 60) * tilt;
        uint32_t k = myy * 16u / LW, scan = dust > 16u;
        if (vis_chop & 65535u) {                /* chopped: the strips come from the held slice's place */
            uint32_t src = vis_slice < 16u ? vis_slice : k;
            int32_t off = (int32_t)(hash2(k, vis_perm_seed, 5u) % 5u) - 2;
            syq += ((int32_t)((src + (uint32_t)off) & 15u) - (int32_t)k) * 7 * 256 / 2;
        }
        if (dust > 40u && (vr() & 127u) < (dust - 40u) / 3u) jit = (int32_t)(vr() % 5u) - 2;
        for (mx = 0; mx < LW; mx++) {
            int32_t sxq = 60 * 256 + ((int32_t)mx - 60) * izx + shear, sx, sy;
            uint16_t c;
            sy = syq >> 8;
            if (melt) sy -= (int32_t)((hash2(mx >> 2, 1u, 9u) & 7u) * melt * (myy > 60u ? myy - 60u : 0u)) >> 6;   /* it drips */
            sx = (sxq >> 8) + jit;
            if (tile > 1u) { sx = (sx * (int32_t)tile) % (int32_t)LW; sy = (sy * (int32_t)tile) % (int32_t)LW; if (sx < 0) sx += LW; if (sy < 0) sy += LW; }
            if (rev) sx = (int32_t)LW - 1 - sx;
            if (pix > 1u) { sx &= ~(int32_t)(pix - 1u); sy &= ~(int32_t)(pix - 1u); }
            sx = sx < 0 ? 0 : sx >= (int32_t)LW ? (int32_t)LW - 1 : sx;
            sy = sy < 0 ? 0 : sy >= (int32_t)LW ? (int32_t)LW - 1 : sy;
            c = lb[(uint32_t)sy * LW + (uint32_t)sx];
            if (gdx > 0 && ((mx + myy) & 3u) == 0u) { int32_t gx = sx + gdx; if (gx < (int32_t)LW) c = mix565(c, lb[(uint32_t)sy * LW + (uint32_t)gx]); }   /* SPACE: an echo of it */
            if (ui_frozen) c = mix565(c, (mx + myy) & 1u ? RGB(200, 230, 255) : RGB(150, 190, 230));
            if (crush) c &= 0xE71Cu;
            if (tone < 60u && ((mx ^ myy) & 1u)) c = mix565(c, RGB(140, 90, 40));
            else if (tone > 68u && ((mx ^ myy) & 1u)) c = mix565(c, RGB(60, 140, 170));
            if (gate_dark) c = half565(c);
            {
                uint16_t a = swap16(c), b = scan ? swap16(dark565(c)) : a;
                d0[2u * mx] = a; d0[2u * mx + 1u] = a;
                d1[2u * mx] = b; d1[2u * mx + 1u] = b;
            }
        }
    }
}
