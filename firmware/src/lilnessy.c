/* SPDX-License-Identifier: GPL-3.0-only */
/* Lil Nessy: a finite-difference string synth for the M-VAVE FM-1 (the same app round a waveguide string is Pluckd KS). Its screen is type, and one line: the string.
 * Built on Dinghy (zvenson), which stands on Felucca (Leo Kuroshita, Hügelton Instruments) and SLOOP (isod89).
 *
 *   keys        play the string, 6 voices (pk_string.h). OCT- OCT+ the octave
 *   PRESETS     the sound: 48 factory strings, 16 of your own (SAVE, PRESETS picks the place, SAVE again)
 *   ALGORITHM   the tuning peg: the whole instrument a semitone a click, -60 .. +60 (EDIT held: an octave a click)
 *   REC         the sequencer playing: record, on / off. The arp on: hold, on / off. Else, held: the whammy, a bend to
 *               RANGE at GLIDE's speed, back when let go; tapped: the peg back to 0
 *   EDIT        tapped: EDIT (VIB HZ, T.ATK, T.DEC, VOICES), then TUNING (JUST, TONIC, STYLE, DETUNE), then back
 *   SELECT      the tempo
 *   KNOB 1-4    the four values of the page (EDIT held: fine)
 *   HOME        STRING  DECAY RING BRIGHT STIFF        (HOME again: the field over the whole screen)
 *   SEL         PLUCK   TYPE HARD PICK PICKUP
 *   ENV         LOOP    RATE SHAPE WIDTH AMOUNT        the exciter's envelope, going round while a key is held
 *   LFO         BEND    RANGE GLIDE TWANG VIB
 *   FX          FX      BUZZ DRIVE ECHO TIME
 *   ARP         the arp's page (PRESET RATE OCT GATE); ARP again: on / off
 *   SEQ         the sequencer's page (PATTERN RATE LEN GATE); SEQ again: on / off. It plays with PLAY, the last key
 *               is its root. EDIT + a white key: that step on / off; with KNOB 1 turned: its note.
 *               EDIT + REC: an empty pattern
 *   GLO         GLOBAL  MIDI channel, SYNC, TEMPO, VIEW
 *   PLAY        the transport (a MIDI clock coming in leads)
 *   MIDI in     notes with velocity, pitch bend (RANGE), mod wheel (vibrato), sustain, CC 7, CC 20..39 = the 20
 *               values, program change = the sound. What the arp and the sequencer play goes out over USB
 *
 * Integers only (the chip has no FPU): docs/RULES.md. tests/host.c runs this file on a computer, web/ in a browser. */
#include <stdint.h>
#define APP_NAME "LIL NESSY"
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#include "platform.c"

static void pk_tick(uint32_t tick, uint32_t ofs, int running);
#define CLOCK_TICK(tick, ofs) pk_tick(tick, ofs, 1)
#include "kit_clock.h"

static void note_in(uint32_t on, uint32_t note, uint32_t vel);
static void cc_in(uint32_t n, uint32_t v);
static void program_in(uint32_t n);
static void panic_in(void);
#define MIDI_NOTE(on, note, vel) note_in(on, note, vel)
#define MIDI_CC(n, v) cc_in(n, v)
#define MIDI_PROGRAM(n) program_in(n)
#define MIDI_PANIC() panic_in()
#include "kit_midi.h"

#ifndef FM1_TICKS_PER_US
#define FM1_TICKS_PER_US 24u
#endif
#include "pk_string.h"
#include "pk_seq.h"
#include "pk_presets.h"

/* How long a render takes, for the GLOBAL page: the interrupt has 5.8 ms for its 256 frames (docs/RULES.md). When
 * renders keep running late a voice is given up, so the FM-1 crackles for a moment instead of stalling. */
#ifdef DINGHY_HOST
#define PK_TICKS() 0u
#else
#define PK_TICKS() fm1_ticks()
#endif
static volatile uint32_t cpu_us, cpu_peak;
static void app_audio(int32_t *out, uint32_t n)
{
    static uint32_t late;
    uint32_t t0 = PK_TICKS(), us;
    clock_audio(n);                             /* the transport: its ticks for this block (pk_tick) */
    pk_quarter = clock_quarter();
    pk_seq_audio(n, (int)clk_run);
    pk_render(out, n, midi_vol_q15());
    us = (PK_TICKS() - t0) / FM1_TICKS_PER_US;
    cpu_us = (cpu_us * 7u + us) / 8u;
    if (us > cpu_peak) cpu_peak = us;
    if (us > 4900u) { if (++late >= 3u && pk_nv_lim > 2u) { pk_nv_lim--; late = 0; } }
    else if (late) late--;
}

#include "kit_mirror.h"
#define BACKUP_TAG0 'P'
#define BACKUP_TAG1 'K'
#define BACKUP_STOP() (pk_ev_put(3, 0, 0), clock_stop())
#include "kit_backup.h"
#include "pk_ui.h"

/* the EDIT page's four values, kept with the sound like the other twenty */
enum { X_VIB, X_ATK, X_DEC, X_NV, X_N };        /* tenths of a Hz; PK_MS; PK_MS, 0 the string's own; voices */
static const uint8_t X_DEF[X_N] = {55, 0, 0, PK_NV}, X_MAX[X_N] = {200, 127, 127, PK_NV};

#define PK_NUPAT 16u                            /* patterns of your own: seq_preset PK_NPAT .. */

/* ---- what survives a power-off */
#define SET_VER 1u
static struct {
    uint8_t ver, oct, ch, tempo, sync_int, preset, view, edited;
    uint8_t arp_on, arp_preset, arp_ticks, arp_octs, arp_gate, seq_on, seq_preset, pad;
    uint8_t p[P_N];
    pk_pat_t pat;
    /* since 0.9 (a store from before ends here: set_load) */
    uint8_t x[X_N];                             /* the sound's EDIT values */
    uint8_t ji, tonic, style;                   /* TUNING: on, 0 C .. 11 B, which twelve ratios */
    pk_pat_t upat[PK_NUPAT];                    /* the USER patterns */
    uint8_t det;                                /* since 0.10: the sound's DETUNE */
} set;
#define SET_08 ((uint32_t)((uint8_t *)set.x - (uint8_t *)&set))   /* the store's length in 0.8, in 0.9 */
#define SET_09 ((uint32_t)(&set.det - (uint8_t *)&set))
static struct { uint8_t p[PK_NUSER][P_N], x[PK_NUSER][X_N], det[PK_NUSER]; } ub;   /* the user places (x since 0.9, det 0.10) */
#define user ub.p
static uint32_t dirty, user_dirty, t_change, banner_t, banner_on;   /* banner: the sound's picture and name, for a moment */

static void touch(void) { dirty = 1; t_change = fm1_ms; }

static void arp_apply(uint32_t i, int all)      /* the arp preset's pattern; all: its rate, octaves and gate too */
{
    const pk_arp_t *a = &PK_ARP[i % PK_NARP];
    pk_arp_mode = a->mode; pk_arp_swing = a->swing;
    pk_arp_rhythm = a->rhythm; pk_arp_accent = a->accent; pk_arp_octup = a->octup;
    if (all) { set.arp_ticks = a->ticks; set.arp_octs = a->octs; set.arp_gate = a->gate; }
    pk_arp_ticks = set.arp_ticks; pk_arp_octs = set.arp_octs; pk_arp_gate = set.arp_gate;
}
static void pat_apply(void)                     /* set.pat -> the one that plays, a byte at a time */
{
    uint32_t i;
    for (i = 0; i < 16u; i++) { pk_pat.note[i] = set.pat.note[i]; pk_pat.flag[i] = set.pat.flag[i]; }
    pk_pat.len = set.pat.len; pk_pat.ticks = set.pat.ticks; pk_pat.gate = set.pat.gate; pk_pat.swing = set.pat.swing;
}
static const uint8_t *preset_p(uint32_t i) { return i < PK_NFACT ? PK_FACT[i].p : user[(i - PK_NFACT) % PK_NUSER]; }
static void par_check(uint8_t *p)
{
    static const uint8_t MAX[P_N] = {127, 127, 127, 127, T_N - 1, 127, 127, 127, PK_RATES - 1, PK_SHAPES - 1, 127, 127,
                                     120, 127, 127, 127, 127, 127, 127, PK_TIMES - 1};
    uint32_t i;
    for (i = 0; i < P_N; i++) if (p[i] > MAX[i]) p[i] = MAX[i];
}
static void x_apply(void)                       /* the EDIT values, checked, and in the units the sound uses */
{
    uint32_t i;
    for (i = 0; i < X_N; i++) if (set.x[i] > X_MAX[i]) set.x[i] = X_MAX[i];
    if (!set.x[X_VIB]) set.x[X_VIB] = 1;
    if (!set.x[X_NV]) set.x[X_NV] = 1;
    pk_vib_inc = set.x[X_VIB] * 311654u;        /* 0.1 Hz: 2^32 * 32 / 441000 */
    pk_tw_inc = set.x[X_ATK] ? (int32_t)(47554u / PK_MS[set.x[X_ATK]] + 1u) : 65536;   /* 65536 * 0.7256 ms / T */
    /* down to a hundredth in the time shown: 1 - e^(-4.6 dt / T), its first two terms */
    if (set.x[X_DEC]) {
        uint32_t k = 218750u / PK_MS[set.x[X_DEC]];
        pk_tw_k = (int32_t)(k > 65535u ? 40000u : k - (k * (k >> 1) >> 16));
    } else pk_tw_k = 0;
    pk_poly = set.x[X_NV];
    if (set.det > 127u) set.det = 127;
    pk_det_amp = set.det ? (int32_t)(set.det * set.det * 4096u / 16129u) + 1 : 0;   /* up to a semitone, fine at first */
}
static void tune_apply(void)
{
    uint32_t i;
    set.ji &= 1u;
    if (set.tonic > 11u) set.tonic = 0;
    if (set.style >= PK_NJI) set.style = 0;
    for (i = 0; i < 12u; i++) pk_tune[i] = set.ji ? PK_JI[set.style][(i + 12u - set.tonic) % 12u] : 0;
}
static void upat_blank(uint32_t u)              /* sixteen rests, to be recorded into */
{
    uint32_t i;
    set.upat[u] = PK_PAT[0];
    for (i = 0; i < 16u; i++) { set.upat[u].note[i] = -128; set.upat[u].flag[i] = 0; }
}
static uint32_t upat_free(void)                 /* the first empty place (or, all full, the last one) */
{
    uint32_t u, i;
    for (u = 0; u + 1u < PK_NUPAT; u++) {
        for (i = 0; i < 16u; i++) if (set.upat[u].note[i] != -128) break;
        if (i == 16u) break;
    }
    return u;
}
static void pat_user(void)                      /* the pattern was changed: a factory one goes on as one of your own */
{
    if (set.seq_preset < PK_NPAT) set.seq_preset = (uint8_t)(PK_NPAT + upat_free());
    set.upat[set.seq_preset - PK_NPAT] = set.pat;
}
static void par_apply(void)
{
    uint32_t i;
    par_check(set.p);
    for (i = 0; i < P_N; i++) par[i] = set.p[i];
}
static void preset_load(uint32_t i)
{
    uint32_t k;
    const uint8_t *p;
    if (i >= PK_NFACT + PK_NUSER) i = 0;
    p = preset_p(i);
    set.preset = (uint8_t)i; set.edited = 0;
    pk_nv_lim = PK_NV; cpu_peak = 0;            /* (a sound may cost less than the one that ran late) */
    for (k = 0; k < P_N; k++) set.p[k] = p[k];
    for (k = 0; k < X_N; k++) set.x[k] = i < PK_NFACT ? X_DEF[k] : ub.x[(i - PK_NFACT) % PK_NUSER][k];
    set.det = i < PK_NFACT ? 0 : ub.det[(i - PK_NFACT) % PK_NUSER];
    par_apply(); x_apply();
    touch();
}
static void user_defaults(void)                 /* the user places start as copies of the first factory sounds */
{
    uint32_t i, k;
    for (i = 0; i < PK_NUSER; i++) {
        for (k = 0; k < P_N; k++) user[i][k] = PK_FACT[i % PK_NFACT].p[k];
        for (k = 0; k < X_N; k++) ub.x[i][k] = X_DEF[k];
        ub.det[i] = 0;
    }
}
static void set_defaults(void)
{
    uint32_t i;
    set.ver = SET_VER; set.oct = 0; set.ch = 0; set.tempo = 110; set.sync_int = 0; set.view = 0;
    set.arp_on = 0; set.arp_preset = 0; set.seq_on = 0; set.seq_preset = 0;
    set.ji = 0; set.tonic = 0; set.style = 0;
    set.pat = PK_PAT[0];
    for (i = 0; i < PK_NUPAT; i++) upat_blank(i);
    arp_apply(0, 1);
    preset_load(0);
}
static void set_load(void)
{
    uint32_t i;
    user_defaults();
    if (blob_load(0, &ub, sizeof ub)) {
        user_defaults();
        if (blob_load(0, &ub, sizeof ub.p + sizeof ub.x)) {     /* (0.9's: no DETUNE) */
            user_defaults();
            if (blob_load(0, user, sizeof user)) user_defaults();   /* (0.8's: the twenty values alone) */
        }
    }
    set_defaults();
    if (settings_load(&set, sizeof set) || set.ver != SET_VER) {
        set_defaults();
        if (!settings_load(&set, SET_09) && set.ver == SET_VER) set.det = 0;
        else {
            set_defaults();
            if (settings_load(&set, SET_08) || set.ver != SET_VER) set_defaults();
            else if (set.seq_preset == PK_NPAT) set.upat[0] = set.pat;   /* (the one USER pattern there was) */
        }
    }
    if ((int8_t)set.oct < -3 || (int8_t)set.oct > 3) set.oct = 0;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 110;
    if (set.preset >= PK_NFACT + PK_NUSER) set.preset = 0;
    if (set.arp_preset >= PK_NARP) set.arp_preset = 0;
    if (set.seq_preset >= PK_NPAT + PK_NUPAT) set.seq_preset = 0;
    if (!set.pat.len || set.pat.len > 16u) set.pat = PK_PAT[0];
    for (i = 0; i < PK_NUPAT; i++) if (!set.upat[i].len || set.upat[i].len > 16u || !set.upat[i].ticks) upat_blank(i);
    if (!set.arp_ticks) set.arp_ticks = 6;
    if (!set.arp_octs || set.arp_octs > 4u) set.arp_octs = 1;
    set.sync_int &= 1u; set.view &= 1u; set.arp_on &= 1u; set.seq_on &= 1u;
    par_apply(); x_apply(); tune_apply();
    arp_apply(set.arp_preset, 0);
}

/* ---- notes: the keys and MIDI in go to the ISR's queue; the keys' own notes also go out over USB */
static uint32_t last_note = 255;
static void note_in(uint32_t on, uint32_t note, uint32_t vel)
{
    pk_ev_put(on ? 1u : 2u, note, on ? vel : 0u);
    if (on) last_note = note;
}
static void panic_in(void) { pk_ev_put(3, 0, 0); }
static void cc_in(uint32_t n, uint32_t v)
{
    if (n >= 20u && n < 20u + P_N) {
        static const uint8_t MAX[P_N] = {127, 127, 127, 127, T_N - 1, 127, 127, 127, PK_RATES - 1, PK_SHAPES - 1, 127,
                                         127, 120, 127, 127, 127, 127, 127, 127, PK_TIMES - 1};
        uint32_t id = n - 20u;
        set.p[id] = (uint8_t)(v * MAX[id] / 127u);
        par[id] = set.p[id];
        set.edited = 1;
        touch();
    }
}
static void program_in(uint32_t n) { preset_load(n % (PK_NFACT + PK_NUSER)); banner_on = 1; banner_t = fm1_ms; }
static void key_event(uint32_t on, uint32_t note, uint32_t vel)   /* a panel key */
{
    if (note > 127u) return;
    if (!pk_arp_on && !(pk_seq_on && clk_run))
        midi_send((on ? 0x90u : 0x80u) | midi_out_ch(), note, on ? vel : 0u);
    mk_note(on, note, vel);
}

/* ---- pages */
enum { PG_STRING, PG_PLUCK, PG_LOOP, PG_BEND, PG_FX, PG_ARP, PG_SEQ, PG_GLO, PG_EDIT, PG_TUNE, PG_N };
static const char *const PG_NAME[PG_N] = {"STRING", "EXCITER", "LOOP", "BEND", "FX", "ARP", "SEQ", "GLOBAL", "EDIT", "TUNING"};
static const char *const P_NAME[P_N] = {"DECAY", "RING", "BRIGHT", "STIFF", "TYPE", "HARD", "PICK", "PICKUP", "RATE",
                                        "SHAPE", "WIDTH", "AMOUNT", "RANGE", "GLIDE", "TWANG", "VIB", "BUZZ", "DRIVE",
                                        "ECHO", "TIME"};
static const char *const TYPE_NAME[T_N] = {"PLUCK", "PICK", "MALLET", "SCRAPE", "BOW", "EBOW"};
static const char *const RATE_NAME[PK_RATES] = {"ONCE", "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32",
                                                "0.5Hz", "1Hz", "2Hz", "3Hz", "4Hz", "6Hz", "8Hz", "12Hz", "16Hz",
                                                "24Hz", "32Hz"};
static const char *const SHAPE_NAME[PK_SHAPES] = {"\\_", "_/", "/\\", "[]", "?\\"};
static const char *const TIME_NAME[PK_TIMES] = {"1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D"};
static const uint8_t ARP_TICKS[6] = {24, 12, 8, 6, 4, 3};
static const char *const TICK_NAME[6] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const uint8_t KNOB_COL[4] = {K_ACID, K_ICE, K_AMBER, K_HOT};
static uint32_t edit_t, edit_tap, edit_back;    /* EDIT went down when; alone so far; the page to go back to */
static uint32_t page, save_mode, save_slot, knob_touch = 9, knob_t, splash_done;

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
static char *put_u2(char *p, uint32_t v) { *p++ = (char)('0' + v / 10u % 10u); *p++ = (char)('0' + v % 10u); *p = 0; return p; }
static uint32_t tick_index(uint32_t ticks)
{
    uint32_t i;
    for (i = 0; i < 6u; i++) if (ARP_TICKS[i] == ticks) return i;
    return 3;
}
static const char *preset_name(uint32_t i, char *tmp)
{
    if (i < PK_NFACT) return PK_FACT[i].name;
    put_u2(put(tmp, "USER "), i - PK_NFACT + 1u);
    return tmp;
}

/* a sound value as the page shows it */
static void par_text(uint32_t id, char *s)
{
    uint32_t v = set.p[id];
    switch (id) {
    case P_TYPE: put(s, TYPE_NAME[v % T_N]); break;
    case P_RATE: put(s, RATE_NAME[v % PK_RATES]); break;
    case P_SHAPE: put(s, SHAPE_NAME[v % PK_SHAPES]); break;
    case P_TIME: put(s, TIME_NAME[v % PK_TIMES]); break;
    case P_RANGE: { int32_t r = (int32_t)v - PK_RANGE0; *s++ = r < 0 ? '-' : '+'; put_u(s, (uint32_t)(r < 0 ? -r : r)); break; }
    case P_DECAY: if (v == 127u) put(s, "INF"); else put_u(s, v); break;
    case P_RING: if (v == 127u) put(s, "OPEN"); else put_u(s, v); break;
    case P_PICKUP: if (!v) put(s, "OFF"); else put_u(s, v); break;
    default: put_u(s, v); break;
    }
}
static uint32_t par_max(uint32_t id)
{
    return id == P_TYPE ? T_N - 1u : id == P_RATE ? PK_RATES - 1u : id == P_SHAPE ? PK_SHAPES - 1u
         : id == P_TIME ? PK_TIMES - 1u : id == P_RANGE ? 120u : 127u;
}

static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *put_ms(char *p, uint32_t ms)       /* 87ms, 1.24s */
{
    if (ms < 1000u) return put(put_u(p, ms), "ms");
    p = put_u(p, ms / 1000u); *p++ = '.';
    return put(put_u2(p, ms % 1000u / 10u), "s");
}
static char *put_pat(char *p)                   /* BERLIN, USER 1 */
{
    if (set.seq_preset < PK_NPAT) return put(p, PK_PAT[set.seq_preset].name);
    return put_u(put(p, "USER "), set.seq_preset - PK_NPAT + 1u);
}

static uint32_t view_wide(void) { return set.view && page <= PG_FX; }

/* the whole screen into the grid (ui_flush draws what changed) */
static void draw(void)
{
    char s[40], tmp[12], *p;
    uint32_t i, r0, fh, icon, wide = view_wide();
    const char *name = preset_name(set.preset, tmp);
    int32_t bend = pk_bend_now;

    ui_clear();
    if (fm1_ms < 1600u && !splash_done) {       /* switching on: the maker's mark, the name, the version */
        sc_on = 0;
        ui_art(0, (UW - PK_LOGO_W) / 2u, PK_LOGO, PK_LOGO_H, K_PAPER);
        ui_put(14, 0, "LIL NESSY", K_ACID | K_INV);
        ui_put(14, 10, "finite diff", K_MID);
        ui_put_right(14, UW, APP_VER, K_MID);
        return;
    }
    splash_done = 1;
    /* the head: the name tag, the sound, the note or the bend */
    ui_put(0, 0, "LIL NESSY", K_ACID | K_INV);
    if (save_mode) {
        p = put(s, "SAVE>USER ");
        put_u2(p, save_slot + 1u);
        ui_put(0, 10, s, K_HOT);
        ui_put(0, 23, "SAVE=OK", K_MID);
    } else {
        p = put_u2(s, set.preset + 1u);
        *p++ = set.edited ? '*' : ' ';
        put(p, name);
        ui_put(0, 10, s, K_PAPER);
        if (bend > 40 || bend < -40) {
            uint32_t a = (uint32_t)(bend < 0 ? -bend : bend), st = a >> 12, d = ((a & 4095u) * 10u) >> 12;
            p = s; *p++ = bend < 0 ? '-' : '+'; p = put_u(p, st); *p++ = '.'; *p++ = (char)('0' + d); put(p, "st");
            ui_put_right(0, UW, s, K_HOT);
        } else if (last_note < 128u) {
            p = put(s, NN[last_note % 12u]);
            if (last_note >= 12u) { *p++ = (char)('0' + last_note / 12u - 1u); *p = 0; }
            ui_put_right(0, UW, s, K_MID);
        }
    }

    /* the field (or, for a moment after PRESETS, the sound's name in big type across it) */
    fh = wide ? 13u : 8u;
    icon = set.preset < PK_NFACT ? set.preset : PK_NFACT;
    ui_field(1, fh, (int)banner_on);
    ui_bn_x = -1;
    if (banner_on) {                            /* its picture, and under it the name in big type */
        uint32_t n = 0, c0, br = 1u + fh / 2u;
        while (name[n]) n++;
        c0 = n < 15u ? (15u - n) / 2u : 0u;
        ui_art(br - PK_ICON_H - 1u, (UW - PK_ICON_W) / 2u, PK_ICON[icon], PK_ICON_H, K_PAPER);
        ui_kind[br] = 1; ui_kind[br + 1u] = 2;
        for (i = 0; i < 15u; i++) { ui_ch[br][i] = ' '; ui_co[br][i] = K_ACID; }
        for (i = 0; i < n && c0 + i < 15u; i++) ui_ch[br][c0 + i] = (uint8_t)name[i];
        ui_bn_ic = ui_exc_kind();                /* beside the name, what sets it going: its drawing */
        ui_bn_x = (int32_t)((c0 + n) * 16u) + (ui_bn_ic == IC_BOW || ui_bn_ic == IC_WIND ? 30 : ui_bn_ic == IC_FINGER ? 18 : 22);
        if (ui_bn_x > 214) ui_bn_x = 214;        {                                       /* and under the name what sets it going: its exciter */
            const char *ty = TYPE_NAME[set.p[P_TYPE] % T_N];
            uint32_t tn = 0;
            while (ty[tn]) tn++;
            p = put(s, "[ "); p = put(p, ty); put(p, " ]");
            ui_put(br + 2u, (UW - (tn + 4u)) / 2u, s, K_AMBER);
        }
    }
    if (wide) {                                 /* the field over everything: only a line of what is being turned */
        if (knob_touch < 4u && fm1_ms - knob_t < 1500u) {
            uint32_t id = page * 4u + knob_touch;
            p = put(s, P_NAME[id]); *p++ = ' '; par_text(id, p);
            ui_put(14, 0, s, KNOB_COL[knob_touch]);
        } else {
            ui_put(14, 0, PG_NAME[page], K_MID);
            ui_put_right(14, UW, "HOME=PAGE", K_DIM);
        }
        return;
    }

    /* the rule under the field: the page's name, or what the page is about */
    r0 = 9;
    for (i = 0; i < UW; i++) ui_cell(r0, i, '-', K_DIM);
    if (page == PG_LOOP) {                      /* the envelope over one cycle, the place it is at */
        static const char LEV[] = " .:-=+*#";
        pk_voice_t fake;
        uint32_t w = (uint32_t)par[P_WIDTH] + 1u, now = pkv[pk_focus % PK_NV].env_ph >> 27;
        fake.env_rnd = 0x9E3779B9u;
        ui_put(r0, 0, "LOOP ", K_PAPER);
        for (i = 0; i < 24u; i++) {
            uint32_t e = pk_env(&fake, i * 178956970u);
            uint32_t live = par[P_RATE] && pkv[pk_focus % PK_NV].gate && i == (now * 24u) >> 5;
            (void)w;
            ui_cell(r0, 6u + i, LEV[e * 7u / 256u], live ? (K_HOT | K_INV) : K_HOT);
        }
    } else if (page == PG_SEQ || page == PG_ARP) {   /* the 16 steps */
        uint32_t seq = page == PG_SEQ, len = seq ? set.pat.len : 16u;
        uint32_t now = seq ? pk_seq_step : (pk_arp_beat ? (pk_arp_beat - 1u) & 15u : 255u);
        ui_put(r0, 0, seq ? (pk_rec ? "REC " : "SEQ ") : pk_hold ? "HOLD" : "ARP ", pk_rec | pk_hold ? K_HOT : K_PAPER);
        for (i = 0; i < 16u; i++) {
            uint32_t ch, col = K_AMBER;
            if (seq) {
                uint32_t f = set.pat.flag[i];
                ch = i >= len ? ' ' : set.pat.note[i] == -128 ? '.' : f & FS_ ? '~' : f & FT ? ':' : f & FA ? 'O' : 'o';
            } else ch = !(pk_arp_rhythm >> i & 1u) ? '.' : pk_arp_octup >> i & 1u ? '^' : pk_arp_accent >> i & 1u ? 'X' : 'x';
            if (i == now && (seq ? pk_seq_on && clk_run : pk_arp_on && pk_nheld)) col |= K_INV;
            ui_cell(r0, 5u + i + i / 4u, ch, col);
        }
    } else {
        p = put(s, "[ "); p = put(p, PG_NAME[page]); put(p, " ]");
        ui_put(r0, 1, s, K_PAPER);
        if (page == PG_GLO) {                   /* how busy the audio interrupt is, and the voices it is allowed */
            p = put(s, " cpu "); p = put_u(p, cpu_us * 100u / 5805u); p = put(p, "% pk "); p = put_u(p, cpu_peak * 100u / 5805u);
            p = put(p, "% v"); p = put_u(p, pk_nv_lim); put(p, " ");
            ui_put(r0, 11, s, pk_nv_lim < PK_NV ? K_HOT : K_MID);
        } else if (page == PG_EDIT) {           /* how much there is of what KNOB 1 to 3 shape (the BEND page) */
            if (set.x[X_NV] < PK_NV && (knob_touch == 3u || knob_touch > 3u || fm1_ms - knob_t > 2000u)) {   /* (the portamento's) */
                p = put(s, " GLIDE "); p = put_u(p, set.p[P_GLIDE]); put(p, " ");
            } else {
                p = put(s, " VIB "); p = put_u(p, set.p[P_VIB]); p = put(p, " TWANG "); p = put_u(p, set.p[P_TWANG]); put(p, " ");
            }
            ui_put(r0, 11, s, K_MID);
        } else if (page == PG_TUNE && set.ji && last_note < 128u) {   /* the last note: its ratio, how far from equal */
            uint32_t k = (last_note + 12u - set.tonic) % 12u;
            int32_t c = PK_JI[set.style][k] * 100;
            c = (c + (c < 0 ? -2048 : 2048)) / 4096;
            p = put(s, " "); p = put(p, NN[last_note % 12u]); *p++ = ' '; p = put(p, PK_JI_RATIO[set.style][k]); *p++ = ' ';
            *p++ = c < 0 ? '-' : '+'; p = put_u(p, (uint32_t)(c < 0 ? -c : c)); put(p, "c ");
            ui_put(r0, 12, s, K_MID);
        }
    }

    /* four values: the label, the value big, a bar */
    ui_kind[11] = 3; ui_kind[12] = 2;
    for (i = 0; i < 4u; i++) {
        const char *lab = "";
        char lt[8];
        uint32_t v = 0, max = 127, c0 = 1u + i * 7u, k, fill;
        char *val = ui_val[i];
        val[0] = 0;
        if (page <= PG_FX) {
            uint32_t id = page * 4u + i;
            lab = P_NAME[id]; par_text(id, val); v = set.p[id]; max = par_max(id);
        } else if (page == PG_ARP) {
            static const char *const L[4] = {"ARP", "RATE", "OCT", "GATE"};
            lab = L[i];
            if (i == 0) { put(val, PK_ARP[set.arp_preset % PK_NARP].name); v = set.arp_preset; max = PK_NARP - 1u; }
            else if (i == 1) { v = tick_index(set.arp_ticks); put(val, TICK_NAME[v]); max = 5; }
            else if (i == 2) { v = set.arp_octs; put_u(val, v); max = 4; }
            else { v = set.arp_gate; put_u(val, v); max = 100; }
        } else if (page == PG_SEQ) {
            static const char *const L[4] = {"PATT", "RATE", "LEN", "GATE"};
            lab = L[i];
            if (i == 0) { put_u2(put(lt, "PAT "), set.seq_preset + 1u); lab = lt; }
            if (i == 0) { put_pat(val); v = set.seq_preset; max = PK_NPAT + PK_NUPAT - 1u; }
            else if (i == 1) { v = tick_index(set.pat.ticks); put(val, TICK_NAME[v]); max = 5; }
            else if (i == 2) { v = set.pat.len; put_u(val, v); max = 16; }
            else { v = set.pat.gate; put_u(val, v); max = 100; }
        } else if (page == PG_EDIT) {
            static const char *const L[4] = {"VIB HZ", "T.ATK", "T.DEC", "VOICES"};
            lab = L[i]; v = set.x[i]; max = X_MAX[i];
            if (i == 0) { char *q = put_u(val, v / 10u); *q++ = '.'; put_u(q, v % 10u); }
            else if (i == 3) { if (v == 1u) put(val, "MONO"); else put_u(val, v); }
            else if (i == 2 && !v) put(val, "STRING");
            else put_ms(val, PK_MS[v]);
        } else if (page == PG_TUNE) {
            static const char *const L[4] = {"JUST", "TONIC", "STYLE", "DETUNE"};
            lab = L[i];
            if (i == 0) { put(val, set.ji ? "ON" : "OFF"); v = set.ji; max = 1; }
            else if (i == 1) { put(val, NN[set.tonic]); v = set.tonic; max = 11; }
            else if (i == 3) { v = set.det; put_u(val, v); }
            else { put(val, PK_JI_NAME[set.style]); v = set.style; max = PK_NJI - 1u; }
        } else {
            static const char *const L[4] = {"MIDI", "SYNC", "TEMPO", "VIEW"};
            lab = L[i];
            if (i == 0) { if (set.ch) put_u(val, set.ch); else put(val, "OMNI"); v = set.ch; max = 16; }
            else if (i == 1) { put(val, set.sync_int ? "INT" : "AUTO"); v = set.sync_int; max = 1; }
            else if (i == 2) { v = clock_bpm10() / 10u; put_u(val, v); v -= 40u; max = 200; }
            else { put(val, set.view ? "WIDE" : "PAGE"); v = set.view; max = 1; }
        }
        if (val[7]) val[7] = 0;
        ui_put(10, c0, lab, i == knob_touch && fm1_ms - knob_t < 900u ? (uint32_t)KNOB_COL[i] | K_INV : KNOB_COL[i]);
        ui_valco[i] = i == knob_touch && fm1_ms - knob_t < 900u ? K_PAPER : KNOB_COL[i];
        fill = max ? (v * 12u + max / 2u) / max : 0u;   /* six cells, halves */
        for (k = 0; k < 6u; k++)
            ui_cell(13, c0 + k, fill >= 2u * k + 2u ? '#' : fill == 2u * k + 1u ? '=' : '.', fill > 2u * k ? KNOB_COL[i] : K_DIM);
    }

    /* the foot: the transport, the arp, the sequencer */
    {
        uint32_t bpm = clock_bpm10() / 10u;
        p = s; *p++ = clk_run ? '>' : '#'; p = put_u(p, bpm); *p = 0;
        ui_put(14, 0, s, clk_run ? K_ACID : K_MID);
        p = put(s, "A:"); put(p, set.arp_on ? PK_ARP[set.arp_preset % PK_NARP].name : "--");
        ui_put(14, 6, s, pk_hold ? K_HOT : set.arp_on ? K_AMBER : K_DIM);
        p = put(s, "S:"); if (set.seq_on) { p = put_u2(p, set.seq_preset + 1u); *p++ = ' '; put_pat(p); } else put(p, "--");
        ui_put(14, 18, s, pk_rec ? K_HOT : set.seq_on ? K_AMBER : K_DIM);
    }
}

/* ---- the keys: from the main loop, and from app_idle while the screen draws */
#define KEY0 53u                                /* key 0 = F3 */
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
static uint32_t key_prev, key_skip, idle_ok, step_held;
static uint8_t key_note_of[27];

static int32_t white_of(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) if (WHITE[i] == k) return (int32_t)i;
    return -1;
}
static void keys_scan(void)
{
    uint32_t keys = fm1_in.notes, down = keys & ~key_prev, up = key_prev & ~keys, k;
    uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * (int8_t)set.oct);
    int edit_steps = page == PG_SEQ && (fm1_in.buttons >> BTN_EDIT & 1u);
    key_prev = keys;
    for (k = 0; k < 27u; k++) {
        if (down >> k & 1u) {
            int32_t w = white_of(k);
            if (edit_steps && w >= 0) {         /* EDIT + a white key: that step on / off (KNOB 1 then sets its note) */
                key_skip |= 1u << k;
                if (set.pat.note[w] == -128) set.pat.note[w] = 0; else set.pat.note[w] = -128;
                if ((uint32_t)w >= set.pat.len) set.pat.len = (uint8_t)(w + 1);
                pat_user(); pat_apply(); touch();
                edit_tap = 0;
                step_held = (uint32_t)w;
                continue;
            }
            key_note_of[k] = (uint8_t)(base + k);
            key_event(1, key_note_of[k], 100);
        }
        if (up >> k & 1u) {
            if (key_skip >> k & 1u) { key_skip &= ~(1u << k); continue; }
            key_event(0, key_note_of[k], 0);
        }
    }
}
static void app_idle(void)
{
    if (!idle_ok) return;
    keys_scan();
    midi_poll(1);
}

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a knob on the page: e detents; fine: one at a time */
static void knob(uint32_t i, int32_t e, int fine)
{
    knob_touch = i; knob_t = fm1_ms; ns_poke_t = fm1_ms;
    if (page <= PG_FX) {
        uint32_t id = page * 4u + i, max = par_max(id);
        int32_t step = max < 127u || fine || id == P_RANGE ? 1 : 3;
        if (id == P_TYPE) set.p[id] = (uint8_t)(((int32_t)set.p[id] + e % (int32_t)T_N + (int32_t)T_N) % (int32_t)T_N);   /* round and round */
        else set.p[id] = (uint8_t)clampi((int32_t)set.p[id] + e * step, 0, (int32_t)max);
        par[id] = set.p[id];
        set.edited = 1;
    } else if (page == PG_ARP) {
        if (i == 0) { set.arp_preset = (uint8_t)clampi((int32_t)set.arp_preset + e, 0, (int32_t)PK_NARP - 1); arp_apply(set.arp_preset, 1); }
        else if (i == 1) set.arp_ticks = ARP_TICKS[clampi((int32_t)tick_index(set.arp_ticks) + e, 0, 5)];
        else if (i == 2) set.arp_octs = (uint8_t)clampi((int32_t)set.arp_octs + e, 1, 4);
        else set.arp_gate = (uint8_t)clampi((int32_t)set.arp_gate + e * (fine ? 1 : 5), 5, 100);
        arp_apply(set.arp_preset, 0);
    } else if (page == PG_SEQ) {
        if (i == 0 && (fm1_in.buttons >> BTN_EDIT & 1u) && step_held < 16u) {   /* the held step's note */
            int32_t nn = set.pat.note[step_held] == -128 ? 0 : set.pat.note[step_held];
            set.pat.note[step_held] = (int8_t)clampi(nn + e, -24, 36);
            pat_user();
        } else if (i == 0) {
            set.seq_preset = (uint8_t)clampi((int32_t)set.seq_preset + e, 0, (int32_t)(PK_NPAT + PK_NUPAT) - 1);
            set.pat = set.seq_preset < PK_NPAT ? PK_PAT[set.seq_preset] : set.upat[set.seq_preset - PK_NPAT];
        } else if (i == 1) set.pat.ticks = ARP_TICKS[clampi((int32_t)tick_index(set.pat.ticks) + e, 0, 5)];
        else if (i == 2) set.pat.len = (uint8_t)clampi((int32_t)set.pat.len + e, 1, 16);
        else set.pat.gate = (uint8_t)clampi((int32_t)set.pat.gate + e * (fine ? 1 : 5), 5, 100);
        if (set.seq_preset >= PK_NPAT) set.upat[set.seq_preset - PK_NPAT] = set.pat;
        pat_apply();
    } else if (page == PG_EDIT) {
        set.x[i] = (uint8_t)clampi((int32_t)set.x[i] + e * (i == 0 || i == 3 || fine ? 1 : 3), i == 0 || i == 3, X_MAX[i]);
        x_apply(); set.edited = 1;
    } else if (page == PG_TUNE) {
        if (i == 0) set.ji = e > 0;
        else if (i == 1) set.tonic = (uint8_t)(((int32_t)set.tonic + e % 12 + 12) % 12);   /* (round and round) */
        else if (i == 2) set.style = (uint8_t)clampi((int32_t)set.style + e, 0, (int32_t)PK_NJI - 1);
        else { set.det = (uint8_t)clampi((int32_t)set.det + e * (fine ? 1 : 3), 0, 127); set.edited = 1; x_apply(); }
        tune_apply();
    } else {
        if (i == 0) { set.ch = (uint8_t)clampi((int32_t)set.ch + e, 0, 16); midi_ch = set.ch; }
        else if (i == 1) { set.sync_int = e > 0; clock_set_sync(set.sync_int); }
        else if (i == 2) { set.tempo = (uint8_t)clampi((int32_t)set.tempo + e, 40, 240); clk_tempo = set.tempo; }
        else set.view = e > 0;
    }
    touch();
}

static uint32_t t_frame, rec_t, redraw_all = 1;

static void app_init(void)
{
    pk_init();
    ui_init();
    set_load();
    pat_apply();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    pk_arp_on = set.arp_on; pk_seq_on = set.seq_on;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    banner_on = 1; banner_t = 1600;            /* (the sound's name follows the switch-on screen) */
    dirty = 0;
}

static void app_step(void)
{
    static const uint8_t PAGE_BTN[5] = {BTN_HOME, BTN_SEL, BTN_ENV, BTN_LFO, BTN_FX};
    uint32_t b, rel, i, st, d1, d2, lit = 0;
    int32_t e;
    int fine = (int)(fm1_in.buttons >> BTN_EDIT & 1u);

    if (mirror_poll()) redraw_all = 1;
    if (backup_poll()) { platform_poll(); return; }
    platform_poll();
    clock_poll();

    keys_scan();
    midi_poll(0);
    if (pk_rq_r != pk_rq_w) {                   /* what REC wrote into the pattern: kept, as a USER pattern */
        while (pk_rq_r != pk_rq_w) {
            uint32_t q = pk_rq[pk_rq_r % 32u];
            pk_rq_r++;
            set.pat.note[q >> 16 & 15u] = (int8_t)(q >> 8 & 255u); set.pat.flag[q >> 16 & 15u] = (uint8_t)(q & 255u);
        }
        pat_user(); pat_apply(); touch();
    }
    while (pk_mo_get(&st, &d1, &d2)) midi_send(st | midi_out_ch(), d1, d2);   /* what the arp and the sequencer played */

    b = fm1_input_edges(&rel);
    if (save_mode) {                            /* SAVE: PRESETS picks the place, SAVE again writes, anything else leaves */
        if (b & (1u << BTN_SAVE)) {
            for (i = 0; i < P_N; i++) user[save_slot][i] = set.p[i];
            for (i = 0; i < X_N; i++) ub.x[save_slot][i] = set.x[i];
            ub.det[save_slot] = set.det;
            user_dirty = 1; set.preset = (uint8_t)(PK_NFACT + save_slot); set.edited = 0;
            save_mode = 0; touch(); b = 0;
        } else if (b) { save_mode = 0; b = 0; }
    } else if (b & (1u << BTN_SAVE)) {
        save_mode = 1;
        save_slot = set.preset >= PK_NFACT ? set.preset - PK_NFACT : 0u;
        b = 0;
    }
    for (i = 0; i < 5u; i++)
        if (b & (1u << PAGE_BTN[i])) {
            if (page == i && i == PG_STRING) { set.view ^= 1u; touch(); }
            page = i;
        }
    if (b & (1u << BTN_ARP)) {
        if (page == PG_ARP) { set.arp_on ^= 1u; pk_arp_on = set.arp_on; touch(); }
        page = PG_ARP;
    }
    if (b & (1u << BTN_SEQ)) {
        if (page == PG_SEQ) { set.seq_on ^= 1u; pk_seq_on = set.seq_on; touch(); }
        page = PG_SEQ;
    }
    if (b & (1u << BTN_GLO)) page = page == PG_GLO ? PG_STRING : PG_GLO;
    if (b & (1u << BTN_PLAY)) clock_toggle();
    if (b & (1u << BTN_OCT_DOWN) && (int8_t)set.oct > -3) { set.oct = (uint8_t)((int8_t)set.oct - 1); touch(); }
    if (b & (1u << BTN_OCT_UP) && (int8_t)set.oct < 3) { set.oct = (uint8_t)((int8_t)set.oct + 1); touch(); }
    /* EDIT: tapped alone it opens its two pages and closes them again; held, it goes with something else (fine knobs,
     * the steps on the white keys), as ever */
    if (b & (1u << BTN_EDIT)) { edit_t = fm1_ms; edit_tap = 1; }
    if (b & ~(1u << BTN_EDIT)) edit_tap = 0;
    if (rel & (1u << BTN_EDIT) && edit_tap) {
        edit_tap = 0;
        if (fm1_ms - edit_t < 500u) {
            if (page < PG_EDIT) { edit_back = page; page = PG_EDIT; }
            else page = page == PG_EDIT ? PG_TUNE : edit_back;
        }
    }
    /* REC: with the sequencer playing it records, with the arp on it holds (both on and off: pk_seq.h), else the whammy */
    if (b & (1u << BTN_REC)) {
        if (fine && page == PG_SEQ) {       /* EDIT + REC: an empty pattern (your own emptied, or a free place) */
            if (set.seq_preset < PK_NPAT) set.seq_preset = (uint8_t)(PK_NPAT + upat_free());
            upat_blank(set.seq_preset - PK_NPAT);
            set.pat = set.upat[set.seq_preset - PK_NPAT];
            pat_apply(); touch();
        }
        else if ((set.seq_on && clk_run) || set.arp_on) pk_ev_put(4, 0, 0);
        else { rec_t = fm1_ms; pk_whammy = 1; }
    }
    if (rel & (1u << BTN_REC) && pk_whammy) {
        pk_whammy = 0;
        if (fm1_ms - rec_t < 220u) pk_peg = 0;  /* a tap: the peg lets go */
    }
    if (!(fm1_in.buttons >> BTN_EDIT & 1u)) step_held = 255;

    if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
        edit_tap = 0;
        if (save_mode) save_slot = (uint32_t)clampi((int32_t)save_slot + e, 0, (int32_t)PK_NUSER - 1);
        else {
            preset_load((uint32_t)clampi((int32_t)set.preset + e, 0, (int32_t)(PK_NFACT + PK_NUSER) - 1));
            banner_on = 1; banner_t = fm1_ms;
        }
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { pk_peg = clampi(pk_peg + e * (fine ? 12 : 1), -60, 60); edit_tap = 0; }
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        set.tempo = (uint8_t)clampi((int32_t)set.tempo + e, 40, 240);
        clk_tempo = set.tempo; touch();
    }
    for (i = 0; i < 4u; i++)
        if ((e = fm1_enc_take(ENC_KNOB1 + i)) != 0) { knob(i, e, fine); edit_tap = 0; }
    if (b) ns_poke_t = fm1_ms;                  /* (and wakes Nessie) */
    if (b || fm1_in.notes) splash_done = 1;     /* (anything pressed ends the switch-on screen) */
    if (banner_on && fm1_ms > banner_t && fm1_ms - banner_t > 900u) banner_on = 0;

    /* the lights: the keys that sound (on the SEQ page: the steps on the white keys), the page, what is on */
    if (page == PG_SEQ) {
        for (i = 0; i < 27u; i++) { fm1_led_key(KEY_LED(i), 0); fm1_led_key_glow(KEY_LED(i), 0); }
        for (i = 0; i < set.pat.len && i < 16u; i++) {
            fm1_led_key_glow(KEY_LED(WHITE[i]), set.pat.note[i] != -128);
            fm1_led_key(KEY_LED(WHITE[i]), pk_seq_on && clk_run && pk_seq_step == i);
        }
    } else {
        uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * (int8_t)set.oct);
        for (i = 0; i < PK_NV; i++)
            if (pkv[i].gate && pkv[i].note >= base && pkv[i].note < base + 27u) lit |= 1u << (pkv[i].note - base);
        for (i = 0; i < 27u; i++) { fm1_led_key(KEY_LED(i), lit >> i & 1u); fm1_led_key_glow(KEY_LED(i), 0); }
    }
    for (i = 0; i < 5u; i++) fm1_led_key(PAGE_BTN[i], page == i);
    fm1_led_key(BTN_GLO, page == PG_GLO);
    fm1_led_key(BTN_ARP, set.arp_on); fm1_led_key_glow(BTN_ARP, page == PG_ARP);
    fm1_led_key(BTN_SEQ, set.seq_on); fm1_led_key_glow(BTN_SEQ, page == PG_SEQ);
    fm1_led_key(BTN_OCT_DOWN, (int8_t)set.oct < 0);
    fm1_led_key(BTN_OCT_UP, (int8_t)set.oct > 0);
    fm1_led_key(BTN_REC, pk_rec || pk_hold || pk_whammy || pk_peg != 0);
    fm1_led_key(BTN_EDIT, page >= PG_EDIT);
    fm1_led_key(BTN_SAVE, save_mode != 0);
    {
        static uint32_t beat_seen, beat_t;
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
        fm1_led_key(BTN_PLAY, clk_run && fm1_ms - beat_t > 90u);
    }

    /* the screen: a frame every 40 ms; every 20 while the plectrum swings or Nessie dives, and one at once (no sooner than 10 ms
     * after the last) when a note is struck, so that it moves with the key */
    if (fm1_ms - t_frame >= 40u || redraw_all || ((ui_pick_on || ns_dive) && fm1_ms - t_frame >= 20u)
        || (pk_strikes != ui_strikes_seen && fm1_ms - t_frame >= 10u)) {
        t_frame = fm1_ms;
        draw();
        idle_ok = 1;
        ui_flush((int)redraw_all);
        idle_ok = 0;
        redraw_all = 0;
    }

    if ((dirty || user_dirty) && pk_quiet() && !clk_run && fm1_ms - t_change > 2000u) {   /* (an erase stalls the sound) */
        if (user_dirty) { blob_save(0, &ub, sizeof ub); user_dirty = 0; }
        if (dirty) { settings_save(&set, sizeof set); dirty = 0; }
    }
}

static void app_main(void)
{
    app_init();
    for (;;) app_step();
}
