/* SPDX-License-Identifier: GPL-3.0-only */
/* Lil Nessy's sound: a finite-difference string per voice, integers only.
 *
 * The string is a row of N + 1 points, both ends held, and every step of time each point is worked out from itself
 * and its neighbours one and two steps back: the explicit scheme for a stiff, lossy string that NESS's string codes
 * are built on (Bilbao, Numerical Sound Synthesis, ch. 7),
 *
 *   u+ = 2u - u-  +  lam2 D2 u  -  mu2 D4 u
 *
 * D2 and D4 the second and fourth differences along the string. lam2 is the tension (the pitch), mu2 the
 * stiffness (STIFF: the partials go sharp, as a real stiff string's do). It is stable while lam2 + 4 mu2 <= 1.
 * NESS's scheme carries the two losses in the same line (-2 sigma0 u_t + 2 sigma1 u_txx). Here they are split off
 * and applied every fourth step, for four steps at once: the string gives up a part of itself everywhere (DECAY,
 * RING) and is smoothed a little (BRIGHT: the loss that grows with frequency). That leaves one or two multiplies a
 * point in the step itself.
 *
 * What makes it cheap enough for this chip:
 *   - the grid is small. A voice runs at 1/2 .. 1/32 of the sample rate, whichever makes its string 16 .. 32
 *     intervals long, so a low note costs less than a high one, and has fewer partials: the grid has N - 1 modes
 *     and no more, up to half the voice's own rate (11 kHz at the most);
 *   - the voices share a budget of points a frame (pk_grid): a note struck into a full chord gets a coarser grid;
 *   - one multiply a point (two with stiffness), 32 x 32 -> 64 bit, and the losses a quarter of the time.
 *
 * What a slow voice needs at the end: its samples brought up to 44.1 kHz without the images of its partials, which lie
 * mirrored round every multiple of its own rate and belong to no string (pk_up2).
 *
 * What a grid cannot do: grow (but a string can be moved to another: pk_regrid, for the portamento). It is cut for the pitch at the moment a note is struck (the note, the peg, and room
 * for TWANG, VIB and an upward RANGE), with lam2 as near 1 as it will go. From there the string can only be
 * slackened: lam2 falls, the pitch with it, down to nothing. And a slack grid is not a long string: its upper
 * modes fall behind (mode p sits at asin(lam sin(p pi / 2N)), not at p times the first), so a bent note goes
 * hollow and bell-like. The fundamental is kept exact by solving that relation for lam2 (pk_lam2).
 *
 * On the grid the rest is what it is on a string: PICK is the point where it is plucked, struck, bowed; the output
 * is the force on the bridge (the slope at the first point, times what tension is left), or with PICKUP the
 * velocity under a pickup; BUZZ is a barrier the
 * first points meet; the bow is friction that sticks and slips; the EBow pushes the string the way it already moves.
 *
 * Everything here runs in the audio interrupt. The main loop writes par[] (bytes) and the few volatile words below. */
#pragma once
#include "pk_tables.h"

#define PK_NV 6u                                /* voices */
#define PK_NMAX 32u                             /* a string's intervals, at most */
#define PK_GN (PK_NMAX + 5u)                    /* points kept: -2 .. N + 2 */
#define PK_SUB 32u                              /* the control interval, frames */
#define PK_ONE 8388608                          /* a full strike's displacement: Q23 */
#define PK_Q30 1073741824
#define PK_UMAX (1 << 27)                       /* past this a string has blown up: it is cleared */
#define PK_ECHO_N 32768u                        /* the echo's lines, frames each (0.74 s) */

/* the sound's parameters, as the pages show them */
enum { P_DECAY, P_RING, P_BRIGHT, P_STIFF, P_TYPE, P_HARD, P_PICK, P_PICKUP, P_RATE, P_SHAPE, P_WIDTH, P_AMOUNT,
       P_RANGE, P_GLIDE, P_TWANG, P_VIB, P_BUZZ, P_DRIVE, P_ECHO, P_TIME, P_N };
enum { T_PLUCK, T_PICK, T_MALLET, T_SCRAPE, T_BOW, T_EBOW, T_N };
#define PK_RATES 20u                            /* P_RATE: 0 ONCE, 1..8 synced, 9..19 free */
#define PK_SHAPES 5u
#define PK_TIMES 6u
#define PK_RANGE0 60                            /* P_RANGE is kept + 60: 0..120 = -60..+60 semitones */

static volatile uint8_t par[P_N];               /* the main loop writes, the ISR reads */
static volatile int32_t pk_peg;                 /* the tuning peg (ALGORITHM): semitones, -60..+60 */
static volatile uint32_t pk_whammy;             /* REC held: the bend goes to RANGE */
static volatile uint32_t pk_quarter = 22080;    /* a quarter note in frames (the ISR sets it from the clock) */

typedef struct {
    int32_t ga[PK_GN], gb[PK_GN];               /* the string now and a step ago, turn about */
    uint32_t cur, N;                            /* which of the two is now; the grid's intervals */
    int32_t cl, dcl, cm, kd, ke;                /* lam2 (and its step a sample), mu2; the losses of four steps: Q30 */
    uint32_t kcnt;
    int32_t thr, xlp, xa;
    uint32_t lpick, lpu;                        /* the points of the exciter and of the pickup (0: the bridge) */
    /* the exciter */
    uint32_t wait, strike_left, strike_len, mph, minc;
    int32_t strike_amp, drive, sus, vb, fmax, eg;
    uint32_t env_ph, env_rnd, noise;
    /* pitch */
    int32_t pitch, pitch_to, ptop;              /* 1/4096 semitone (MIDI note << 12); ptop: what the grid was cut for */
    int32_t pg, prest, det;                     /* portamento: how far off its note the string still is (pitch << 8); the
                                                 * grid's cut without it; DETUNE's part of the pitch */
    int32_t drift, drift_to;
    uint32_t damp;                              /* struck while it sounded, on its way to another note: a hand on it */
    uint32_t P;                                 /* the period, Q16 voice samples (pk_ctl) */
    int32_t tw_a, tw_d;                         /* TWANG's envelope: risen so far (Q16), still to fall (Q28) */
    uint8_t note, gate, vel, divs, active, type, held, set;
    int32_t slack;                              /* the pitch now over the grid's own, Q16: 65536 taut, less as it is let down */
    uint32_t age;
    int32_t energy, o_prev, panl, panr;
    int32_t tail; uint32_t odivs, tdivs;        /* gone over to another rate: what is left on the old one's bus (pk_render) */
    /* for the screen: the string's shape, taken once a frame of the screen at a phase that creeps round the period */
    int32_t st_cnt;
    uint32_t st_T, snap_i;
    int16_t snap[2][PK_NMAX + 1u];
} pk_voice_t;

static pk_voice_t pkv[PK_NV];
static int16_t pk_echo_l[PK_ECHO_N] __attribute__((section(".pool")));
static int16_t pk_echo_r[PK_ECHO_N] __attribute__((section(".pool")));
static uint32_t pk_ages, pk_echo_w, pk_echo_t = 11025, pk_vib_ph, pk_vib_n, pk_rnd = 0x2545F491u;
static int32_t pk_bend, pk_dc_l, pk_dc_r, pk_dcx_l, pk_dcx_r;
static volatile int32_t pk_bend_now;            /* for the screen: the bend, 1/4096 semitone */
static volatile uint32_t pk_focus;              /* for the screen: the voice struck last */
static volatile uint32_t pk_env_now;            /* for the screen: the LOOP envelope's level, 0..255 */
static volatile uint32_t pk_strikes;            /* for the screen: counts strikes */
static volatile uint32_t pk_nv_lim = PK_NV;     /* voices in use: fewer when a render ran late (lilnessy.c app_audio) */

/* the EDIT pages' values, worked out by the main loop (lilnessy.c x_apply, tune_apply) */
static volatile uint32_t pk_vib_inc = 17140972u;    /* the vibrato's step a control interval: 5.5 Hz */
static volatile int32_t pk_tw_inc = 65536, pk_tw_k; /* TWANG's rise a control interval (Q16); its fall's coefficient (Q16;
                                                     * 0: it falls with the string's own level) */
static volatile uint32_t pk_poly = PK_NV;           /* VOICES */
static volatile int16_t pk_tune[12];                /* each pitch class away from equal temperament, 1/4096 semitone */
static volatile int32_t pk_det_amp;                 /* DETUNE: how far a voice may stray, 1/4096 semitone (0: not at all) */
static uint32_t pk_nv(void) { return pk_nv_lim < pk_poly ? pk_nv_lim : pk_poly; }

static uint32_t pk_udiv16(uint32_t num, uint32_t den)   /* (num << 16) / den without a 64-bit division; den < 2^24 */
{
    uint32_t q, r;
    if (!den) return 0xFFFFFFFFu;
    q = num / den; r = num % den;
    if (q > 0xFFFFu) return 0xFFFFFFFFu;
    q = q << 8 | (r << 8) / den; r = (r << 8) % den;
    q = q << 8 | (r << 8) / den;
    return q;
}

/* 2^(s / 12) in Q16 for s in 1/4096 semitone, -8 .. +8 octaves (kit_midi.h's pitch_q16, clamped) */
static uint32_t pk_exp2(int32_t s)
{
    if (s < -(96 << 12) + 1) s = -(96 << 12) + 1;
    if (s > (96 << 12) - 1) s = (96 << 12) - 1;
    return pitch_q16(s);
}

/* The tension for a pitch: g lam2 aside, the scheme's first mode sits where
 *   sin^2(pi / P) = lam2 s1 + 4 mu2 s1^2,   s1 = sin^2(pi / 2N),
 * P its period in steps. Solved for lam2 (Q30) the fundamental is exact on any grid, stiff or not; never below 0
 * (a stiff string has a lowest pitch: with no tension left it is a bar). P_q16: 12 .. 30000 steps. */
static int32_t pk_lam2(uint32_t N, uint32_t P_q16, uint32_t mu2)
{
    uint32_t x = pk_udiv16(52707179u, P_q16 >> 8);          /* pi / P, Q32 (pi 2^24 over P 2^8, then 16 more bits) */
    uint32_t x2 = (uint32_t)(((uint64_t)x * x) >> 32), x4 = (uint32_t)(((uint64_t)x2 * x2) >> 32);
    /* sin^2 x = x^2 (1 - x^2 / 3 + 2 x^4 / 45), x < 0.27 */
    uint32_t q = 0xFFFFFFFFu - x2 / 3u + x4 / 23u + x4 / 1035u;
    uint32_t sq = (uint32_t)(((uint64_t)x2 * q) >> 32);
    int64_t l = (int64_t)(((uint64_t)sq * PK_INVS1[N]) >> 18) - (int64_t)((((uint64_t)mu2 * PK_S1[N]) >> 30) * 4u);
    return l < 0 ? 0 : l > PK_Q30 ? PK_Q30 : (int32_t)l;
}

static int32_t *pk_now(pk_voice_t *v) { return (v->cur ? v->gb : v->ga) + 2; }
static int32_t *pk_was(pk_voice_t *v) { return (v->cur ? v->ga : v->gb) + 2; }

static void pk_clear(pk_voice_t *v)
{
    uint32_t i;
    for (i = 0; i < PK_GN; i++) v->ga[i] = v->gb[i] = 0;
    v->xlp = 0; v->set = 0;
}

/* The grid for a string whose highest pitch will be ptop: the rate (1 / 2^divs, never the full rate: half of it
 * carries the string to 11 kHz) that makes it 16 .. 32 intervals, then as many intervals as stay stable with the
 * stiffness set now. And the chip's time is shared out: what a string costs is its points times its rate, and if
 * with this one the strings sounding would cost more than PK_BUDGET, it gets the next rate down instead (half the
 * points at half the rate: a quarter of the work, and half the partials). A line alone is bright; the sixth note
 * of a chord is duller than the first. */
#define PK_BUDGET 28u                           /* points worked out per frame, all voices together */
static uint32_t pk_cost(const pk_voice_t *v) { return (v->N + (1u << v->divs) - 1u) >> v->divs; }
static void pk_grid(pk_voice_t *v, int32_t ptop)
{
    uint32_t P0 = (uint32_t)((6568497ull * pk_exp2(-(ptop - (69 << 12)))) >> 16), P, divs, N = 6, others = 0, i;
    uint32_t m2 = PK_M2[par[P_STIFF] & 127u];
    for (i = 0; i < PK_NV; i++) if (&pkv[i] != v && pkv[i].active) others += pk_cost(&pkv[i]);
    if (P0 < (24u << 16)) { P0 = 24u << 16; ptop = (93 << 12) + 3072; }   /* (1837 Hz: six intervals at half the rate) */
    for (divs = 1; divs <= 5u; divs++) {
        P = P0 >> divs;
        if (P >= (2u * PK_NMAX + 2u) << 16 && divs < 5u) continue;
        if (P > (30000u << 16)) P = 30000u << 16;
        N = P >> 17;
        if (N > PK_NMAX) N = PK_NMAX;
        for (; N > 6u; N--) {
            uint32_t mu2 = (uint32_t)(((uint64_t)m2 * N * N) >> 10);
            if ((int64_t)pk_lam2(N, P, mu2) + 4 * (int64_t)mu2 <= (int64_t)(PK_Q30 / 100) * 98) break;
        }
        if (N < 6u) N = 6;
        if (others + ((N + (1u << divs) - 1u) >> divs) <= PK_BUDGET || N <= 8u) break;
    }
    if (divs > 5u) divs = 5;
    if (N != v->N || divs != v->divs) pk_clear(v);   /* (another grid: what still sounded on the old one is gone) */
    v->N = N; v->divs = (uint8_t)divs; v->ptop = ptop;
}

static int32_t pk_sin(uint32_t ph)              /* a full cycle over 2^32 -> -32767..32767 */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

/* P_RATE -> the LOOP envelope's cycle in frames (0: it runs once) */
static uint32_t pk_loop_frames(uint32_t rate)
{
    static const uint16_t SYNC_NUM[8] = {96, 48, 24, 12, 8, 6, 4, 3};   /* 1/1 1/2 1/4 1/8 1/8T 1/16 1/16T 1/32: 24ths of a quarter */
    static const uint32_t FREE[11] = {88200, 44100, 22050, 14700, 11025, 7350, 5513, 3675, 2756, 1838, 1378};
    if (!rate) return 0;
    if (rate <= 8u) return pk_quarter * SYNC_NUM[rate - 1u] / 24u;
    return FREE[rate > 19u ? 10u : rate - 9u];
}

/* the LOOP envelope at phase ph (a cycle over 2^32), 0..256 */
static uint32_t pk_env(pk_voice_t *v, uint32_t ph)
{
    uint32_t width = ((uint32_t)par[P_WIDTH] + 1u) << 25;   /* 1/128 .. the whole cycle */
    uint32_t t, e;
    if (!width) width = 0xFFFFFFFFu;
    if (ph >= width) return 0;
    t = (ph >> 8) / (width >> 16);              /* 0..255 through the envelope */
    if (t > 255u) t = 255u;
    switch (par[P_SHAPE]) {
    case 0: e = ((255u - t) * (255u - t)) >> 8; break;         /* \  a pluck's decay */
    case 1: e = (t * t) >> 8; break;                           /* /  a swell */
    case 2: e = t < 128u ? t * 2u : (255u - t) * 2u; break;    /* ^  */
    case 3: e = 256u; break;                                   /* [] a gate */
    default: e = (((255u - t) * (255u - t)) >> 8) * (64u + (v->env_rnd & 191u)) >> 8; break;   /* ?  decays of any size */
    }
    return e > 256u ? 256u : e;
}

/* how far above its note a string may be asked to go while it sounds: TWANG, VIB, an upward RANGE */
static int32_t pk_room(void)
{
    int32_t range = (int32_t)par[P_RANGE] - PK_RANGE0;
    return (int32_t)par[P_TWANG] * 387 + (int32_t)par[P_VIB] * 64 + (range > 0 ? range * 4096 : 0);
}

/* A sounding string goes over to another grid with its shape and its motion: both read off between the old points
 * (a cubic through four of them, mirrored past the ends as the string is), the motion rescaled to the new step.
 * This is how a string that glides down stays bright, and how one can be taken up at all. */
static int32_t pk_between(const int32_t *a, int32_t N, uint32_t pos)   /* pos: Q16, 0 < pos < N */
{
    int32_t k = (int32_t)(pos >> 16), t = (int32_t)(pos & 65535u) >> 1;                       /* Q15 */
    int32_t p0 = k ? a[k - 1] : -a[1], p1 = a[k], p2 = a[k + 1], p3 = k + 2 <= N ? a[k + 2] : -a[N - 1];
    int32_t c1 = (p2 - p0) >> 1, c2 = p0 - 2 * p1 - (p1 >> 1) + 2 * p2 - (p3 >> 1), c3 = ((p3 - p0) >> 1) + p1 - p2 + ((p1 - p2) >> 1);
    int32_t y = c2 + (int32_t)(((int64_t)c3 * t) >> 15);
    y = c1 + (int32_t)(((int64_t)y * t) >> 15);
    return p1 + (int32_t)(((int64_t)y * t) >> 15);
}
static void pk_regrid(pk_voice_t *v, int32_t ptop)
{
    static int32_t a[2][PK_NMAX + 1u];
    int32_t *u = pk_now(v), *w = pk_was(v), xlp = v->xlp, N0 = (int32_t)v->N, l, k, sh = v->divs;
    if (N0 < 6) { pk_grid(v, ptop); return; }
    for (l = 0; l <= N0; l++) { a[0][l] = u[l]; a[1][l] = w[l]; }
    a[0][0] = a[1][0] = a[0][N0] = a[1][N0] = 0;
    pk_grid(v, ptop);
    if ((int32_t)v->N == N0 && v->divs == sh) return;
    v->xlp = xlp;
    if ((int32_t)v->N * 4 < N0 * 3)             /* far fewer points: what they could not hold is taken off first */
        for (k = 0; k < 2; k++) {
            int32_t prev = 0;
            for (l = 1; l < N0; l++) { int32_t c = a[k][l]; a[k][l] = (prev + 2 * c + a[k][l + 1]) >> 2; prev = c; }
        }
    sh = (int32_t)v->divs - sh;
    for (l = 1; l < (int32_t)v->N; l++) {
        uint32_t pos = ((uint32_t)(l * N0) << 16) / v->N;
        int32_t y = pk_between(a[0], N0, pos), d = y - pk_between(a[1], N0, pos);
        u[l] = y; w[l] = y - (sh > 0 ? d * (1 << sh) : d >> -sh);
    }
}

/* a note starts on voice v (ISR). slide: the string is not struck again, only slackened to the new pitch; a slide
 * to a pitch above what its grid was cut for cannot be done, and is a new note */
static void pk_strike(pk_voice_t *v, uint32_t note, uint32_t vel, uint32_t wait, int slide)
{
    uint32_t type = par[P_TYPE] < T_N ? par[P_TYPE] : T_PLUCK;
    /* Portamento. MONO: every note comes from where the string was, legato or not. With more voices, a note that takes
     * a sounding string away from another: always when VOICES is under 6, at 6 only one whose key is still down (there
     * the strings left to ring are taken all the time) */
    int sounds = v->active && v->energy > 4096;
    int glide = v->note < 128u && par[P_GLIDE]
             && (pk_poly == 1u || (sounds && v->note != note && (v->gate || pk_poly < PK_NV)));
    int32_t from = v->pitch + (v->pg >> 8), top;
    v->note = (uint8_t)note; v->vel = (uint8_t)vel; v->gate = 1; v->held = 1;
    v->age = ++pk_ages;
    v->pitch_to = ((int32_t)note << 12) + pk_tune[note % 12u];
    if (slide && v->active && v->energy > 4096 && v->pitch_to + pk_bend <= v->ptop) return;
    if (!v->active) { v->N = 0; v->energy = 0; }
    v->active = 1;
    v->pitch = v->pitch_to;
    v->type = (uint8_t)type;
    v->pg = glide ? (from - v->pitch) * 256 : 0;
    v->prest = v->pitch + pk_bend + pk_room() + v->det + (pk_det_amp * 5 >> 3);   /* (room for DETUNE to wander) */
    top = v->prest + (v->pg > 0 ? v->pg >> 8 : 0);
    if (glide && sounds) { pk_regrid(v, top); v->damp = type < T_SCRAPE; }
    else { pk_grid(v, top); v->damp = 0; }
    if (v->pg <= 0) v->prest = v->ptop;
    else if (v->prest > (93 << 12) + 3072) v->prest = (93 << 12) + 3072;   /* (as pk_grid) */
    v->wait = wait >> v->divs;
    v->strike_len = 0; v->strike_left = 1;      /* (the length is set when the wait is over: pk_ctl) */
    v->strike_amp = (int32_t)(vel * vel) * 4;   /* 127 -> 64516: Q16 */
    v->tw_a = pk_tw_inc >= 65536 ? 65536 : 0; v->tw_d = 1 << 28;
    v->env_ph = 0; v->env_rnd = pk_rnd = pk_rnd * 1664525u + 1013904223u;
    v->panl = 256 - (int32_t)((note * 29u) % 96u);   /* each note has its place between the speakers */
    v->panr = 160 + (int32_t)((note * 29u) % 96u);
    pk_focus = (uint32_t)(v - pkv);
    pk_strikes++;
}

static void pk_note_on(uint32_t note, uint32_t vel, uint32_t wait, int slide)
{
    static uint32_t last;
    uint32_t i, k, n = pk_nv(), pick = 0, best = 0xFFFFFFFFu;
    if (note > 127u || !vel) return;
    if (slide) {                                /* the voice that sounded last takes the new pitch */
        for (i = 0; i < PK_NV; i++)
            if (pkv[i].active && pkv[i].age == pk_ages) { pk_strike(&pkv[i], note, vel, wait, 1); return; }
    }
    for (k = 0; k < n; k++) {                   /* the same note, else the quietest free one, else the oldest */
        i = pk_det_amp ? (last + 1u + k) % n : k;   /* (detuned, the strings take turns, the same key
                                                 * again included: each has its own tuning) */
        uint32_t score = pkv[i].note == note && pkv[i].active && (pkv[i].gate || !pk_det_amp) ? 0u
                       : pkv[i].gate ? 0x80000000u + (pkv[i].age & 0x3FFFFFFFu)
                       : 1u + ((uint32_t)pkv[i].energy >> 4);
        if (score < best) { best = score; pick = i; }
    }
    last = pick;
    pk_strike(&pkv[pick], note, vel, wait, 0);
}
static void pk_note_off(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < PK_NV; i++)
        if (pkv[i].note == note) pkv[i].gate = 0;
}
static void pk_all_off(void)
{
    uint32_t i;
    for (i = 0; i < PK_NV; i++) pkv[i].gate = 0;
}

/* PLUCK and PICK: the string is let go from where a finger or a plectrum held it, a triangle with its corner at
 * the PICK point. Added to the string now and a step ago alike it is a shape at rest, on top of whatever still
 * sounds. A finger is round (HARD: how round); a plectrum leaves the corner sharp. Its height is that of a given
 * force: less near an end. */
static void pk_pluck(pk_voice_t *v)
{
    static int32_t sh[PK_NMAX + 1u];
    int32_t *u = pk_now(v), *w = pk_was(v);
    uint32_t N = v->N, lp = v->lpick, l, k, passes = v->type == T_PLUCK ? 1u + ((127u - (uint32_t)par[P_HARD]) >> 4) : 0u;
    int32_t A = (int32_t)(((int64_t)PK_ONE * v->strike_amp) >> 16);
    A = A / (int32_t)(N * N) * (int32_t)(4u * lp * (N - lp));
    for (l = 0; l <= N; l++) sh[l] = l <= lp ? A / (int32_t)lp * (int32_t)l : A / (int32_t)(N - lp) * (int32_t)(N - l);
    for (k = 0; k < passes; k++) {
        int32_t prev = 0;
        for (l = 1; l < N; l++) { int32_t c = sh[l]; sh[l] = (prev + 2 * c + sh[l + 1u]) >> 2; prev = c; }
    }
    for (l = 1; l < N; l++) { u[l] += sh[l]; w[l] += sh[l]; }
}

/* once per control interval and voice: the pitch -> the tension; the losses; the exciter's level */
static void pk_ctl(pk_voice_t *v, int32_t bend, int32_t vib, uint32_t loop_inc)
{
    uint32_t P, N = v->N, nv = PK_SUB >> v->divs, type = v->type, mu2, d0, k;
    int32_t p, d, lam2 = 0, nu, clt;
    uint32_t e_now = 256, looping = loop_inc != 0u;

    /* pitch: the note (gliding to a slid one), the bend, the vibrato, TWANG (a hard pluck stretches the string);
     * never above what the grid was cut for */
    d = v->pitch_to - v->pitch;
    if (d) { int32_t s = (int32_t)(((int64_t)d * PK_GLIDE[par[P_GLIDE] > 100u ? 100u : par[P_GLIDE]]) >> 16); v->pitch += s ? s : d; }
    p = v->pitch + (v->pg >> 8) + v->det + bend + vib;
    if (par[P_TWANG]) {
        int32_t e8 = v->energy >> 15;
        if (e8 > 256) e8 = 256;
        e8 <<= 4;                               /* (Q12) */
        if (!v->wait) {
            v->tw_a = v->tw_a + pk_tw_inc > 65536 ? 65536 : v->tw_a + pk_tw_inc;
            if (pk_tw_k) {                      /* its own fall, from the strike's force, once it has risen */
                e8 = ((v->tw_d >> 16) * (v->strike_amp >> 4)) >> 12;
                if (v->tw_a == 65536) v->tw_d -= (int32_t)(((int64_t)v->tw_d * pk_tw_k) >> 16);
            }
        }
        e8 = (e8 * (v->tw_a >> 4)) >> 12;
        p += ((int32_t)par[P_TWANG] * 387 * e8) >> 12;
    }
    if (p > v->ptop) p = v->ptop;
    d = p - (v->pg >> 8) - v->prest;            /* (a glide is not a bend: the bridge does not feel it) */
    v->slack = (int32_t)pk_exp2(d > 0 ? 0 : d);
    P = (uint32_t)((6568497ull * pk_exp2(-(p - (69 << 12)))) >> 16);   /* 44100 / 440 * 2^16, in frames */
    P >>= v->divs;
    if (P > (30000u << 16)) P = 30000u << 16;
    if (P < (12u << 16)) P = 12u << 16;         /* (six intervals: the least a grid is cut to) */
    v->P = P;

    /* DECAY, and RING once the key is up. A string that has all but died is let go of quickly: below that level
     * the arithmetic's own rounding would keep it humming */
    d0 = PK_D0[par[P_DECAY] & 127u];
    if (!v->gate && par[P_RING] < 127u && PK_DR[par[P_RING]] > d0) d0 = PK_DR[par[P_RING]];
    d0 <<= v->divs;                             /* (a step of this voice is 2^divs frames) */
    if (v->energy < 3000 && !(v->gate && type >= T_SCRAPE)) d0 += 0x00A00000u;
    if (d0 > 0x20000000u) d0 = 0x20000000u;
    v->ke = (int32_t)d0;                        /* four steps of it: d0 is Q32, so as Q30 it is 4 d0 */

    /* BRIGHT: nu = 2 sigma1 k / h^2, the same loss in a second at every rate; four steps of it move a point
     * 2 nu of the way to its neighbours' mean (never more than a fifth: beyond that it would not be a loss) */
    nu = (int32_t)(PK_NU[par[P_BRIGHT] & 127u] >> v->divs);
    v->kd = nu > PK_Q30 / 10 ? PK_Q30 / 5 : 2 * nu;

    /* STIFF, and the tension for this pitch. If they do not fit together any more (the knob turned while the
     * string sounds), the stiffness gives way */
    mu2 = (uint32_t)(((uint64_t)PK_M2[par[P_STIFF] & 127u] * N * N) >> 10);
    for (k = 0; k < 12u; k++) {
        lam2 = pk_lam2(N, P, mu2);
        if ((int64_t)lam2 + 4 * (int64_t)mu2 <= (int64_t)(PK_Q30 / 100) * 99) break;
        mu2 = mu2 > 4096u ? mu2 - (mu2 >> 2) : 0u;
    }
    if (lam2 > (PK_Q30 / 100) * 99) lam2 = (PK_Q30 / 100) * 99;
    clt = lam2;
    v->cm = (int32_t)mu2;
    if (!v->set) { v->cl = clt; v->set = 1; }
    v->dcl = (clt - v->cl) / (int32_t)nv;

    /* the exciter's level this interval: the LOOP envelope, and what is held (SCRAPE, BOW, EBOW) */
    if (looping && v->gate && !v->wait) {
        uint32_t before = v->env_ph;
        e_now = pk_env(v, v->env_ph);
        v->env_ph += loop_inc;
        if (v->env_ph < before) v->env_rnd = v->env_rnd * 1664525u + 1013904223u;   /* the next cycle */
    } else if (!looping && v->gate && !v->wait) {
        /* ONCE: the envelope runs through a single time, WIDTH is its length (10 ms .. 2.5 s) */
        uint32_t inc = 4294967295u / (14u + (uint32_t)par[P_WIDTH] * 27u);
        e_now = v->env_ph == 0xFFFFFFFFu ? 0u : pk_env(v, v->env_ph);
        v->env_ph = v->env_ph > 0xFFFFFFFFu - inc ? 0xFFFFFFFFu : v->env_ph + inc;
        if (type >= T_SCRAPE) e_now = 256;      /* what is held (the bow, the feedback) stays for as long as the key */
    } else e_now = 0;
    if ((uint32_t)(v - pkv) == pk_focus) pk_env_now = e_now > 255u ? 255u : e_now;

    v->lpick = (N * (uint32_t)par[P_PICK] + 127u) / 254u;
    if (v->lpick < 1u) v->lpick = 1;
    if (v->lpick > N - 1u) v->lpick = N - 1u;
    v->lpu = par[P_PICKUP] ? (N * (128u - (uint32_t)par[P_PICKUP]) + 128u) >> 8 : 0u;
    if (par[P_PICKUP] && v->lpu < 1u) v->lpu = 1;
    if (v->lpu > N - 1u) v->lpu = N - 1u;
    {
        int32_t amt = looping ? (int32_t)par[P_AMOUNT] : 127, want = 0;
        int32_t lvl = (int32_t)(((int64_t)e_now * amt * v->strike_amp) >> 15);   /* Q16: 65536 at full */
        if (lvl > 65536) lvl = 65536;
        v->vb = 0; v->fmax = 0; v->eg = 0;
        if (type == T_SCRAPE) want = (int32_t)(((int64_t)lvl * (4000 + (int32_t)(d0 >> 13))) >> 16);
        else if (type == T_BOW) {
            /* the bow: its speed (the level), and how hard it is pressed (HARD): what friction can hold */
            int32_t full = (int32_t)(33000000u / (N * N) * v->lpick);
            v->vb = (int32_t)(((int64_t)full * lvl) >> 16);
            v->fmax = v->vb * (3 + (int32_t)par[P_HARD] / 16) / 4;
        } else if (type == T_EBOW) {
            /* the EBow pushes the string the way it moves, less as the string nears the level asked for and
             * against it beyond: the level holds itself */
            int32_t target = (int32_t)(((int64_t)(PK_ONE / 2) * lvl) >> 16), e = v->energy;
            if (v->gate && target > 4096) {
                int32_t r = e >= 2 * target ? -65536 : ((target - e) / (target >> 8)) << 8;   /* Q16 */
                v->eg = (r * 3) >> 6;           /* up to 0.047 of the velocity a step */
            }
            want = v->gate ? 3000 : 0;          /* (a breath of noise: something to push) */
        } else {
            want = (int32_t)(((int64_t)e_now * (int32_t)par[P_AMOUNT] * 170) >> 8);
            if (!looping) want = (want * (int32_t)par[P_AMOUNT]) >> 7;   /* ONCE: a noise tail under the strike */
            want = (int32_t)(((int64_t)want * v->strike_amp) >> 16);
        }
        /* a slack string gives way to whatever pushes it: what drives it lets up as it is let down */
        want = (int32_t)(((int64_t)want * v->slack) >> 16);
        v->vb = (int32_t)(((int64_t)v->vb * v->slack) >> 16);
        v->fmax = (int32_t)(((int64_t)v->fmax * v->slack) >> 16);
        v->sus += (want - v->sus) >> 1;
        v->drive = v->sus;
    }

    /* BUZZ: how near the string a barrier stands by the bridge */
    if (par[P_BUZZ]) {
        uint32_t b = par[P_BUZZ], base = (uint32_t)(PK_ONE * 2) / N >> (b >> 5);
        v->thr = (int32_t)(base - ((base >> 1) * (b & 31u) >> 5));
    } else v->thr = 0x7FFFFFFF;
    {                                           /* HARD follows the pitch a little: a high string is not plucked duller */
        int32_t h = (int32_t)par[P_HARD] + ((p >> 12) - 57);
        v->xa = PK_XA[h < 0 ? 0 : h > 127 ? 127 : h];
    }
    /* the screen's look at the string: every 40 ms or so, a whole number of periods and 1/64 of one later */
    {
        uint32_t f40 = (1764u << 16) >> v->divs;
        v->st_T = P < f40 ? f40 / P * P + (P >> 6) : f40;
    }

    /* the strike begins when its wait is over: its length depends on the period */
    if (!v->wait && v->strike_left && !v->strike_len) {
        uint32_t Pi = P >> 16, n;
        if (v->damp) {                          /* a finger stops half of what still rang */
            int32_t *u = pk_now(v), *w = pk_was(v);
            for (n = 1; n < N; n++) { u[n] >>= 1; w[n] >>= 1; }
            v->damp = 0;
        }
        if (type == T_PICK) { pk_pluck(v); n = Pi / 14u + 1u; }
        else if (type == T_MALLET) n = 3u + (Pi * (160u - (uint32_t)par[P_HARD])) / 400u;
        else if (type == T_PLUCK) { pk_pluck(v); n = 1; }
        else n = Pi / 4u + 4u;                  /* the held kinds: a short breath to start from */
        if (n > 3000u) n = 3000u;
        v->strike_len = v->strike_left = n;
        v->mph = 0; v->minc = 4294967295u / n;
    }
}

/* one control interval of one voice: nv = 32 >> divs steps into tmp[] (Q23) */
static void pk_run(pk_voice_t *v, int32_t *tmp)
{
    uint32_t nv = PK_SUB >> v->divs, i, type = v->type;
    int32_t l, N = (int32_t)v->N, lp = (int32_t)v->lpick, lpu = (int32_t)v->lpu;   /* (signed: l - 2 is an index) */
    int32_t cl = v->cl, dcl = v->dcl, cm = v->cm, thr = v->thr;
    int32_t xlp = v->xlp, xa = v->xa, drive = v->drive, peak = 0, samp = v->strike_amp;
    uint32_t noise = v->noise ? v->noise : 0x1234567u;
    int32_t slack = v->slack;
    int blown = 0;

    for (i = 0; i < nv; i++) {
        int32_t *u = pk_now(v), *w = pk_was(v), x = 0, n, o, was_lp;
        noise = noise * 1664525u + 1013904223u;
        n = (int32_t)noise >> 10;               /* +-2^21 */
        if (v->wait) v->wait--;
        else if (v->strike_left && v->strike_len) {
            if (type == T_PICK) x = (int32_t)(((int64_t)n * samp) >> 17);            /* the plectrum's click */
            else if (type == T_MALLET) {        /* a raised cosine of force: all of it together is one full strike */
                x = (int32_t)(((int64_t)(32768 - pk_sin(v->mph + 0x40000000u)) * samp) >> 9) / (int32_t)v->strike_len;
                x = x * (par[P_HARD] < 96u ? 128 - (int32_t)par[P_HARD] : 24) / 32;   /* (a soft one is slow: it needs more behind it) */
                v->mph += v->minc;
            } else if (type != T_PLUCK) x = (int32_t)(((int64_t)n * samp) >> 18);
            v->strike_left--;
        }
        if (drive && type != T_BOW) x += (int32_t)(((int64_t)n * drive) >> 16);
        xlp += (int32_t)(((int64_t)(x - xlp) * xa) >> 15);

        /* a step of the string, written over the step before last. Past each held end the string is taken to
         * mirror itself (no bending there: a hinge, not a clamp) */
        cl += dcl;
        u[-1] = -u[1]; u[N + 1] = -u[N - 1];
        was_lp = w[lp];
        if (cm) {
            for (l = 1; l < N; l++) {
                int32_t c = u[l], s1 = u[l + 1] + u[l - 1], d2 = s1 - 2 * c, d4 = u[l + 2] + u[l - 2] - 4 * s1 + 6 * c;
                w[l] = 2 * c - w[l] + (int32_t)(((int64_t)cl * d2 - (int64_t)cm * d4 + (1 << 29)) >> 30);
            }
        } else {
            for (l = 1; l < N; l++) {
                int32_t c = u[l], d2 = u[l + 1] + u[l - 1] - 2 * c;
                w[l] = 2 * c - w[l] + (int32_t)(((int64_t)cl * d2 + (1 << 29)) >> 30);
            }
        }
        /* The losses, every fourth step and for four steps at once, on the string now and a step ago alike: each
         * point gives up a part of itself (DECAY, RING) and moves a little towards the mean of its neighbours
         * (BRIGHT: that takes most from the shortest waves). What is taken is rounded by chance, not down, or a
         * quiet string would stop losing anything and hum for ever. */
        if (!(++v->kcnt & 3u)) {
            int32_t kd = v->kd, ke = v->ke, k, *a = w;
            uint32_t r = noise;
            for (k = 0; k < 2; k++, a = u) {
                int32_t prev = 0;
                for (l = 1; l < N; l++) {
                    int32_t c = a[l], d2 = prev + a[l + 1] - 2 * c;
                    r = r * 1664525u + 1013904223u;
                    a[l] = c + (int32_t)(((int64_t)kd * d2 - (int64_t)ke * c + (int64_t)(r >> 2)) >> 30);
                    prev = c;
                }
            }
        }
        /* what acts on the string at the PICK point: the exciter's force; the bow; the EBow */
        w[lp] += xlp;
        if (v->vb) {
            /* friction in two states. The force that would carry the point along at the bow's speed: if the bow
             * can hold that much it sticks, the point goes with it; if not it slips, dragged by a fifth of it */
            int32_t need = u[lp] + v->vb - w[lp], fmax = v->fmax;
            if (need <= fmax && need >= -fmax) w[lp] += need;
            else w[lp] += need > 0 ? fmax / 5 : -fmax / 5;
        }
        if (v->eg)                              /* (the velocity between a step behind and about now: neither sharpens nor flattens) */
            w[lp] += (int32_t)(((int64_t)(2 * (w[lp] - u[lp]) + (w[lp] - was_lp)) * v->eg) >> 18);
        if (w[1] > thr) w[1] = thr + ((w[1] - thr) >> 1);          /* BUZZ: a slope the first two points lean on */
        if (thr < 0x3FFFFFFF && w[2] > 2 * thr) w[2] = 2 * thr + ((w[2] - 2 * thr) >> 1);
        if (w[lp] > PK_UMAX || w[lp] < -PK_UMAX || w[1] > PK_UMAX || w[1] < -PK_UMAX) blown = 1;
        v->cur ^= 1u;                           /* (w is the string now) */

        /* heard: the force on the bridge (the slope there), or the velocity under the pickup */
        o = lpu ? w[lpu] - u[lpu] : (int32_t)(((int64_t)w[1] * slack) >> 16);   /* (the bridge feels tension times slope) */
        o = (int32_t)(((int64_t)o * N) >> 3);
        tmp[i] = o;
        if (o < 0) o = -o;
        if (o > peak) peak = o;

        v->st_cnt -= 65536;
        if (v->st_cnt < 0) {
            int16_t *sn = v->snap[v->snap_i ^ 1u];
            for (l = 0; l <= N; l++) { int32_t y = w[l] >> 11; sn[l] = (int16_t)(y > 32767 ? 32767 : y < -32767 ? -32767 : y); }
            v->snap_i ^= 1u;
            v->st_cnt += (int32_t)v->st_T;
        }
    }
    v->cl = cl; v->xlp = xlp; v->noise = noise;
    peak = peak > 0x1FFFFFFF ? 0x3FFFFFFF : peak * 2;
    if (peak > v->energy) v->energy = peak;
    else v->energy += (peak - v->energy) >> 3;
    if (blown) { pk_clear(v); v->energy = 0; }
    if (!v->gate && !v->strike_left && v->energy < 600 && !v->drive) {   /* it has rung out: costs nothing from here */
        v->active = 0; v->energy = 0; v->sus = 0; v->N = 0;
        pk_clear(v);
        for (l = 0; l <= (int32_t)PK_NMAX; l++) v->snap[0][l] = v->snap[1][l] = 0;
    }
}

/* From the voices' rates to the output's. Voices of one rate are summed on a bus; from the slowest up, each bus is
 * doubled in rate and added to the next. Up to 0.10 a voice's samples were joined by straight lines, which leaves the
 * images of its partials standing: a string at 11025 Hz put a tone at 11025 - f and 11025 + f for each partial f,
 * going down when the note goes up. Here a half-band filter takes them out: two chains of three all-passes (PK_HB),
 * which cost six multiplies an input sample and channel, however many voices there are. After it (1 2 1) / 4: the roll-off
 * that the straight lines had below half the voice's rate, exactly, so the sounds keep the tone they were made with. */
#define PK_BUSMAX (1 << 26)                     /* (the output clips at 1 << 24: room for the all-passes to overshoot) */
typedef struct { int32_t x[2][4], z[2]; } pk_hb_t;
static pk_hb_t pk_hb[6][2];                     /* [the rate, 1 / 2^k][left, right] */
static int32_t pk_bus[6][2u * PK_SUB];          /* [0] is the output's */
static uint8_t pk_bus_on[6];                    /* control intervals a bus still has something to say */

static void pk_up2(pk_hb_t *h, const int32_t *in, int32_t *out, uint32_t n)   /* n frames; both interleaved L R */
{
    int32_t z0 = h->z[0], z1 = h->z[1];
    uint32_t i, c;
    for (i = 0; i < n; i++) {
        int32_t y[2], x = in[2u * i];
        if (x > PK_BUSMAX) x = PK_BUSMAX; else if (x < -PK_BUSMAX) x = -PK_BUSMAX;
        for (c = 0; c < 2u; c++) {              /* y = x1 + a (x - y1), three times over; an output is the next one's input */
            int32_t *s = h->x[c], a = x, b;
            b = s[0] + (int32_t)(((int64_t)(a - s[1]) * PK_HB[c] + (1 << 29)) >> 30); s[0] = a; a = b;
            b = s[1] + (int32_t)(((int64_t)(a - s[2]) * PK_HB[c + 2u] + (1 << 29)) >> 30); s[1] = a; a = b;
            b = s[2] + (int32_t)(((int64_t)(a - s[3]) * PK_HB[c + 4u] + (1 << 29)) >> 30); s[2] = a; s[3] = b;
            y[c] = b;
        }
        out[4u * i] += (y[0] + 2 * z1 + z0) >> 2;
        out[4u * i + 2u] += (y[1] + 2 * y[0] + z1) >> 2;
        z0 = y[0]; z1 = y[1];
    }
    h->z[0] = z0; h->z[1] = z1;
}

static int pk_quiet(void)
{
    uint32_t i;
    for (i = 0; i < PK_NV; i++) if (pkv[i].active) return 0;
    return 1;
}

static void pk_init(void)
{
    uint32_t i;
    for (i = 0; i < PK_NV; i++) pkv[i].note = 255;
}

/* n frames (a multiple of PK_SUB) added to out (L R, Q15) */
static void pk_render(int32_t *out, uint32_t n, int32_t vol_q15)
{
    static int32_t tmp[PK_SUB];
    int32_t *mix = pk_bus[0];
    uint32_t f, i, vi, loop_frames = pk_loop_frames(par[P_RATE]);
    uint32_t loop_inc = loop_frames ? (4294967295u / loop_frames) * PK_SUB : 0u;
    static const uint8_t TIME24[PK_TIMES] = {6, 8, 12, 18, 24, 36};   /* 1/16 1/8T 1/8 1/8D 1/4 1/4D: 24ths of a quarter */
    uint32_t echo_to = pk_quarter * TIME24[par[P_TIME] < PK_TIMES ? par[P_TIME] : 2u] / 24u;
    int32_t send = (int32_t)par[P_ECHO] * 2, fb = par[P_ECHO] ? 60 + (int32_t)par[P_ECHO] : 0;
    int32_t gain = 256 + (int32_t)par[P_DRIVE] * 14;
    if (echo_to > PK_ECHO_N - 2u) echo_to = PK_ECHO_N - 2u;
    if (echo_to < 64u) echo_to = 64u;

    for (f = 0; f < n; f += PK_SUB) {
        int32_t target, vib, k;
        /* the bend: the peg, the whammy, the MIDI wheel; GLIDE slews it */
        {
            int32_t range = (int32_t)par[P_RANGE] - PK_RANGE0, wheel = range < 0 ? -range : range;
            if (!wheel) wheel = 2;
            target = pk_peg * 4096 + (pk_whammy ? range * 4096 : 0) + ((midi_bend * wheel) >> 1);
            k = (int32_t)PK_GLIDE[par[P_GLIDE] & 127u];
            vib = target - pk_bend;
            if (vib > -8 && vib < 8) pk_bend = target;
            else { int32_t s = (int32_t)(((int64_t)vib * k) >> 16); pk_bend += s ? s : (vib > 0 ? 1 : -1); }
            pk_bend_now = pk_bend;
        }
        pk_vib_ph += pk_vib_inc; pk_vib_n++;
        vib = (pk_sin(pk_vib_ph) * ((int32_t)par[P_VIB] * 2 + (int32_t)midi_mod)) >> 10;   /* VIB 127 alone: +-2 semitones */

        /* the portamento's speed: GLIDE too, but slower over its lower half (28 ms at 30, 2.5 s at 127; 0 is none) */
        k = par[P_GLIDE] ? (int32_t)PK_GLIDE[32u + (uint32_t)(par[P_GLIDE] & 127u) * 95u / 127u] : 65536;
        for (vi = 0; vi < 6u; vi++) for (i = 0; i < 2u * (PK_SUB >> vi); i++) pk_bus[vi][i] = 0;
        for (vi = 0; vi < PK_NV; vi++) {
            pk_voice_t *v = &pkv[vi];
            uint32_t nv;
            int32_t *bus, prev, pl, pr;
            /* DETUNE: each string is off by an amount of its own, and wanders round it (a new place to go to every
             * 0.7 s, reached slowly). The first string is true, so MONO is in tune but for the wandering */
            if (pk_det_amp) {
                static const int8_t OWN[PK_NV] = {0, -64, 78, -100, 46, 40};   /* percent; they add up to nothing */
                if (!((pk_vib_n + vi * 171u) & 1023u)) {
                    pk_rnd = pk_rnd * 1664525u + 1013904223u;
                    v->drift_to = (int32_t)pk_rnd >> 16;
                }
                v->drift += (v->drift_to - v->drift) >> 8;
                v->det = pk_det_amp * OWN[vi] * 7 / 1000 + pk_det_amp * (v->drift >> 5) * 3 / 10240;
            } else v->det = 0;
            if (!v->active) continue;
            if (vi >= pk_nv()) { v->gate = 0; v->strike_left = 0; v->drive = v->sus = 0; v->energy = 0; }   /* (over the limit: it ends here) */
            if (v->pg) {
                int32_t dg = (int32_t)(((int64_t)v->pg * k) >> 16);
                v->pg = dg ? v->pg - dg : 0;
            }
            {                                   /* gliding down: a finer grid every two semitones, and the note's own at the end */
                int32_t need = v->prest + (v->pg > 0 ? v->pg >> 8 : 0), over = v->ptop - need;
                if (!v->wait && !v->strike_left && (over > 8192 || (over > 128 && v->pg < 65536))) pk_regrid(v, need);
            }
            pk_ctl(v, pk_bend, vib, loop_inc);
            pk_run(v, tmp);
            pl = v->panl; pr = v->panr;
            /* On another grid the voice may be at another rate, on another bus, and those are not equally late. What it
             * last said dies away on the old one, and is taken off the new one: neither starts nor ends with a step */
            if (v->divs != v->odivs) {
                v->tail = v->odivs ? v->o_prev : 0; v->tdivs = v->odivs; v->odivs = v->divs;
            }
            nv = PK_SUB >> v->divs; bus = pk_bus[v->divs]; prev = tmp[nv - 1u];
            if (v->tail) {
                int32_t to = v->tail > 512 || v->tail < -512 ? v->tail / 4 : 0, d = v->tail - to, *old = pk_bus[v->tdivs];
                uint32_t sh = 5u - v->tdivs;
                for (i = 0; i < PK_SUB >> v->tdivs; i++) {
                    int32_t o = (v->tail - (d >> sh) * (int32_t)(i + 1u)) >> 9;
                    old[2u * i] += o * pl; old[2u * i + 1u] += o * pr;
                }
                for (i = 0, sh = 5u - v->divs; i < nv; i++) tmp[i] -= v->tail - (d >> sh) * (int32_t)(i + 1u);
                v->tail = to; pk_bus_on[v->tdivs] = 255;
            }
            for (i = 0; i < nv; i++) {
                int32_t o = tmp[i] >> 9;
                bus[2u * i] += o * pl; bus[2u * i + 1u] += o * pr;
            }
            pk_bus_on[v->divs] = 255;
            v->o_prev = prev;
        }
        for (i = 5; i; i--) {                   /* the slowest bus first; one that has gone quiet costs nothing */
            if (!pk_bus_on[i]) continue;
            pk_up2(&pk_hb[i][0], pk_bus[i], pk_bus[i - 1u], PK_SUB >> i);
            pk_up2(&pk_hb[i][1], pk_bus[i] + 1, pk_bus[i - 1u] + 1, PK_SUB >> i);
            if (i > 1u) pk_bus_on[i - 1u] = 255;
            if (!--pk_bus_on[i]) {
                static const pk_hb_t NONE;
                pk_hb[i][0] = pk_hb[i][1] = NONE;
            }
        }

        for (i = 0; i < PK_SUB; i++) {          /* the sum: DC out, DRIVE into a soft clip, the echo */
            int32_t l = mix[2u * i] >> 7, r = mix[2u * i + 1u] >> 7, el, er, t;   /* Q15-ish: one voice's strike ~ +-8000 */
            if (l > 131071) l = 131071; else if (l < -131071) l = -131071;
            if (r > 131071) r = 131071; else if (r < -131071) r = -131071;
            pk_dc_l += ((l - pk_dcx_l) << 12) - (pk_dc_l >> 10); pk_dcx_l = l; l = pk_dc_l >> 12;   /* (Q12 inside: it settles to 0) */
            pk_dc_r += ((r - pk_dcx_r) << 12) - (pk_dc_r >> 10); pk_dcx_r = r; r = pk_dc_r >> 12;
            l = (int32_t)(((int64_t)l * gain) >> 8); r = (int32_t)(((int64_t)r * gain) >> 8);
            if (l > 32767) l = 32767; else if (l < -32767) l = -32767;
            if (r > 32767) r = 32767; else if (r < -32767) r = -32767;
            l = (3 * l - (((l * l) >> 15) * l >> 15)) >> 1;   /* 1.5 x - 0.5 x^3 */
            r = (3 * r - (((r * r) >> 15) * r >> 15)) >> 1;
            if (pk_echo_t < echo_to) pk_echo_t++; else if (pk_echo_t > echo_to) pk_echo_t--;   /* (the tape speeds up or slows) */
            el = pk_echo_l[(pk_echo_w - pk_echo_t) & (PK_ECHO_N - 1u)];
            er = pk_echo_r[(pk_echo_w - pk_echo_t) & (PK_ECHO_N - 1u)];
            t = (((l + r) >> 1) * send >> 8) + (er * fb >> 8);
            pk_echo_l[pk_echo_w & (PK_ECHO_N - 1u)] = (int16_t)(t > 32767 ? 32767 : t < -32767 ? -32767 : t);
            t = el * fb >> 8;
            pk_echo_r[pk_echo_w & (PK_ECHO_N - 1u)] = (int16_t)(t > 32767 ? 32767 : t < -32767 ? -32767 : t);
            pk_echo_w++;
            l += el; r += er;
            out[2u * (f + i)] += (l * (vol_q15 >> 3)) >> 12;
            out[2u * (f + i) + 1u] += (r * (vol_q15 >> 3)) >> 12;
        }
    }
}
