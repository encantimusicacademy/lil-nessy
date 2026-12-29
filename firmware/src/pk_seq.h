/* SPDX-License-Identifier: GPL-3.0-only */
/* Lil Nessy's arpeggiator and step sequencer. Both run in the audio interrupt, on kit_clock.h's ticks (24 a quarter)
 * while the transport runs, and on ticks of our own at the same tempo while it is stopped (the arp plays as soon
 * as a key is down; the sequencer needs PLAY).
 *
 * The main loop talks to this file through one queue (pk_ev_put: a key or a MIDI note, down or up) and a few
 * volatile words; what the arp and the sequencer play goes back through a second queue as MIDI (pk_mo_get). */
#pragma once

/* ---- the queues: main loop -> ISR (notes), ISR -> main loop (MIDI out) */
#define PK_QN 64u
static volatile uint32_t pk_evq[PK_QN], pk_ev_w, pk_ev_r, pk_moq[PK_QN], pk_mo_w, pk_mo_r;
static void pk_ev_put(uint32_t kind, uint32_t note, uint32_t vel)   /* main loop. kind: 1 on, 2 off, 3 all off, 4 REC */
{
    pk_evq[pk_ev_w % PK_QN] = kind << 16 | (note & 127u) << 8 | (vel & 127u);
    pk_ev_w++;
}
static void pk_mo_put(uint32_t st, uint32_t d1, uint32_t d2)       /* ISR */
{
    pk_moq[pk_mo_w % PK_QN] = st << 16 | d1 << 8 | d2;
    pk_mo_w++;
}
static int pk_mo_get(uint32_t *st, uint32_t *d1, uint32_t *d2)     /* main loop */
{
    uint32_t m;
    if (pk_mo_r == pk_mo_w) return 0;
    m = pk_moq[pk_mo_r % PK_QN]; pk_mo_r++;
    *st = m >> 16; *d1 = m >> 8 & 127u; *d2 = m & 127u;
    return 1;
}

/* ---- arp presets */
enum { A_UP, A_DOWN, A_UPDN, A_RAND, A_ORDER, A_CHORD, A_CONV, A_WALK, A_PEDAL };
typedef struct {
    char name[9];
    uint8_t mode, ticks, octs, gate, swing;     /* ticks: 24ths of a quarter a step; gate, swing: percent */
    uint16_t rhythm, accent, octup;             /* bit s: step s of 16 plays / is accented / goes an octave up */
} pk_arp_t;
#define PK_NARP 16u
static const pk_arp_t PK_ARP[PK_NARP] = {
    {"RISE",     A_UP,    6, 2,  80,  0, 0xFFFF, 0x1111, 0x0000},
    {"FALL",     A_DOWN,  6, 2,  80,  0, 0xFFFF, 0x1111, 0x0000},
    {"ROCKER",   A_UPDN,  6, 2,  80,  0, 0xFFFF, 0x0101, 0x0000},
    {"PINCH",    A_CONV,  6, 2,  80,  0, 0xFFFF, 0x1111, 0x0000},
    {"RAIN",     A_RAND,  3, 3,  60,  0, 0xFFFF, 0x0000, 0x2492},
    {"STRUM",    A_CHORD, 24, 1, 100, 0, 0xFFFF, 0x5555, 0x0000},
    {"FOLK",     A_CHORD, 12, 1, 90,  0, 0xDDDD, 0x1111, 0x0000},
    {"GALLOP",   A_UP,    6, 1,  70,  0, 0xDDDD, 0x1111, 0x0000},
    {"CLAVE",    A_UP,    6, 2,  80,  0, 0x1449, 0x0001, 0x0000},
    {"3-3-2",    A_ORDER, 6, 1,  85,  0, 0x4949, 0x0101, 0x0000},
    {"OCTAVIA",  A_UP,    6, 1,  80,  0, 0xFFFF, 0x1111, 0xAAAA},
    {"CASCADE",  A_DOWN,  3, 3,  70,  0, 0xFFFF, 0x1111, 0x0000},
    {"HARP",     A_UP,    3, 4, 100,  0, 0xFFFF, 0x0000, 0x0000},
    {"SWUNG",    A_UPDN,  6, 2,  75, 55, 0xFFFF, 0x1111, 0x0000},
    {"DRUNK",    A_WALK,  6, 2,  80, 20, 0xFFFF, 0x0421, 0x0000},
    {"PEDAL",    A_PEDAL, 6, 1,  80,  0, 0xFFFF, 0x5555, 0x0000},
};

/* ---- sequencer patterns: semitones from the root (the key you press), R a rest; flags per step */
#define R (-128)
#define FA 1u                                   /* accent */
#define FS_ 2u                                  /* slide: the string is not struck again, it glides there */
#define FT 4u                                   /* twice in the step */
typedef struct {
    char name[9];
    uint8_t len, ticks, gate, swing;
    int8_t note[16];
    uint8_t flag[16];
} pk_pat_t;
#define PK_NPAT 66u                             /* the factory ones; your own come after them (lilnessy.c) */
static const pk_pat_t PK_PAT[PK_NPAT] = {
    {"BERLIN",   16, 6, 60, 0, {0, 12, 0, 12, 0, 12, 7, 12, 0, 12, 0, 12, 3, 12, 10, 12},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"KOTO",     16, 6, 100, 0, {12, 8, 7, 5, 1, 0, R, 5, 7, R, 8, 7, 5, 1, 0, R},
                                {FA, 0, 0, 0, FS_, 0, 0, 0, FA, 0, 0, FS_, 0, 0, FA, 0}},
    {"RAGA",     16, 6, 100, 0, {0, R, 1, 4, 5, 7, R, 8, 7, 5, 4, 1, 0, R, -5, -1},
                                {FA, 0, 0, FS_, 0, FA, 0, FS_, FS_, 0, FS_, 0, FA, 0, 0, FS_}},
    {"3-3-2 B",  16, 6, 70, 0, {0, R, R, 0, R, R, 7, R, 0, R, R, 0, R, 10, 12, R},
                               {FA, 0, 0, FA, 0, 0, FA, 0, FA, 0, 0, FA, 0, 0, FA, 0}},
    {"SLIDER",   16, 6, 100, 0, {0, 7, 0, 10, 12, R, 7, 3, 0, 0, 5, 3, 0, R, -2, 0},
                                {FA, FS_, 0, FS_, FA, 0, 0, FS_, FA, 0, FS_, 0, 0, 0, FA, FS_}},
    {"MOTORIK",  16, 6, 50, 0, {0, 0, 12, 0, 0, 0, 12, 0, 3, 3, 15, 3, 5, 5, 17, 7},
                               {FA, 0, FA, 0, 0, 0, FA, 0, FA, 0, FA, 0, 0, 0, FA, 0}},
    {"WALKER",   16, 6, 100, 0, {0, 4, 7, 12, 16, 12, 7, 4, -3, 0, 4, 9, 12, 9, 4, 0},
                                {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"PHASE",    12, 6, 80, 0, {0, 2, 7, 9, 2, 0, 9, 7, 2, 9, 0, 7, 0, 0, 0, 0},
                               {FA, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"QUINT",    5, 6, 80, 0, {0, 7, 12, 7, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
                              {FA, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"BOUNCE",   16, 6, 60, 0, {0, R, 12, R, 7, R, 10, R, 0, R, 12, R, 5, 7, 3, R},
                               {FA | FT, 0, 0, 0, FT, 0, 0, 0, FA, 0, FT, 0, 0, FT, 0, 0}},
    {"SPARSE",   16, 6, 100, 0, {0, R, R, R, R, R, R, R, 7, R, R, R, R, R, 12, R},
                                {FA, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, FS_, 0}},
    {"BLUES",    16, 6, 90, 40, {0, R, 3, 4, 7, R, 10, R, 12, 10, 7, R, 6, 5, 3, 0},
                                {FA, 0, 0, FS_, FA, 0, 0, 0, FA, 0, 0, 0, 0, FS_, 0, FA}},
    {"WHOLE",    16, 6, 80, 0, {0, 2, 4, 6, 8, 10, 12, 14, 12, 10, 8, 6, 4, 2, 0, R},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"GAMELAN",  16, 6, 100, 0, {0, 8, 7, 3, 1, 3, 7, 8, 12, 8, 13, 12, 7, 3, 1, 0},
                                {FA, 0, 0, 0, 0, 0, FA, 0, FA, 0, 0, 0, 0, 0, FA, 0}},
    {"LOWLINE",  16, 6, 60, 15, {0, R, 0, 12, R, 0, R, 10, 0, R, 0, 7, R, 5, 7, R},
                                {FA, 0, 0, 0, 0, 0, 0, FA, FA, 0, 0, 0, 0, 0, FS_, 0}},
    {"STAIRS",   16, 3, 90, 0, {0, 3, 7, 10, 12, 15, 19, 22, 24, 22, 19, 15, 12, 10, 7, 3},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"DORIAN",   16, 6, 80, 0, {0, 2, 3, 5, 7, 9, 10, 12, 10, 9, 7, 5, 3, 2, 0, R},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"PHRYG",    16, 6, 90, 0, {0, 1, 0, 5, 7, 8, 7, 5, 3, 1, 0, R, -2, 0, 1, 0},
                               {FA, FS_, 0, 0, FA, FS_, 0, 0, FA, FS_, 0, 0, FA, 0, FS_, 0}},
    {"LYDIAN",   16, 6, 100, 0, {0, 4, 6, 7, 11, 7, 6, 4, 12, 11, 7, 6, 4, 2, 0, R},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"HIJAZ",    16, 6, 90, 0, {0, 1, 4, 5, 7, 8, 11, 12, 11, 8, 7, 5, 4, 1, 0, R},
                               {FA, FS_, 0, 0, FA, 0, 0, FA, 0, 0, FS_, 0, 0, FS_, FA, 0}},
    {"PENTA",    16, 6, 80, 0, {0, 3, 5, 7, 10, 12, 15, 17, 19, 17, 15, 12, 10, 7, 5, 3},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"OCTAVES",  8, 6, 60, 0, {0, 12, 0, 12, 24, 12, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0},
                               {FA, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"TRIPLET",  12, 8, 80, 0, {0, 7, 12, 3, 10, 15, 5, 12, 17, 7, 10, 12, 0, 0, 0, 0},
                               {FA, 0, 0, FA, 0, 0, FA, 0, 0, FA, 0, 0, 0, 0, 0, 0}},
    {"WALTZ",    12, 12, 90, 0, {0, R, 7, 12, R, 7, -5, R, 7, 10, R, 7, 0, 0, 0, 0},
                               {FA, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"SEVEN",    14, 6, 80, 0, {0, R, 7, R, 10, 12, R, 0, R, 5, R, 7, 3, R, 0, 0},
                               {FA, 0, 0, 0, FA, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, 0}},
    {"OFFBEAT",  16, 6, 50, 0, {R, 0, R, 0, R, 0, R, 12, R, 0, R, 0, R, 7, R, 10},
                               {0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0, FA}},
    {"GLISS",    16, 6, 100, 0, {0, 2, 4, 5, 7, 9, 11, 12, 14, 12, 11, 9, 7, 5, 4, 2},
                               {FA, FS_, FS_, FS_, FS_, FS_, FS_, FS_, FA, FS_, FS_, FS_, FS_, FS_, FS_, FS_}},
    {"BENDER",   16, 6, 100, 0, {0, 3, R, R, 0, 5, R, R, 0, 7, 5, R, 0, -2, 0, R},
                               {FA, FS_, 0, 0, FA, FS_, 0, 0, FA, FS_, FS_, 0, FA, FS_, FS_, 0}},
    {"ROLLS",    16, 6, 60, 0, {0, 0, 7, 0, 12, 0, 7, 0, 0, 0, 10, 0, 12, 12, 7, 0},
                               {FA | FT, 0, FT, 0, FA | FT, 0, 0, FT, FA | FT, 0, FT, 0, FA, FT, FT, FT}},
    {"HABANRA",  16, 6, 80, 0, {0, R, R, 7, 12, R, 7, R, 0, R, R, 7, 10, R, 7, R},
                               {FA, 0, 0, FA, 0, 0, 0, 0, FA, 0, 0, FA, 0, 0, 0, 0}},
    {"CLAVE",    16, 6, 70, 0, {0, R, R, 7, R, R, 12, R, R, R, 7, R, 0, R, R, R},
                               {FA, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, FA, 0, 0, 0}},
    {"BAIAO",    16, 6, 70, 0, {0, R, R, 0, 7, R, 0, R, 0, R, R, 0, 7, R, 10, R},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"MINOR",    16, 6, 90, 0, {0, 3, 7, 12, 15, 12, 7, 3, -2, 2, 5, 10, 14, 10, 5, 2},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"MAJ7",     16, 6, 90, 0, {0, 4, 7, 11, 12, 11, 7, 4, 5, 9, 12, 16, 17, 16, 12, 9},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"DIMIN",    16, 6, 80, 0, {0, 3, 6, 9, 12, 15, 18, 21, 24, 21, 18, 15, 12, 9, 6, 3},
                               {FA, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0}},
    {"CHROMA",   16, 3, 80, 0, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"FWDROLL",  8, 6, 90, 0, {0, 4, 7, 12, 4, 7, 12, 7, 0, 0, 0, 0, 0, 0, 0, 0},
                               {FA, 0, 0, FA, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"ALBERTI",  16, 6, 90, 0, {0, 7, 4, 7, 0, 7, 4, 7, -1, 7, 2, 7, -1, 7, 2, 7},
                               {FA, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0}},
    {"DESCEND",  16, 6, 90, 0, {12, 10, 8, 7, 5, 3, 2, 0, -2, 0, -4, -5, -7, -5, -2, 0},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"ANCHOR",   16, 6, 80, 0, {0, 12, 0, 10, 0, 8, 0, 7, 0, 5, 0, 3, 0, 2, 0, -2},
                               {0, FA, 0, FA, 0, FA, 0, FA, 0, FA, 0, FA, 0, FA, 0, FA}},
    {"SYNCO",    16, 6, 70, 10, {0, R, 0, R, R, 7, R, 7, R, R, 10, R, 12, R, R, 5},
                               {FA, 0, 0, 0, 0, FA, 0, 0, 0, 0, FA, 0, FA, 0, 0, 0}},
    {"SPACE",    16, 12, 100, 0, {0, R, R, R, 7, R, R, R, R, R, 12, R, R, R, R, 19},
                               {FA, 0, 0, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0}},
    {"MEEND",    16, 6, 100, 0, {0, R, 7, 8, 7, R, 5, 4, 5, 7, R, 1, 0, R, -5, 0},
                               {FA, 0, 0, FS_, FS_, 0, 0, FS_, FS_, FA, 0, 0, FS_, 0, 0, FS_}},
    {"ELEVEN",   11, 6, 80, 0, {0, 3, 7, 10, 12, 10, 7, 3, 5, 8, 2, 0, 0, 0, 0, 0},
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0}},
    /* trance: a progression a bar, four steps a chord (natural minor from the root unless said), and its bass
     * and gate figures; then progressive house: plucked arps over sevenths and ninths, a note held on top, offbeats.
     * All written for this firmware from the common progressions of the style; none is taken from a record. */
    {"ANTHEM",  16, 6, 70, 0, {0, 7, 12, 15, -4, 3, 8, 12, 3, 10, 15, 19, -2, 5, 10, 14},   /* i VI III VII, each chord climbing */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"UPLIFT",  16, 6, 70, 0, {0, 7, 12, 7, -2, 5, 10, 5, -4, 3, 8, 3, -2, 5, 10, 14},   /* i VII VI VII */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"EPIC",    16, 6, 75, 0, {-4, 0, 3, 8, -2, 2, 5, 10, 0, 3, 7, 12, 0, 7, 12, 15},   /* VI VII i i: the rise home */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"POPAXIS", 16, 6, 70, 0, {0, 4, 7, 12, -5, -1, 2, 7, -3, 0, 4, 9, -7, -3, 0, 5},   /* I V vi IV, major */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"CIRCLE",  16, 6, 70, 0, {0, 3, 7, 12, 5, 8, 12, 17, -2, 2, 5, 10, 3, 7, 10, 15},   /* i iv VII III */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"ANDALUZ", 16, 6, 70, 0, {0, 7, 12, 7, -2, 5, 10, 5, -4, 3, 8, 3, -5, -1, 2, 7},   /* i VII VI V, the V major */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"RISEUP",  16, 6, 75, 0, {0, 3, 7, 12, 3, 7, 10, 15, 8, 12, 15, 20, 10, 14, 17, 22},   /* i III VI VII, every chord higher */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"SUNRISE", 16, 6, 80, 0, {0, 7, 14, 15, 19, 15, 14, 7, -4, 3, 10, 12, 15, 12, 10, 3},   /* i add9, then VI add9, up and back */
                               {FA, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0}},
    {"GATED",   16, 6, 45, 0, {0, R, 0, 12, R, 0, 12, R, 0, R, 0, 12, R, 0, 12, R},   /* a trance gate on one note and its octave */
                               {FA, 0, 0, 0, 0, 0, FA, 0, FA, 0, 0, 0, 0, 0, FA, 0}},
    {"ROLLBAS", 16, 6, 60, 0, {R, 0, 0, 0, R, 0, 0, 0, R, 0, 0, 0, R, 0, 0, 12},   /* the rolling bass: the first sixteenth left for the kick */
                               {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"OFFPROG", 16, 6, 55, 0, {R, R, 0, R, R, R, 0, R, R, R, -4, R, R, R, -2, R},   /* offbeat bass through i i VI VII */
                               {0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0}},
    {"STABS",   16, 6, 50, 0, {0, R, R, 7, R, R, 12, R, -4, R, R, 3, R, R, 8, R},   /* 3-3-2 stabs, i then VI */
                               {FA, 0, 0, FA, 0, 0, FA, 0, FA, 0, 0, FA, 0, 0, FA, 0}},
    {"ACIDLN",  16, 6, 60, 0, {0, 0, 12, 0, 3, 0, 10, 12, 0, 0, 12, 0, 7, 5, 3, 0},   /* an acid line: accents and slides */
                               {FA, 0, FS_, 0, 0, 0, FA, FS_, FA, 0, FS_, 0, FA, FS_, FS_, 0}},
    {"TRIPLE",  12, 8, 75, 0, {0, 7, 12, 3, 7, 12, -4, 3, 8, -2, 5, 10, 0, 0, 0, 0},   /* triplets through i i VI VII */
                               {FA, 0, 0, FA, 0, 0, FA, 0, 0, FA, 0, 0, 0, 0, 0, 0}},
    {"BREAKDN", 16, 12, 100, 0, {0, R, 7, R, 12, R, 7, R, -4, R, 3, R, 8, R, 10, R},   /* the breakdown: eighths, wide open, i then VI */
                               {FA, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, 0, 0, 0, 0}},
    {"TOPPED",  16, 6, 70, 0, {12, 0, 7, 12, 3, 12, 7, 0, 12, -4, 3, 12, 8, 12, 3, -4},   /* one note held on top, i then VI moving under it */
                               {FA, 0, 0, FA, 0, FA, 0, 0, FA, 0, 0, FA, 0, FA, 0, 0}},
    {"NEON",    16, 6, 75, 0, {0, 3, 7, 10, -4, 0, 3, 7, 3, 7, 10, 14, -2, 3, 5, 10},   /* sevenths: i7 VImaj7 IIImaj7 VIIsus */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"OFFPLK",  16, 6, 50, 0, {R, R, 0, R, R, R, 7, R, R, R, 3, R, R, R, 7, 10},   /* plucks on the offbeats */
                               {0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0}},
    {"DRIFT",   16, 6, 75, 0, {0, 7, 12, 7, 3, 10, 15, 10, -2, 5, 10, 5, 5, 8, 12, 8},   /* i III VII iv */
                               {FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"MINOR9",  16, 6, 80, 0, {0, 7, 10, 14, 15, 14, 10, 7, 0, 7, 10, 14, 17, 15, 14, 10},   /* a minor ninth, opened out and folded back */
                               {FA, 0, 0, 0, 0, 0, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
    {"PROGHS",  16, 12, 90, 0, {0, R, 7, 10, R, 7, R, 3, -4, R, 3, 7, R, 3, R, -2},   /* two bars of eighths, i then VI, with slides */
                               {FA, 0, 0, FS_, 0, 0, 0, 0, FA, 0, 0, FS_, 0, 0, 0, 0}},
    {"BITLINE", 16, 6, 55, 0, {0, 0, 12, 0, 0, 12, 0, 10, 0, 0, 12, 0, 3, 5, 7, 10},   /* a bass that jumps the octave, a run at the end */
                               {FA, 0, 0, 0, 0, FA, 0, 0, FA, 0, 0, 0, FA, 0, 0, 0}},
};
#undef R

/* ---- what the main loop sets */
static volatile uint32_t pk_arp_on, pk_seq_on;
static volatile uint8_t pk_arp_mode, pk_arp_ticks = 6, pk_arp_octs = 2, pk_arp_gate = 80, pk_arp_swing;
static volatile uint16_t pk_arp_rhythm = 0xFFFF, pk_arp_accent = 0x1111, pk_arp_octup;
static pk_pat_t pk_pat;                         /* the pattern that plays (a copy: the main loop edits it a byte at a time) */
/* ---- what the screen reads */
static volatile uint32_t pk_seq_step = 255, pk_seq_root = 45, pk_arp_beat;

/* ---- the ISR's side */
#define PK_NSCHED 16u
static struct { uint32_t left; uint8_t kind, note, vel, slide; } pk_sched[PK_NSCHED];   /* kind: 0 free, 1 on, 2 off */
static uint8_t pk_held[16], pk_nheld;
static uint32_t pk_arp_step, pk_arp_pos, pk_arp_t0, pk_arp_start, pk_free_acc, pk_free_tick;
static int32_t pk_arp_dir = 1;
static uint8_t pk_seq_last = 255, pk_seq_tied = 255;   /* the last note; one left sounding for a slide to take over */
static uint32_t pk_down[4];                     /* the keys that are down now, whatever is done with them */
/* REC. While the sequencer plays it records (pk_rec), while the arp is on it holds (pk_hold). What was recorded goes
 * back to the main loop, which keeps it: step << 16 | note << 8 | flags */
static volatile uint32_t pk_rec, pk_hold, pk_rq[32], pk_rq_w, pk_rq_r;

static void pk_schedule(uint32_t kind, uint32_t note, uint32_t vel, uint32_t slide, uint32_t frames)
{
    uint32_t i;
    for (i = 0; i < PK_NSCHED; i++)
        if (!pk_sched[i].kind) {
            pk_sched[i].kind = (uint8_t)kind; pk_sched[i].note = (uint8_t)note; pk_sched[i].vel = (uint8_t)vel;
            pk_sched[i].slide = (uint8_t)slide; pk_sched[i].left = frames;
            return;
        }
}
static void pk_sched_run(uint32_t n)            /* once a block: what falls in these n frames */
{
    uint32_t i;
    for (i = 0; i < PK_NSCHED; i++) {
        if (!pk_sched[i].kind) continue;
        if (pk_sched[i].left >= n) { pk_sched[i].left -= n; continue; }
        if (pk_sched[i].kind == 1u) {
            pk_note_on(pk_sched[i].note, pk_sched[i].vel, pk_sched[i].left, pk_sched[i].slide);
            pk_mo_put(0x90, pk_sched[i].note, pk_sched[i].vel);
        } else {
            pk_note_off(pk_sched[i].note);
            pk_mo_put(0x80, pk_sched[i].note, 0);
        }
        pk_sched[i].kind = 0;
    }
}
static void pk_sched_clear(void)
{
    uint32_t i;
    for (i = 0; i < PK_NSCHED; i++) {
        if (pk_sched[i].kind == 2u) { pk_note_off(pk_sched[i].note); pk_mo_put(0x80, pk_sched[i].note, 0); }
        pk_sched[i].kind = 0;
    }
}

/* a note of `ticks` length, `gate` percent of it sounding, `late` frames after the tick's frame */
static void pk_play(uint32_t note, uint32_t vel, uint32_t slide, uint32_t ofs, uint32_t ticks, uint32_t gate, int hold)
{
    uint32_t len = pk_quarter * ticks / 24u;
    if (note > 127u) return;
    pk_schedule(1, note, vel, slide, ofs);
    if (!hold) pk_schedule(2, note, 0, 0, ofs + len * gate / 100u);
}

static void pk_arp_tick(uint32_t tick, uint32_t ofs)
{
    uint8_t s[16];
    uint32_t n = pk_nheld, i, j, step, total, idx, note, vel, ticks = pk_arp_ticks ? pk_arp_ticks : 6u, late = 0;
    if (!n) return;
    if ((tick - pk_arp_t0) % ticks) return;
    step = pk_arp_step++;
    pk_arp_beat++;
    if (!(pk_arp_rhythm >> (step & 15u) & 1u)) return;
    if (step & 1u) late = pk_quarter * ticks / 24u * pk_arp_swing / 200u;
    vel = pk_arp_accent >> (step & 15u) & 1u ? 127u : 88u;
    for (i = 0; i < n; i++) s[i] = pk_held[i];
    if (pk_arp_mode != A_ORDER)
        for (i = 1; i < n; i++) {               /* low to high */
            uint8_t x = s[i];
            for (j = i; j && s[j - 1u] > x; j--) s[j] = s[j - 1u];
            s[j] = x;
        }
    total = n * (pk_arp_octs ? pk_arp_octs : 1u);
    if (pk_arp_mode == A_CHORD) {               /* all of them, one after the other: down on the accents, up between */
        for (i = 0; i < n; i++) {
            uint32_t k = vel > 100u ? i : n - 1u - i;
            pk_play(s[k], vel, 0, ofs + late + i * 530u, ticks, pk_arp_gate, 0);
        }
        return;
    }
    switch (pk_arp_mode) {
    case A_DOWN: idx = total - 1u - pk_arp_pos % total; pk_arp_pos++; break;
    case A_UPDN:
        if (total < 2u) { idx = 0; break; }
        i = pk_arp_pos++ % (2u * total - 2u);
        idx = i < total ? i : 2u * total - 2u - i;
        break;
    case A_RAND: pk_rnd = pk_rnd * 1664525u + 1013904223u; idx = (pk_rnd >> 16) % total; break;
    case A_CONV: i = pk_arp_pos++ % total; idx = i & 1u ? total - 1u - i / 2u : i / 2u; break;
    case A_WALK:
        pk_rnd = pk_rnd * 1664525u + 1013904223u;
        pk_arp_pos = (pk_arp_pos + total + (pk_rnd >> 20 & 3u ? (pk_rnd >> 24 & 1u ? 1u : total - 1u) : 0u)) % total;
        idx = pk_arp_pos;
        break;
    case A_PEDAL:
        i = pk_arp_pos++;
        idx = (i & 1u) && total > 1u ? 1u + (i / 2u) % (total - 1u) : 0u;
        break;
    default: idx = pk_arp_pos++ % total; break;
    }
    note = s[idx % n] + 12u * (idx / n);
    if (pk_arp_octup >> (step & 15u) & 1u) note += 12u;
    pk_play(note, vel, 0, ofs + late, ticks, pk_arp_gate, 0);
}

static void pk_seq_tick(uint32_t tick, uint32_t ofs)
{
    uint32_t ticks = pk_pat.ticks ? pk_pat.ticks : 6u, len = pk_pat.len && pk_pat.len <= 16u ? pk_pat.len : 16u;
    uint32_t step, next, flag, note, vel, late = 0;
    int hold;
    if (tick % ticks) return;
    step = (tick / ticks) % len;
    pk_seq_step = step;
    if (pk_pat.note[step] == -128) {
        if (pk_seq_tied < 128u) pk_schedule(2, pk_seq_tied, 0, 0, ofs);   /* (the slide it waited for was muted) */
        pk_seq_tied = 255;
        return;
    }
    next = (step + 1u) % len;
    flag = pk_pat.flag[step];
    if (step & 1u) late = pk_quarter * ticks / 24u * pk_pat.swing / 200u;
    note = (uint32_t)((int32_t)pk_seq_root + pk_pat.note[step]);
    vel = flag & FA ? 127u : 88u;
    hold = pk_pat.note[next] != -128 && (pk_pat.flag[next] & FS_);   /* the next step slides from this one: no note off */
    if (pk_seq_tied < 128u && pk_seq_tied != note) pk_schedule(2, pk_seq_tied, 0, 0, ofs + late);
    pk_seq_tied = hold && note < 128u ? (uint8_t)note : 255u;
    if (flag & FS_ && pk_seq_last < 128u) {     /* glide: the note before it ends as this one takes the string over */
        pk_schedule(1, note, vel, 1, ofs + late);
        if (!hold) pk_schedule(2, note, 0, 0, ofs + late + pk_quarter * ticks / 24u * pk_pat.gate / 100u);
    } else {
        pk_play(note, vel, 0, ofs + late, ticks, pk_pat.gate, hold);
        if (flag & FT) pk_play(note, 80, 0, ofs + late + pk_quarter * ticks / 48u, ticks, pk_pat.gate / 2u, 0);
    }
    pk_seq_last = (uint8_t)note;
}

static void pk_cut(uint32_t note)               /* it stops now, or is not struck at all */
{
    uint32_t i;
    for (i = 0; i < PK_NSCHED; i++) if (pk_sched[i].kind && pk_sched[i].note == note) pk_sched[i].kind = 0;
    pk_note_off(note); pk_mo_put(0x80, note, 0);
    if (pk_seq_tied == note) pk_seq_tied = 255;
}
/* REC while the sequencer plays: a key goes into the step nearest to now. The note that step has already: it is muted
 * instead. A step that is still to come sounds when it comes; one just gone by is heard at once. */
static void pk_rec_note(uint32_t note, uint32_t vel)
{
    uint32_t ticks = pk_pat.ticks ? pk_pat.ticks : 6u, len = pk_pat.len && pk_pat.len <= 16u ? pk_pat.len : 16u;
    uint32_t half = (clk_tick - clk_tick_in) * 2u + clk_beat_cnt * 48u / (clk_q ? clk_q : pk_quarter);   /* now, in half ticks */
    uint32_t at = (half + ticks) / (2u * ticks), step = at % len, gone = at == half / (2u * ticks);
    int32_t was = pk_pat.note[step], n = (int32_t)note - (int32_t)pk_seq_root;
    uint32_t flag = vel >= 112u ? FA : 0u;
    if (gone && was != -128) pk_cut((uint32_t)((int32_t)pk_seq_root + was) & 127u);
    if (was == n) { n = -128; flag = 0; }
    pk_pat.note[step] = (int8_t)n; pk_pat.flag[step] = (uint8_t)flag;
    if (gone && n != -128) { pk_play(note, vel, 0, 0, ticks, pk_pat.gate, 0); pk_seq_last = (uint8_t)note; }
    pk_rq[pk_rq_w % 32u] = step << 16 | ((uint32_t)n & 255u) << 8 | flag;
    pk_rq_w++;
}

static void pk_held_del(uint32_t i)
{
    for (; i + 1u < pk_nheld; i++) pk_held[i] = pk_held[i + 1u];
    pk_nheld--;
}

static void pk_tick(uint32_t tick, uint32_t ofs, int running)
{
    if (pk_seq_on && running) pk_seq_tick(tick, ofs);
    else if (pk_arp_on) pk_arp_tick(tick, ofs);
}

/* once a block, first: the notes the main loop sent, our own ticks while the transport is stopped, the schedule */
static void pk_seq_audio(uint32_t n, int running)
{
    static uint32_t was_arp, was_seq, was_run;
    uint32_t seq_act = pk_seq_on && running;
    if (was_arp != pk_arp_on || was_seq != pk_seq_on || (was_run && !running)) {   /* a mode changed, or STOP: let go
                                                 * (not on PLAY: the first step is already in the schedule) */
        pk_sched_clear();
        pk_all_off();
        pk_nheld = 0;
        pk_seq_step = 255; pk_seq_last = 255; pk_seq_tied = 255;
        pk_rec = 0; pk_hold = 0;
    }
    was_arp = pk_arp_on; was_seq = pk_seq_on; was_run = (uint32_t)running;
    while (pk_ev_r != pk_ev_w) {
        uint32_t e = pk_evq[pk_ev_r % PK_QN], kind = e >> 16, note = e >> 8 & 127u, vel = e & 127u, i;
        pk_ev_r++;
        if (kind == 3u) {
            pk_sched_clear(); pk_all_off(); pk_nheld = 0; pk_seq_tied = 255; pk_hold = 0;
            pk_down[0] = pk_down[1] = pk_down[2] = pk_down[3] = 0;
            continue;
        }
        if (kind == 1u) pk_down[note >> 5] |= 1u << (note & 31u);
        else if (kind == 2u) pk_down[note >> 5] &= ~(1u << (note & 31u));
        if (kind == 4u) {
            if (seq_act) pk_rec ^= 1u;
            else if (pk_arp_on) {
                pk_hold ^= 1u;
                for (i = 0; !pk_hold && i < pk_nheld;)   /* let go: only what is still under a finger stays */
                    if (pk_down[pk_held[i] >> 5] >> (pk_held[i] & 31u) & 1u) i++; else pk_held_del(i);
            }
            continue;
        }
        if (seq_act) {
            if (kind == 1u) { if (pk_rec) pk_rec_note(note, vel); else pk_seq_root = note; }
            continue;
        }
        if (!pk_arp_on) {
            if (kind == 1u) pk_note_on(note, vel, 0, 0); else pk_note_off(note);
            continue;
        }
        for (i = 0; i < pk_nheld; i++) if (pk_held[i] == note) break;
        if (i < pk_nheld) {                     /* one it has: let go, or with HOLD on, pressed again */
            if (kind == (pk_hold ? 1u : 2u)) pk_held_del(i);
        } else if (kind == 1u && pk_nheld < 16u) {
            pk_held[pk_nheld++] = (uint8_t)note;
            if (pk_nheld == 1u) {               /* the first key: the pattern starts here */
                pk_arp_step = pk_arp_pos = 0; pk_arp_dir = 1;
                pk_arp_start = 1;
            }
        }
    }
    if (!running) {                             /* our own ticks, at the tempo */
        uint32_t per = pk_quarter / 24u, f = 0;
        if (pk_arp_start) { pk_arp_start = 0; pk_arp_t0 = pk_free_tick; pk_free_acc = per; }   /* (the first note now) */
        for (;;) {
            uint32_t togo = per > pk_free_acc ? per - pk_free_acc : 0u;
            if (togo >= n - f) { pk_free_acc += n - f; break; }
            f += togo; pk_free_acc = 0;
            pk_tick(pk_free_tick++, f, 0);
        }
    } else if (pk_arp_start) { pk_arp_start = 0; pk_arp_t0 = 0; }   /* (with the transport: on its grid) */
    pk_sched_run(n);
}
