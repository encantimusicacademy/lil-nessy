/* SPDX-License-Identifier: GPL-3.0-only */
/* Nessie. The string is her loch, and she comes up at its quiet end only while the line is still. The moment it moves
 * she goes under it, all of her, and nothing of her is drawn until it has been still again for NS_CALM ms.
 *
 * She is line art two pixels wide, as thick as the string, black inside so that what is in front hides what is behind.
 * Her head is a small drawing (side or front, its eyes and mouth apart); her neck and her humps are worked out from a
 * few numbers, so that she can stretch, breathe and swallow. While nothing happens she breathes and blinks, and every
 * few seconds does one of her acts (NS_LOOK ..); left alone for NS_BED ms she falls asleep, until a button or a knob
 * wakes her. When the tempo runs over a still string she bobs on the beat instead.
 *
 * Main loop only. pk_ui.h includes this after its line drawing; ui_field calls ns_step once a frame. */
#pragma once

#define NS_CALM 700u                            /* ms the line has to be still before she looks out */
#define NS_DIVE 120                             /* ms from all of her up to none */
#define NS_RISE 900
#define NS_BED 45000u
#define NS_TALL 60                              /* pixels under the line at which nothing of her shows */
#define NS_X0 138                               /* everything of hers is right of this column */

enum { NS_REST, NS_LOOK, NS_SING, NS_FISH, NS_ROLL, NS_PEEK, NS_TAIL, NS_YAWN, NS_ACTS, NS_SLEEP = NS_ACTS };
static const uint16_t NS_LEN[NS_ACTS] = {0, 3600, 3400, 2900, 2400, 3800, 1800, 2000};
enum { NE_OPEN, NE_SHUT, NE_GLAD };
enum { NF_LEFT, NF_FRONT, NF_RIGHT };

/* a cell is 2 x 2 pixels. '#' lit, '-' black, '.' nothing; E and e the eye's upper and lower half, c its corners */
#define NS_HH 10
static const char *const NS_SIDE[NS_HH] = {
    "......#..#....",
    "...########...",
    ".##--------#..",
    "#-----EE----#.",
    "#----ceec---#.",
    "#-----------#.",
    "#---#-------#.",
    "####--------#.",
    ".#---------#..",
    "..######---#.."};
static const char *const NS_SIDE_OPEN[NS_HH] = {
    "......#..#....",
    "...########...",
    ".##--------#..",
    "#-----EE----#.",
    "#----ceec---#.",
    "####--------#.",
    "...##-------#.",
    ".###--------#.",
    ".#---------#..",
    "..######---#.."};
static const char *const NS_FRONT[NS_HH] = {
    "....#....#....",
    "...########...",
    ".##--------##.",
    "#------------#",
    "#--EE----EE--#",
    "#-ceec--ceec-#",
    "#------------#",
    "#-----##-----#",
    ".##--------##.",
    "...########..."};
static const char *const NS_NOTE[6] = {"..##.", "..#.#", "..#..", "..#..", "###..", "###.."};
static const char *const NS_ZED[4] = {"####", "..#.", ".#..", "####"};
static const char *const NS_FISHY[5] = {"..###..#", ".#---###", "#-#---#.", ".#---###", "..###..#"};
static const uint8_t NS_ARC[17] = {64, 64, 64, 63, 62, 61, 59, 58, 55, 53, 50, 46, 42, 37, 31, 22, 0};  /* 64 sqrt(1 - (i/16)^2) */

typedef struct {                                /* one frame of her, in pixels over the line */
    int16_t sink;                               /* how far she is under */
    int16_t hx, hy;                             /* the top of the neck */
    int16_t h1, h2, tail;                       /* the humps' and the tail's heights */
    int16_t lean;                               /* how far the tail's tip is bent over */
    int16_t face, eye, mouth, gulp;             /* gulp: how high the swallowed fish is in the neck, or -1 */
    int16_t what, wx, wy, w2x, w2y;             /* beside her: 1 a note, 2 a z, 3 a fish; 1 and 2 may be two */
} ns_pose_t;
static ns_pose_t ns;
static uint32_t ns_on, ns_sum;                  /* any of her to draw; the frame's hash */
static uint32_t ns_poke_t;                      /* when a button or a knob was last touched */

static int ns_dive;                             /* going under: the screen draws every 20 ms */

static uint32_t ns_rand(void) { static uint32_t s = 0x2F6E2B1u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static int32_t ns_sin(uint32_t ph)              /* a turn is 256; -64 .. 64 (two parabolas) */
{
    int32_t x = (int32_t)(ph & 127u), y = x * (128 - x) / 64;
    return ph & 128u ? -y : y;
}
static int32_t ns_ease(uint32_t t, uint32_t t0, uint32_t t1)   /* 0 .. 256, slow at both ends */
{
    int32_t x = t <= t0 ? 0 : t >= t1 ? 256 : (int32_t)((t - t0) * 256u / (t1 - t0));
    return x * x / 256 * (768 - 2 * x) / 256;
}
static int32_t ns_there(uint32_t t, uint32_t a, uint32_t b, uint32_t ms)   /* goes to 256 at a, is back at 0 at b + ms */
{
    return ns_ease(t, a, a + ms) - ns_ease(t, b, b + ms);
}

/* once a frame: `moving` is whether the line is; `shown` whether the field is on the screen */
static void ns_step(int moving, int shown)
{
    static uint32_t t_last, t_still, t_up, t_act, t_next, t_blink, act, done;
    static int32_t sink = NS_TALL * 256;
    uint32_t now = fm1_ms, dt = now - t_last, t, i;
    int32_t br;
    t_last = now;
    if (dt > 100u) dt = 100u;
    if (moving || !shown) t_still = now;
    if (!shown) sink = NS_TALL * 256;
    ns_dive = 0;
    if (now - t_still < NS_CALM) {              /* under, and quickly: eyes shut, whatever she was doing dropped */
        sink += (int32_t)dt * (NS_TALL * 256 / NS_DIVE);
        act = NS_REST; t_up = 0;
        if (sink >= NS_TALL * 256) { sink = NS_TALL * 256; ns_on = 0; ns_sum = 0; return; }
        ns.sink = (int16_t)(sink / 256); ns.eye = NE_SHUT; ns.mouth = 0; ns.what = 0; ns.gulp = -1;
        ns_dive = 1;
        goto sum;
    }
    if (!t_up) {                                /* coming up */
        t_up = now; t_act = now; t_next = now + 1800u; t_blink = now + 1500u; ns_poke_t = now;
    }
    if (sink > 0) {
        int32_t e = 256 - (int32_t)((now - t_up >= NS_RISE ? NS_RISE : now - t_up) * 256u / NS_RISE);
        sink = NS_TALL * (e * e / 256);         /* fast, then slower */
    }

    /* what she does */
    if (act == NS_SLEEP && now - ns_poke_t < 1000u) { act = NS_REST; t_act = now; t_next = now + 1500u; t_blink = now + 200u; }
    if (act != NS_REST && act != NS_SLEEP && now - t_act >= NS_LEN[act]) {
        act = NS_REST; t_act = now; t_next = now + 1000u + ns_rand() % 2200u;
    }
    if (clk_run) { if (act != NS_REST) { act = NS_REST; t_act = now; } t_next = now + 1500u; ns_poke_t = now; }
    if (act == NS_REST && (int32_t)(now - t_next) >= 0) {
        t_act = now;
        if (now - ns_poke_t > NS_BED) act = NS_SLEEP;
        else {                                  /* (each of them once before any comes again) */
            if (done == (1u << NS_ACTS) - 2u) done = 0;
            do act = 1u + ns_rand() % (NS_ACTS - 1u); while (done >> act & 1u);
            done |= 1u << act;
        }
    }
    t = now - t_act;

    /* at rest: breathing, the far hump a little after the near one; the neck leans with it */
    br = ns_sin(now / 13u);
    ns.sink = (int16_t)(sink / 256);
    ns.hx = (int16_t)(164 + ns_sin(now / 26u) / 24);
    ns.hy = (int16_t)(20 + br / 40);
    ns.h1 = (int16_t)(14 + br / 30);
    ns.h2 = (int16_t)(9 + ns_sin(now / 13u - 40u) / 30);
    ns.tail = (int16_t)(4 + ns_sin(now / 9u) / 24);
    ns.lean = (int16_t)(6 + ns_sin(now / 18u) / 32);
    ns.face = NF_LEFT; ns.eye = NE_OPEN; ns.mouth = 0; ns.gulp = -1; ns.what = 0;
    if ((int32_t)(now - t_blink) >= 0) {
        ns.eye = NE_SHUT;
        if (now - t_blink > 130u) t_blink = now + (ns_rand() % 4u ? 1600u + ns_rand() % 3200u : 160u);   /* (now and then twice) */
    }

    if (clk_run) {                              /* the beat: down with it, up again, side to side */
        uint32_t k = clk_tick % 48u, q = k % 24u;
        int32_t d = q < 3u ? (int32_t)q * 2 : q < 12u ? 6 - (int32_t)(q - 3u) * 6 / 9 : 0;
        ns.hy = (int16_t)(21 - d); ns.hx = (int16_t)(k < 24u ? 162 : 167);
        ns.h1 = (int16_t)(12 + d / 2); ns.h2 = (int16_t)(8 + d / 3); ns.tail = 6; ns.lean = (int16_t)(k < 24u ? -3 : 8);
        ns.eye = q < 12u ? NE_GLAD : ns.eye;
    }
    switch (act) {
    case NS_LOOK:                               /* at you, down the string's end, at you, and back */
        ns.face = t < 200u ? NF_LEFT : t < 1300u ? NF_FRONT : t < 2400u ? NF_RIGHT : t < 3400u ? NF_FRONT : NF_LEFT;
        ns.hx = (int16_t)(ns.hx + 4 * ns_there(t, 1200u, 2300u, 200u) / 256);
        ns.hy = (int16_t)(ns.hy + 4 * ns_there(t, 100u, 3200u, 250u) / 256);
        if (t >= 2700u && t < 3200u) ns.eye = NE_GLAD;
        break;
    case NS_SING:                               /* turned over her own back, two notes going up */
        ns.face = t < 150u || t > 3250u ? NF_FRONT : NF_RIGHT;
        ns.hy = (int16_t)(ns.hy + 2 * ns_there(t, 100u, 3000u, 200u) / 256);
        if (t >= 400u && t < 2900u) {
            ns.eye = NE_GLAD; ns.mouth = t / 350u % 2u == 1u;
            ns.hx = (int16_t)(ns.hx + ns_sin(t / 5u) / 24);
            ns.what = 1; ns.wx = ns.w2x = -1;
            if (t >= 500u && t < 1900u) { ns.wx = (int16_t)(192 + (t - 500u) / 80u + (uint32_t)(ns_sin(t / 4u) + 64) / 32u); ns.wy = (int16_t)(26 + (t - 500u) / 60u); }
            if (t >= 1500u) { ns.w2x = (int16_t)(202 + (t - 1500u) / 100u + (uint32_t)(ns_sin(t / 4u + 90u) + 64) / 32u); ns.w2y = (int16_t)(26 + (t - 1500u) / 60u); }
        }
        break;
    case NS_FISH:                               /* one jumps out behind her; she turns, snaps, swallows */
        ns.face = t < 150u ? NF_FRONT : t < 2100u ? NF_RIGHT : t < 2750u ? NF_FRONT : NF_LEFT;
        if (t >= 350u && t < 1150u) {
            int32_t x = (int32_t)(t - 350u) * 256 / 800;
            ns.what = 3; ns.w2x = -1;
            ns.wx = (int16_t)(220 - 38 * x / 256);
            ns.wy = (int16_t)(-8 + 33 * x / 256 + 88 * (x * (256 - x) / 256) / 256);
            ns.mouth = t >= 650u;
            ns.hy = (int16_t)(ns.hy + 3 * ns_ease(t, 650u, 1000u) / 256);
        } else if (t >= 1150u && t < 1900u) {   /* chewing */
            ns.eye = NE_GLAD; ns.hy = (int16_t)(ns.hy + 3 - (int32_t)(t / 125u % 2u) * 2);
        } else if (t >= 1900u) {
            ns.eye = t < 2700u ? NE_GLAD : ns.eye;
            if (t < 2500u) ns.gulp = (int16_t)(19 - (int32_t)(t - 1900u) / 30);
        }
        break;
    case NS_ROLL:                               /* a wave down her back, twice */
        i = (uint32_t)(ns_there(t, 0u, 2100u, 300u));
        br = ns_sin(t * 256u / 1200u);
        ns.hy = (int16_t)(ns.hy - (int32_t)i * br / 64 * 4 / 256);
        ns.h1 = (int16_t)(ns.h1 + (int32_t)i * ns_sin(t * 256u / 1200u - 50u) / 64 * 6 / 256);
        ns.h2 = (int16_t)(ns.h2 + (int32_t)i * ns_sin(t * 256u / 1200u - 100u) / 64 * 6 / 256);
        ns.tail = (int16_t)(ns.tail + (int32_t)i * ns_sin(t * 256u / 1200u - 150u) / 64 * 6 / 256);
        ns.hx = (int16_t)(ns.hx - (int32_t)i * 3 / 256);
        break;
    case NS_PEEK:                               /* down to the eyes, a look both ways, and up */
        ns.sink = (int16_t)(ns.sink + 29 * ns_there(t, 0u, 2900u, 500u) / 256);
        ns.face = t < 900u ? NF_LEFT : t < 1500u ? NF_FRONT : t < 2100u ? NF_RIGHT : t < 3300u ? NF_FRONT : NF_LEFT;
        if (t >= 2350u && t < 2480u) ns.eye = NE_SHUT;
        if (t >= 3000u && t < 3500u) ns.eye = NE_GLAD;
        break;
    case NS_TAIL:                               /* her tail up and flicked; she looks round at it */
        ns.face = t < 200u ? NF_FRONT : t < 1500u ? NF_RIGHT : NF_FRONT;
        i = (uint32_t)ns_there(t, 100u, 1400u, 200u);
        ns.tail = (int16_t)(ns.tail + (int32_t)i * 12 / 256);
        ns.lean = (int16_t)(ns.lean - (int32_t)i * (5 + ns_sin(t * 256u / 400u) * 7 / 64) / 256);
        break;
    case NS_YAWN:
        ns.hy = (int16_t)(ns.hy + 4 * ns_there(t, 200u, 1300u, 350u) / 256);
        ns.hx = (int16_t)(ns.hx + 3 * ns_there(t, 200u, 1300u, 350u) / 256);
        if (t >= 300u && t < 1600u) ns.eye = NE_SHUT;
        ns.mouth = t >= 400u && t < 1450u;
        break;
    case NS_SLEEP:                              /* her chin on the water, slow breath, a z now and then */
        br = ns_sin(now / 20u);
        i = (uint32_t)ns_ease(t, 0u, 1400u);
        ns.hy = (int16_t)(ns.hy - (int32_t)i * (ns.hy - 1) / 256);
        ns.hx = (int16_t)(ns.hx - (int32_t)i * (ns.hx - 164) / 256);
        ns.h1 = (int16_t)(12 + br / 24); ns.h2 = (int16_t)(8 + br / 32); ns.tail = 1;
        ns.eye = NE_SHUT;
        if (t > 2500u) {
            uint32_t a = (t - 2500u) % 5120u, b = (t - 2500u + 2560u) % 5120u;
            ns.what = 2; ns.wx = ns.w2x = -1;
            if (a < 3600u) { ns.wx = (int16_t)(180 + (int32_t)(a / 160u) + ns_sin(a / 8u) / 24); ns.wy = (int16_t)(22 + a / 110u); }
            if (b < 3600u && t > 5060u) { ns.w2x = (int16_t)(180 + (int32_t)(b / 160u) + ns_sin(b / 8u) / 24); ns.w2y = (int16_t)(22 + b / 110u); }
        }
        break;
    default: break;
    }
sum:
    ns_on = 1;
    {
        const int16_t *q = (const int16_t *)&ns;
        ns_sum = 2166136261u;
        for (i = 0; i < sizeof ns / sizeof *q; i++) ns_sum = (ns_sum ^ (uint16_t)q[i]) * 16777619u;
    }
}

/* ---- drawing: heights over the resting line; what is under the line is not drawn */
static int32_t ns_top, ns_wl;                   /* the strip's first line, the resting line's */
static void ns_dot(int32_t x, int32_t h, int lit)
{
    int32_t y = ns_wl - 1 - h + ns.sink;
    if (x >= NS_X0 && y >= ns_top && y < ns_top + 16 && y < ns_wl && y < ui_line_y(x)) cv_pset(x, y - ns_top, lit ? ui_col[K_ACID] : C_BLACK);
}
static void ns_sprite(const char *const *rows, int32_t n, int32_t x, int32_t h, int flip)   /* left edge; h: its lowest line */
{
    int32_t j, i, w = 0, k;
    while (rows[0][w]) w++;
    for (j = 0; j < n; j++) {
        int32_t y = ns_wl - 1 - (h + (n - j) * 2 - 1) + ns.sink;
        if (y + 1 < ns_top || y >= ns_top + 16) continue;
        for (i = 0; i < w; i++) {
            char c = rows[j][flip ? w - 1 - i : i];
            int lit = c == '#' || (c == 'E' && ns.eye != NE_SHUT) || (c == 'e' && ns.eye != NE_GLAD) || (c == 'c' && ns.eye != NE_OPEN);
            if (c == '.') continue;
            for (k = 0; k < 4; k++) ns_dot(x + i * 2 + (k & 1), h + (n - 1 - j) * 2 + (k >> 1), lit);
        }
    }
}
static void ns_hump(int32_t cx, int32_t w, int32_t h)
{
    int32_t x, y, a, ah, p;
    if (h < 2) return;
    for (x = -w; x <= w; x++) {
        a = (x < 0 ? -x : x) * 16; ah = h * (NS_ARC[a / w] + (a / w < 16 ? (NS_ARC[a / w + 1] - NS_ARC[a / w]) * (a % w) / w : 0)) / 64;
        a = ((x < 0 ? -x : x) + 1) * 16;        /* (down to where the next column begins: no gaps at the steep ends) */
        p = a / w >= 16 ? 0 : h * (NS_ARC[a / w] + (NS_ARC[a / w + 1] - NS_ARC[a / w]) * (a % w) / w) / 64;
        for (y = 0; y <= ah; y++) ns_dot(cx + x, y, y >= p - 1 || (x < 0 ? -x : x) >= w - 1);
    }
}
static int32_t ns_neck(int32_t y, int32_t *w)   /* the neck's middle and half its width at height y */
{
    int32_t H = ns.hy + 2 < 6 ? 6 : ns.hy + 2, t = y * 256 / H, u = 256 - t, s = t * t / 256 * (768 - 2 * t) / 256;
    *w = 5 + 6 * (u * u / 256 * u / 256) / 256;
    if (ns.gulp >= 0 && y - ns.gulp < 4 && ns.gulp - y < 4) *w += y - ns.gulp < 2 && ns.gulp - y < 2 ? 3 : 2;
    return 167 + (ns.hx - 167) * s / 256 + 5 * (t * u / 256) * 4 / 256;   /* (a swan's: out behind, and forward again) */
}
static void ns_draw(int32_t top, int32_t line)
{
    int32_t y, x, w0, w1, c0, c1, H = ns.hy + 2;
    if (!ns_on) return;
    ns_top = top; ns_wl = line;
    if (ns.what == 3) ns_sprite(NS_FISHY, 5, ns.wx, ns.wy, 0);      /* (it jumps from behind her) */
    H = ns.tail + 6;                            /* the tail: the tip of it, bent over */
    for (y = 0; y < H; y++) {
        c0 = 229 + ns.lean * y * y / (H * H); c1 = 229 + ns.lean * (y + 1) * (y + 1) / (H * H);
        w0 = 2 + 7 * (H - y) / H; w1 = c1 > c0 + 2 ? c1 : c0 + 2;
        for (x = c0; x < c0 + w0; x++) ns_dot(x, y, x < w1 || x >= c0 + w0 - 2);
    }
    H = ns.hy + 2;
    ns_hump(216, 9, ns.h2);
    ns_hump(191, 11, ns.h1);
    for (y = 0; H > 6 && y < H; y++) {          /* (asleep, her chin is on the water and there is no neck to see) */
        c0 = ns_neck(y, &w0); c1 = ns_neck(y + 1, &w1);
        for (x = c0 - w0; x < c0 + w0; x++) {
            int32_t l = c1 - w1 > c0 - w0 ? c1 - w1 : c0 - w0, r = c1 + w1 < c0 + w0 ? c1 + w1 : c0 + w0;
            ns_dot(x, y, x < l + 2 || x >= r - 2);
        }
    }
    if (ns.face == NF_FRONT) ns_sprite(NS_FRONT, NS_HH, ns.hx - 14, ns.hy, 0);
    else {
        int flip = ns.face == NF_RIGHT;
        ns_sprite(ns.mouth ? NS_SIDE_OPEN : NS_SIDE, NS_HH, flip ? ns.hx - 9 : ns.hx - 19, ns.hy, flip);
    }
    if (ns.what == 1 || ns.what == 2) {
        const char *const *q = ns.what == 1 ? NS_NOTE : NS_ZED;
        int32_t n = ns.what == 1 ? 6 : 4;
        if (ns.wx >= 0) ns_sprite(q, n, ns.wx, ns.wy, 0);
        if (ns.w2x >= 0) ns_sprite(q, n, ns.w2x, ns.w2y, 0);
    }
}
