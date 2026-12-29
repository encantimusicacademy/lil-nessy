/* SPDX-License-Identifier: GPL-3.0-only */
/* Lil Nessy's screen. The 240 x 240 panel is a grid of 30 x 15 character cells (Terminus 8 x 16); every frame the app
 * writes characters and colours into the grid, and only the rows that changed are drawn again. Two rows can be
 * joined into one strip of big type (16 x 32).
 *
 * The upper part is the field: the string, drawn as one line across it, in slow motion. The line is the real wave
 * in the voice's delay line, looked at once a frame at a phase that creeps round the period, so the kink of a
 * pluck can be watched travelling to the bridge and back. A small plectrum hangs over the PICK position and comes
 * down on the string with the exciter; a mark under the string shows the PICKUP. In a corner sits the sound's
 * picture, and while nothing sounds the maker's mark (pk_art.h: both are made of marks, no letters). */
#pragma once

#define UW 30u
#define UH 15u
enum { K_BLACK, K_DIM, K_MID, K_PAPER, K_ACID, K_HOT, K_ICE, K_AMBER, K_ACID2, K_N };
#define K_INV 0x80u                             /* the cell filled with the colour, the letter black */
static const uint8_t UI_RGB[K_N][3] = {
    {0, 0, 0}, {58, 58, 52}, {128, 126, 116}, {236, 232, 216}, {214, 255, 64}, {255, 72, 120}, {110, 200, 255},
    {255, 176, 58}, {110, 132, 34}};
static uint16_t ui_ramp[K_N][16], ui_iramp[K_N][16], ui_col[K_N];
static uint8_t ui_ch[UH][UW], ui_co[UH][UW];
static uint8_t ui_kind[UH];                     /* 0 small cells, 1 big type from this row (15 cells), 2 the row under it,
                                                 * 3 the four values (ui_val) */
static uint32_t ui_shown[UH];
static char ui_val[4][8];
static uint8_t ui_valco[4];

static void ui_init(void)
{
    uint32_t k, a;
    for (k = 0; k < K_N; k++) {
        uint32_t r = UI_RGB[k][0], g = UI_RGB[k][1], b = UI_RGB[k][2];
        ui_col[k] = RGB(r, g, b);
        for (a = 0; a < 16u; a++) {
            ui_ramp[k][a] = RGB(r * a / 15u, g * a / 15u, b * a / 15u);
            ui_iramp[k][a] = RGB(r * (15u - a) / 15u, g * (15u - a) / 15u, b * (15u - a) / 15u);
        }
    }
    for (k = 0; k < UH; k++) ui_shown[k] = 0xFFFFFFFFu;
}
static void ui_clear(void)
{
    uint32_t r, c;
    for (r = 0; r < UH; r++) {
        ui_kind[r] = 0;
        for (c = 0; c < UW; c++) { ui_ch[r][c] = ' '; ui_co[r][c] = K_DIM; }
    }
}
static void ui_put(uint32_t r, uint32_t c, const char *s, uint32_t col)
{
    if (r >= UH) return;
    for (; *s && c < UW; s++, c++) { ui_ch[r][c] = (uint8_t)*s; ui_co[r][c] = (uint8_t)col; }
}
static void ui_cell(uint32_t r, uint32_t c, uint32_t ch, uint32_t col)
{
    if (r < UH && c < UW) { ui_ch[r][c] = (uint8_t)ch; ui_co[r][c] = (uint8_t)col; }
}
static void ui_put_right(uint32_t r, uint32_t c_end, const char *s, uint32_t col)   /* ends before column c_end */
{
    uint32_t n = 0;
    while (s[n]) n++;
    ui_put(r, c_end > n ? c_end - n : 0u, s, col);
}

static void ui_glyph(const felucca_font_t *f, int32_t x, int32_t y, uint32_t ch, const uint16_t *ramp)
{
    uint32_t gi = glyph(f, ch), w = f->bw[gi], bpr = (w + 1u) / 2u, gx, gy;
    const uint8_t *gd = f->data + f->off[gi];
    for (gy = 0; gy < f->h; gy++)
        for (gx = 0; gx < w; gx++) {
            uint32_t v = gd[gy * bpr + gx / 2u];
            v = (gx & 1u) ? (v & 15u) : (v >> 4);
            if (v) cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, ramp[v]);
        }
}

/* ---- the scope: the string's line over the field's rows */
#define SC_N 61u                                /* points, 4 pixels apart */
static int16_t sc_y[SC_N];                      /* pixels from the field's top */
static uint32_t sc_r0, sc_rows, sc_on, sc_col;  /* the field's first row and height; 0: no line */
static int32_t sc_pick_x = -1, sc_pick_y, sc_pu_x = -1, sc_pu_y;   /* the plectrum's tip, the pickup's top */
static uint32_t sc_ic, sc_ph;                   /* which drawing; the clock of the ones that keep moving */
static int32_t sc_turn, sc_dx, sc_dy;           /* turned (steps of 3 degrees) and moved */
static int sc_pick_lit;                         /* bright while it moves */

/* The drawings in the field are line art in the screen's one phosphor colour, a pixel wide: nothing filled.
 * Over the string, at the PICK position, stands whatever sets it going, one drawing for each kind of exciter; under
 * it the pickup, a box with four pole pieces.
 * A drawing is a list of x, y pairs, its working end at (0, 0) and the rest above; UP lifts the pen, END ends it.
 * UI_ROT is sin and cos (Q7) of 0 .. 30 degrees in steps of 3, to turn a drawing about the place where it is held.
 * UI_SWING is how the ones that strike move after a note, a step of 3 degrees every 10 ms: thrown to one side at
 * once, then swinging back and forth as they come to rest (10 e^(-t/120) cos(2 pi t/150), t in ms). */
#define UP 127
#define END 126
enum { IC_FINGER, IC_PICK, IC_MALLET, IC_SCRAPER, IC_BOW, IC_EBOW, IC_WIND, IC_N };
static const int8_t UI_IC_FINGER[] = {-3, -14, -3, -2, -1, 0, 1, 0, 3, -2, 3, -11, 4, -10, 6, -10, 7, -11, 7, -16, UP,
    7, -12, 8, -11, 10, -11, 11, -12, 11, -16, UP, 11, -13, 12, -12, 13, -12, 14, -13, 14, -24, 11, -27, -4, -27,
    -8, -25, -9, -20, -7, -16, -3, -14, UP, -6, -19, -2, -20, 2, -22, UP, -3, -27, -3, -30, 10, -30, 10, -27, END};
                                                /* a whole hand, one finger out and down: the fist, three fingers curled,
                                                 * the thumb's fold across it, a cuff */
static const int8_t UI_IC_PICK[] = {0, 0, -5, -8, -8, -14, -8, -18, -5, -21, 5, -21, 8, -18, 8, -14, 5, -8, 0, 0, END};
static const int8_t UI_IC_MALLET[] = {-4, -17, 4, -17, 5, -6, 4, -2, 2, 0, -2, 0, -4, -2, -5, -6, -4, -17, UP,
    -5, -6, -2, -4, 2, -4, 5, -6, UP, 4, -14, 21, -16, 21, -13, 5, -10, END};       /* a piano hammer: wood, felt, shank */
static const int8_t UI_IC_SCRAPER[] = {-10, -4, -8, 0, -6, -4, -4, 0, -2, -4, 0, 0, 2, -4, 4, 0, 6, -4, 8, 0, 10, -4,
    10, -9, -10, -9, -10, -4, UP, -3, -9, -3, -22, 3, -22, 3, -9, END};                         /* a comb of teeth, a handle */
static const int8_t UI_IC_BOW[] = {20, -1, 16, -7, 14, -11, 11, -14, 7, -16, 3, -18, -1, -18, -6, -18, -10, -19, -20, -24, UP,
    20, -1, -18, -20, UP, -10, -19, -11, -16, -18, -20, -17, -23, END};          /* a whole bow: the arched stick, the hair, the frog */
static const int8_t UI_IC_EBOW[] = {-12, -3, -12, -13, -9, -16, -3, -16, 12, -8, 12, -3, -12, -3, UP,
    -7, -3, -7, -6, -4, -6, -4, -3, UP, 3, -3, 3, -6, 6, -6, 6, -3, UP, -9, -13, -6, -13, -6, -10, -9, -10, -9, -13, END};
                                                /* its wedge of a shell, two grooves for the strings, a lamp */
static const int8_t *const UI_IC[IC_N] = {UI_IC_FINGER, UI_IC_PICK, UI_IC_MALLET, UI_IC_SCRAPER, UI_IC_BOW, UI_IC_EBOW, 0};
static const int8_t UI_PIVOT[IC_N][2] = {{3, -28}, {0, -18}, {21, -14}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
static const uint8_t UI_ROT[11][2] = {{0, 128}, {7, 128}, {13, 127}, {20, 126}, {27, 125}, {33, 124}, {40, 122}, {46, 119}, {52, 117}, {58, 114}, {64, 111}};
static const int8_t UI_SWING[] = {10, 8, 6, 2, -1, -3, -5, -5, -5, -4, -2, 0, 1, 2, 3, 3, 2, 2, 1, 0, -1, -1, -2, -1, -1, -1, 0, 0, 1, 1, 1, 1};
#define UI_SWING_N (sizeof UI_SWING / sizeof UI_SWING[0])
static int32_t ui_band_top, ui_band_h = 16;                     /* (the row being drawn: ui_line's y is the field's) */
static void ui_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int32_t sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy, e2;
    for (;;) {
        if (y0 >= ui_band_top && y0 < ui_band_top + ui_band_h) cv_pset(x0, y0 - ui_band_top, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * e;
        if (e2 > -dy) { e -= dy; x0 += sx; }
        if (e2 < dx) { e += dx; y0 += sy; }
    }
}
/* the exciter's drawing, its working end at (x, y): turned by `turn` steps of 3 degrees about where it is held,
 * moved by (dx, dy); `ph` is the clock of the ones that keep moving */
static void ui_exc_draw(uint32_t ic, int32_t x, int32_t y, int32_t turn, int32_t dx, int32_t dy, uint32_t ph, uint16_t c)
{
    const int8_t *q = UI_IC[ic % IC_N];
    int32_t sn = turn < 0 ? -(int32_t)UI_ROT[-turn > 10 ? 10 : -turn][0] : (int32_t)UI_ROT[turn > 10 ? 10 : turn][0];
    int32_t cs = (int32_t)UI_ROT[(turn < 0 ? -turn : turn) > 10 ? 10 : (turn < 0 ? -turn : turn)][1];
    int32_t px = UI_PIVOT[ic % IC_N][0], py = UI_PIVOT[ic % IC_N][1], lx = 0, ly = 0, i;
    int pen = 0;
    x += dx; y += dy;
    if (ic == IC_WIND) {                        /* three streams of air, flowing when there is a note */
        static const int8_t W[8] = {0, 1, 2, 1, 0, -1, -2, -1};
        int32_t j;
        for (j = 0; j < 3; j++) {
            int32_t x0 = j == 1 ? -18 : -12, n = j == 1 ? 9 : 6;
            for (i = 0; i < n; i++)
                ui_line(x + x0 + 4 * i, y - 4 - 8 * j + W[(i + (int32_t)ph + j) & 7],
                        x + x0 + 4 * i + 4, y - 4 - 8 * j + W[(i + 1 + (int32_t)ph + j) & 7], c);
        }
        return;
    }
    for (; *q != END; q += pen >= 0 ? 2 : 0) {
        int32_t ax, ay, rx, ry;
        if (*q == UP) { pen = 0; q++; if (*q == END) break; }
        ax = q[0] - px; ay = q[1] - py;
        rx = px + (ax * cs - ay * sn + (ax * cs - ay * sn >= 0 ? 64 : -64)) / 128;
        ry = py + (ax * sn + ay * cs + (ax * sn + ay * cs >= 0 ? 64 : -64)) / 128;
        if (pen) ui_line(x + lx, y + ly, x + rx, y + ry, c);
        lx = rx; ly = ry; pen = 1;
    }
    if (ic == IC_EBOW)                          /* its field, under it: one, two, three marks and round again */
        for (i = 0; i < (int32_t)(ph % 4u); i++) ui_line(x - 2 + 2 * i, y - 1, x - 2 + 2 * i, y + 1, c);
}
static void ui_pickup_draw(int32_t x, int32_t y, uint16_t c)   /* its top's middle at (x, y): 37 x 13 */
{
    int32_t i;
    ui_line(x - 16, y, x + 16, y, c); ui_line(x - 16, y + 12, x + 16, y + 12, c);       /* the cover, its corners cut */
    ui_line(x - 18, y + 2, x - 18, y + 10, c); ui_line(x + 18, y + 2, x + 18, y + 10, c);
    ui_line(x - 18, y + 2, x - 16, y, c); ui_line(x + 16, y, x + 18, y + 2, c);
    ui_line(x - 18, y + 10, x - 16, y + 12, c); ui_line(x + 16, y + 12, x + 18, y + 10, c);
    for (i = -12; i <= 12; i += 8) {            /* four pole pieces: small open squares */
        ui_line(x + i - 2, y + 4, x + i + 2, y + 4, c); ui_line(x + i - 2, y + 8, x + i + 2, y + 8, c);
        ui_line(x + i - 2, y + 4, x + i - 2, y + 8, c); ui_line(x + i + 2, y + 4, x + i + 2, y + 8, c);
    }
}

static int32_t ui_line_y(int32_t x)             /* the line's height at column x */
{
    int32_t i = x < 0 ? 0 : x / 4, fr = x < 0 ? 0 : x % 4;
    if (i >= (int32_t)SC_N - 1) return sc_y[SC_N - 1u];
    return sc_y[i] + (sc_y[i + 1] - sc_y[i]) * fr / 4;
}
#include "pk_nessie.h"

static void ui_scope_draw(uint32_t r)           /* into the canvas of row r */
{
    int32_t top = (int32_t)(r - sc_r0) * 16, i, x, q;
    if (!sc_on || r < sc_r0 || r >= sc_r0 + sc_rows) return;
    for (i = 0; i + 1 < (int32_t)SC_N; i++)
        for (x = 0; x < 4; x++) {               /* a 2 pixel line, the steps between two columns filled */
            int32_t ya = sc_y[i] + (sc_y[i + 1] - sc_y[i]) * x / 4, yb = sc_y[i] + (sc_y[i + 1] - sc_y[i]) * (x + 1) / 4;
            int32_t lo = ya < yb ? ya : yb, hi = ya < yb ? yb : ya;
            for (q = lo; q <= hi + 1; q++)
                if (q >= top && q < top + 16) cv_pset(i * 4 + x, q - top, ui_col[sc_col]);
        }
    ui_band_top = top; ui_band_h = 16;
    if (sc_pick_x >= 0) ui_exc_draw(sc_ic, sc_pick_x, sc_pick_y, sc_turn, sc_dx, sc_dy, sc_ph, ui_col[sc_pick_lit ? K_ACID : K_ACID2]);
    if (sc_pu_x >= 0) ui_pickup_draw(sc_pu_x, sc_pu_y, ui_col[K_ACID2]);
    ns_draw(top, (int32_t)sc_rows * 8);
}
static uint32_t ui_scope_hash(uint32_t r, uint32_t h)   /* what of the scope falls into row r */
{
    int32_t top = (int32_t)(r - sc_r0) * 16, i;
    if (!sc_on || r < sc_r0 || r >= sc_r0 + sc_rows) return h;
    h = (h ^ sc_col) * 16777619u;
    for (i = 0; i < (int32_t)SC_N; i++) {
        int32_t a = sc_y[i], b = sc_y[i + 1 < (int32_t)SC_N ? i + 1 : i], lo = a < b ? a : b, hi = a < b ? b : a;
        if (hi + 14 >= top && lo - 2 < top + 16) h = (h ^ (uint32_t)(a + 512 + i * 1024)) * 16777619u;
    }
    if (sc_pick_x >= 0 && sc_pick_y + 8 >= top && sc_pick_y - 38 < top + 16)
        h = (h ^ (uint32_t)(sc_pick_x * 16384 + sc_pick_y * 64 + sc_pick_lit) ^ (uint32_t)((sc_turn + 16) * 7 + (sc_dx + 16) * 257 + (sc_dy + 16) * 4099) ^ (sc_ph * 65537u + sc_ic * 977u)) * 16777619u;
    if (ns_on && top <= (int32_t)sc_rows * 8 && top + 16 > (int32_t)sc_rows * 8 - 72) h = (h ^ ns_sum) * 16777619u;
    if (sc_pu_x >= 0 && sc_pu_y + 13 >= top && sc_pu_y < top + 16) h = (h ^ (uint32_t)(sc_pu_x * 512 + sc_pu_y + 7)) * 16777619u;
    return h;
}

static int32_t ui_bn_x = -1;                    /* the exciter's drawing beside the big name: its x, or none */
static uint32_t ui_bn_ic;

static uint32_t ui_hash(uint32_t r)
{
    uint32_t h = 2166136261u ^ ui_kind[r], c, i;
    if (ui_kind[r] == 3u) {
        for (c = 0; c < 4u; c++) {
            h = (h ^ ui_valco[c]) * 16777619u;
            for (i = 0; i < 8u; i++) h = (h ^ (uint8_t)ui_val[c][i]) * 16777619u;
        }
        return h;
    }
    for (c = 0; c < (ui_kind[r] == 1u ? 15u : UW); c++) {
        h = (h ^ ui_ch[r][c]) * 16777619u;
        h = (h ^ ui_co[r][c]) * 16777619u;
    }
    if (!ui_kind[r]) h = ui_scope_hash(r, h);
    else if (ui_kind[r] == 1u && ui_bn_x >= 0) h = (h ^ (uint32_t)(ui_bn_x * 16 + (int32_t)ui_bn_ic + 1)) * 16777619u;
    return h;
}

/* draw the rows that changed (all: everything again). Returns how many strips went out */
static uint32_t ui_flush(int all)
{
    uint32_t r, c, n = 0;
    for (r = 0; r < UH; r++) {
        uint32_t h, kind = ui_kind[r];
        if (kind == 2u) continue;
        h = ui_hash(r);
        if (!all && h == ui_shown[r]) continue;
        ui_shown[r] = h;
        if (kind == 0u) {
            cv_begin(240, 16, C_BLACK);
            for (c = 0; c < UW; c++) {
                uint32_t ch = ui_ch[r][c], co = ui_co[r][c];
                if (co & K_INV) {
                    cv_rect((int32_t)c * 8, 0, 8, 16, ui_col[co & 15u]);
                    if (ch > 32u) ui_glyph(&FONT_S, (int32_t)c * 8, 0, ch, ui_iramp[co & 15u]);
                } else if (ch > 32u) ui_glyph(&FONT_S, (int32_t)c * 8, 0, ch, ui_ramp[co & 15u]);
            }
            ui_scope_draw(r);
            cv_blit(0, r * 16u);
        } else if (kind == 1u) {
            cv_begin(240, 32, C_BLACK);
            for (c = 0; c < 15u; c++)
                if (ui_ch[r][c] > 32u) ui_glyph(&FONT_L, (int32_t)c * 16, 0, ui_ch[r][c], ui_ramp[ui_co[r][c] & 15u]);
            if (ui_bn_x >= 0) { ui_band_top = 0; ui_band_h = 32; ui_exc_draw(ui_bn_ic, ui_bn_x, 30, 0, 0, 0, 2, ui_col[K_ACID]); }
            cv_blit(0, r * 16u);
            if (r + 1u < UH) ui_shown[r + 1u] = 0xFFFFFFFFu;
        } else {                                /* four values: big when they are short, else small */
            cv_begin(240, 32, C_BLACK);
            for (c = 0; c < 4u; c++) {
                const char *s = ui_val[c];
                uint32_t len = 0, big = 1, i;
                int32_t x = 8 + (int32_t)c * 56;
                while (s[len]) { if ((uint8_t)s[len] > 95u) big = 0; len++; }
                if (len > 3u) big = 0;
                for (i = 0; i < len; i++)
                    if (big) ui_glyph(&FONT_L, x + (int32_t)i * 16, 0, (uint8_t)s[i], ui_ramp[ui_valco[c] & 15u]);
                    else ui_glyph(&FONT_S, x + (int32_t)i * 8, 9, (uint8_t)s[i], ui_ramp[ui_valco[c] & 15u]);
            }
            cv_blit(0, r * 16u);
            if (r + 1u < UH) ui_shown[r + 1u] = 0xFFFFFFFFu;
        }
        n++;
    }
    return n;
}

/* ---- the field */
#include "pk_art.h"
static uint32_t st_norm, ui_strikes_seen;
static uint32_t ui_pick_t0;                     /* when the plectrum was last set going */
static int ui_pick_on, ui_pick_dir = 1;         /* swinging; and which way it went first */

static uint32_t ui_log2(uint32_t v) { uint32_t n = 0; while (v > 1u) { v >>= 1; n++; } return n; }

static void ui_art(uint32_t r0, uint32_t c0, const char *const *rows, uint32_t n, uint32_t col)
{
    uint32_t i;
    for (i = 0; i < n; i++) ui_put(r0 + i, c0, rows[i], col);
}

/* which drawing stands for the exciter set now: one for each TYPE, and air for a soft SCRAPE */
static uint32_t ui_exc_kind(void)
{
    uint32_t type = par[P_TYPE] < T_N ? par[P_TYPE] : T_PLUCK;
    return type == T_SCRAPE && par[P_HARD] < 64 ? IC_WIND : type;
}

/* rows y0 .. y0 + fh - 1: the string, the plectrum, the pickup, and Nessie while the string is still.
 * banner: they stay out of the way of the sound's picture and name */
static void ui_field(uint32_t y0, uint32_t fh, int banner)
{
    uint32_t vi = pk_focus % PK_NV, i, H = fh * 16u, mid = H / 2u;
    pk_voice_t *v = &pkv[vi];
    uint32_t N = v->N, energy = (uint32_t)v->energy;
    int32_t amp = 0, pickx, pux;
    int live = v->active && N >= 6u && N <= PK_NMAX && energy > 4096u;

    sc_r0 = y0; sc_rows = fh; sc_on = !banner;
    if (live) {
        /* The line is the string itself: the grid's points as the audio interrupt last set them aside for the
         * screen (once a frame, at a phase that creeps round the period: slow motion), joined up. */
        static int32_t D[SC_N];
        const int16_t *sn = v->snap[v->snap_i & 1u];
        int32_t pk = 1;
        amp = ((int32_t)ui_log2(energy) - 12) * (int32_t)(mid - 6u) / 9;
        if (amp > (int32_t)(mid - 6u)) amp = (int32_t)(mid - 6u);
        if (amp < 2) amp = 2;
        for (i = 0; i < SC_N; i++) {
            uint32_t pos = i * N * 256u / (SC_N - 1u), k = pos >> 8;
            int32_t y = k >= N ? 0 : sn[k] + (((sn[k + 1u] - sn[k]) * (int32_t)(pos & 255u)) >> 8);
            D[i] = y;
            if (y > pk) pk = y; else if (-y > pk) pk = -y;
        }
        st_norm = (uint32_t)pk > st_norm ? (uint32_t)pk : st_norm - (st_norm >> 4);   /* (the scale lets go slowly) */
        for (i = 0; i < SC_N; i++) {
            int32_t y = D[i] * amp / (int32_t)(st_norm + 1u);
            if (y > (int32_t)mid - 3) y = (int32_t)mid - 3; else if (y < 3 - (int32_t)mid) y = 3 - (int32_t)mid;
            sc_y[i] = (int16_t)((int32_t)mid - y);
        }
    } else {
        st_norm = 0;
        for (i = 0; i < SC_N; i++) sc_y[i] = (int16_t)mid;
    }
    sc_col = live ? K_ACID : K_MID;

    ns_step(live, !banner);                     /* Nessie: up while the line is still, gone while it moves */

    /* Whatever sets the string going stands over the PICK position, clear of the resting string, and never touches
     * the line. Which drawing follows TYPE: a hand with one finger out (PLUCK), a plectrum (PICK), a piano hammer (MALLET), a scraper, a bow, an
     * EBow; a soft SCRAPE (HARD under 64) is air, as in WINDHARP. The ones that strike are thrown to one side at
     * a note (the other side at the next, as a hand picks down and up) and swing to rest by the clock, not by
     * frames; a note while they swing starts them again. The ones that are held move for as long as the key is.
     * The pickup sits under the line at the PICKUP position, and is not there when PICKUP is OFF. */
    {
        uint32_t t;
        int held = v->active && v->gate;
        sc_ic = ui_exc_kind();
        if (pk_strikes != ui_strikes_seen) {
            ui_strikes_seen = pk_strikes; ui_pick_t0 = fm1_ms; ui_pick_dir = -ui_pick_dir;
            ui_pick_on = sc_ic <= IC_MALLET;
        }
        if (sc_ic > IC_MALLET) ui_pick_on = 0;
        t = fm1_ms - ui_pick_t0;
        pickx = (int32_t)par[P_PICK] * 240 / 254;
        sc_pick_x = pickx < 26 ? 26 : pickx > 214 ? 214 : pickx;
        sc_pick_y = (int32_t)mid - 10;
        sc_turn = 0; sc_dx = 0; sc_dy = 0; sc_ph = 0; sc_pick_lit = 0;
        if (ui_pick_on) {
            uint32_t k = t / 10u;
            if (k >= UI_SWING_N) ui_pick_on = 0;
            else {
                sc_turn = (sc_ic == IC_MALLET ? 1 : ui_pick_dir) * UI_SWING[k];
                if (sc_ic == IC_FINGER) sc_turn = (sc_turn * 2 + (sc_turn < 0 ? -2 : 2)) / 5;   /* (the hand is big: it flicks
                                                 * from the wrist like the plectrum, but only 12 degrees) */
                sc_pick_lit = 1;
            }
        } else if (held && sc_ic == IC_BOW) {   /* drawn along its own length, there and back in 1.3 s */
            static const int8_t TRI[16] = {0, 1, 3, 4, 5, 6, 6, 5, 4, 3, 1, 0, -2, -4, -5, -6};
            uint32_t k = t / 40u % 32u;
            sc_dx = k < 16u ? TRI[k] : -TRI[k - 16u]; sc_dy = sc_dx / 2;
            sc_pick_lit = 1;
        } else if (held && sc_ic == IC_SCRAPER) {   /* rasping: a pixel or two each way */
            static const int8_t RASP[6] = {0, 2, 3, 1, -2, -3};
            sc_dx = RASP[t / 40u % 6u]; sc_pick_lit = 1;
        } else if (held && sc_ic == IC_EBOW) { sc_ph = 1u + t / 120u % 3u; sc_pick_lit = 1; }
        else if (held && sc_ic == IC_WIND) { sc_ph = t / 80u % 8u; sc_pick_lit = 1; }
    }
    if (par[P_PICKUP] && !banner) {
        pux = (int32_t)(128u - (uint32_t)par[P_PICKUP]) * 240 / 256;
        sc_pu_x = pux < 20 ? 20 : pux > 220 ? 220 : pux;
        sc_pu_y = (int32_t)mid + 10;
    } else sc_pu_x = -1;
    if (banner) sc_pick_x = -1;
}
