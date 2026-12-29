# Lil Nessy

**A finite-difference string synth for the M-VAVE FM-1.**

Each string is a grid: a row of points worked out step by step from the equation of a stiff, lossy string, the
explicit scheme that the string codes of [NESS](https://github.com/Edinburgh-Acoustics-and-Audio-Group/ness) are
built on, cut down until six of them fit in this chip's 5.8 ms. Round the string: eight pages of four knobs, 48
sounds, a looping exciter, an arpeggiator and a sequencer, and a screen that draws the string itself.

The earlier version, with a digital waveguide (Karplus-Strong) for a string, lives on as **Pluckd KS**. It bends up
as well as down and is brighter at the bottom; this one is the grid, with what a grid does.

What a grid does:

- **The string only tunes down.** A grid is cut for the pitch at the moment a note is struck. From there the
  string can be slackened to nothing (the peg, the whammy, a slide in the sequencer), never tightened. Turn the peg
  up while a note sounds and that note stays where it is; the next note is struck at the new pitch. A sequencer
  slide to a higher note is a new note.
- **A slack string goes hollow.** Let down, the grid's upper modes fall behind the harmonics (mode p of N sits at
  asin(lam sin(p pi / 2N)), not p times the first). The fundamental stays exact; the partials above it go flat and
  bell-like, more the further down. That is the grid's own sound.
- **The partials are counted.** A grid of N intervals has N - 1 modes and no more. A voice runs at half the sample
  rate or less, so nothing is above 11 kHz, and low notes have fewer partials than Pluckd KS's.
- **Voices share a budget.** A string costs its points times its rate. When the strings sounding would cost more
  than the chip has, a new note gets a coarser grid: a line alone is bright, the sixth note of a chord is duller.
- **The parts are the real ones.** STIFF is the stiffness term of the equation. BUZZ is a barrier the string meets
  by the bridge. The bow is friction that sticks and slips. The EBow pushes the string the way it already moves.
  The line on the screen is the grid itself, point by point.
- A very stiff string has a lowest pitch: with no tension left it is a bar, and stays there (PYLON stops about
  seven semitones down).

The 48 sounds were first set up for Pluckd KS's waveguide. They play here, at about the same levels, but they are
not the same sounds and have not been retuned by ear.

![switching on](docs/img/splash.png) ![STRING](docs/img/string.png) ![the field](docs/img/wide.png) ![LOOP](docs/img/loop.png)
![ARP](docs/img/arp.png) ![SEQ](docs/img/seq.png) ![BEND](docs/img/bend.png)

> **Status: 0.10, not yet on hardware.** The package builds and passes its checks. Everything here runs in the host simulator and in the browser, from the same C
> file that builds the firmware, and the tests below pass. It has **not been on an FM-1 yet**. The first install is
> the first hardware test: read [First time on the hardware](#first-time-on-the-hardware) before you flash.

## Try it, then install it

`lil-nessy.html` is one file. Open it in Chrome or Edge:

- **POWER ON** runs the firmware in the page (WebAssembly): the screen, the lights, the keys, the knobs, the sound.
- **Install** writes a built package to an FM-1 over USB (WebMIDI with SysEx). The protocol is Felucca's.

`web/build.sh` makes the page (`build/web/lil-nessy.html`). If `build/lilnessy*.fwsc` exists, the page carries it and
installs with one press; if not, the page asks for the `.fwsc` file.

The package itself needs JieLi's compiler. Three ways to get it:

1. **Let GitHub build it.** Push this tree to a GitHub repository, open Actions, run the `release` workflow. Its
   artifact `lilnessy` holds `lilnessy.fwsc` and `lil-nessy.html` with the package inside. A tag `v0.5` makes a release.
2. **Build it yourself.** Linux x86-64, or macOS / Windows with Docker: see [Building](#building).
3. Install the `.fwsc` from the command line: `python3 tools/fm1_install.py build/lilnessy.fwsc`.

## Playing

| | |
| --- | --- |
| Keys | The string, 6 voices. **OCT- / OCT+**: the octave |
| **PRESETS** | The sound: 48 factory strings, then 16 of your own |
| **ALGORITHM** | The **peg**: the whole instrument a semitone a click, -60 .. +60. With EDIT held: an octave a click |
| **REC** | The sequencer playing: **record**, on / off. The arp on: **hold**, on / off. Otherwise, held: the **whammy**, a bend to RANGE at GLIDE's speed, back when you let go; tapped: the peg back to 0 |
| **EDIT** | Tapped: the EDIT page, then TUNING, then back. Held with something else: fine knobs, octaves on the peg, steps on SEQ |
| **SELECT** | The tempo |
| **KNOB 1-4** | The page's four values. With EDIT held: fine |
| **HOME SEL ENV LFO FX** | The five sound pages (below). HOME again: the field over the whole screen |
| **ARP** | The arp's page; ARP again: on / off. Hold keys |
| **SEQ** | The sequencer's page; SEQ again: on / off. It plays with PLAY; the last key pressed is its root |
| **GLO** | MIDI channel, SYNC, TEMPO, VIEW, and the processor meter |
| **PLAY** | The transport. A MIDI clock coming in leads |
| **SAVE** | PRESETS then picks one of 16 user places, SAVE again writes; any other button leaves |

### The pages

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| **STRING** (HOME) | DECAY: how long it rings, 0.08 s .. 32 s, INF | RING: how long after the key is up; OPEN = let ring | BRIGHT: how fast the highs die | STIFF: a stiff string, partials go sharp; at the top a bar or a wire |
| **EXCITER** (SEL) | TYPE: PLUCK, PICK, MALLET, SCRAPE, BOW, EBOW | HARD: the exciter's brightness | PICK: where along the string it is struck | PICKUP: where it is heard, OFF .. the bridge |
| **LOOP** (ENV) | RATE: ONCE, 1/1 .. 1/32 of the tempo, 0.5 .. 32 Hz | SHAPE: fall, rise, peak, gate, dice | WIDTH: how much of the cycle | AMOUNT: how hard |
| **BEND** (LFO) | RANGE: the whammy's and the MIDI wheel's reach, -60 .. +60 | GLIDE: how slowly a bend arrives | TWANG: a hard pluck pulls the pitch up | VIB: vibrato |
| **FX** | BUZZ: the string meets the bridge | DRIVE | ECHO | TIME: 1/16 .. dotted 1/4 |
| **EDIT** (EDIT) | VIB HZ: the vibrato's rate, 0.1 .. 20.0 | T.ATK: how long TWANG takes to rise, 0 .. 5 s | T.DEC: how long it takes to fall, 5 ms .. 5 s, or STRING: with the string's level | VOICES: MONO, 2 .. 6 |
| **TUNING** (EDIT twice) | JUST: OFF, ON | TONIC: C .. B | STYLE: 5-LIM, PYTHAG, 7-LIM, HARMON, WTP | DETUNE: the strings apart from each other |

EDIT's four values and DETUNE belong to the sound and are saved with it.

**MONO** has portamento always on: every note is struck and glides from the one before, legato or not. With 2 to 5
voices a note glides when it takes over a string that still sounds; with 6, only when that string's key is still down.
GLIDE is the speed (0: none). A string on its way is moved from grid to grid (`pk_regrid`), so it can glide up, and
stays bright on the way down. **DETUNE** gives each string an error of its own and a slow drift, up to a semitone at 127.

The other three on **TUNING** are just intonation, and belong to the instrument: the tonic keeps its equal-tempered pitch, the other keys take whole-number ratios above it from the next
note on. The styles are the asymmetric five-limit scale, a Pythagorean chain of fifths, Kraig Grady's Centaur, Wendy
Carlos's harmonic scale, and La Monte Young's *The Well-Tuned Piano*; `tools/gen_pk_tables.py` holds the ratios, the
manual in the page lists them, the page's sources cite them.

**LOOP** is the exciter's envelope. With RATE at ONCE it runs through one time after the strike (a noise tail under
a pluck, AMOUNT its level). At any other RATE it goes round for as long as the key is held and lets noise into
the string again and again: a tremolo pick, a swell, a gated scrape, bursts of any size. With SCRAPE, BOW and EBOW it
shapes what is held instead.

**The bend** has three hands: the peg (it stays where you leave it), the whammy (it springs back), a MIDI pitch
wheel (RANGE is its reach too). Here they only let the string down. Upward they do nothing to a note that sounds,
unless room was left for it: a note is struck on a grid cut for its pitch plus TWANG, VIB and an upward RANGE, and
the more room, the slacker (and hollower) the string is at rest. The peg set before a note is that note's pitch,
up to about 1.8 kHz. Downward there is no end: at -60 the string is all but slack, and quiet, since the bridge
feels tension times slope.

### The screen

The line across the field is the string, and while you play nothing else is there but two small line drawings
in the same green, a pixel wide.
The line is not a level meter and not the output's waveform: it is the grid, the string's points joined up,
bridge at one edge and nut at the other, looked at once a frame at a phase that creeps round the period (slow
motion: one period of the note takes about two and a half seconds on the screen). A PICK shows as a kink running
to the end and back, a MALLET as a bump, a BOW as a corner going round.

Nessie lives at the string's quiet end, and is only there while the line is still. The moment it moves she dives (all
of her is under within about an eighth of a second) and nothing of her is drawn until the line has been still for
0.7 s; then she comes up, head first. While nothing happens she breathes, blinks and sways, and every couple of seconds
does one of seven things: looks round, sings, catches a fish, rolls a wave down her back, sinks to her eyes, flicks her
tail, yawns. Each comes once before any comes again. Left alone for 45 seconds she falls asleep; a button or a knob
wakes her. When the tempo runs over a still string she bobs on the beat. She is drawn by
[`firmware/src/pk_nessie.h`](firmware/src/pk_nessie.h).

Over the string, at the PICK position, stands whatever sets it going, and the drawing follows TYPE:

| TYPE | drawing | what it does at a note |
|---|---|---|
| PLUCK | a hand, one finger out and down | flicks from the wrist, a little, one way and then the other |
| PICK | a plectrum | the same |
| MALLET | a piano hammer, felt down | lifts and taps |
| SCRAPE, HARD 64 and up | a comb of teeth | rasps from side to side while the key is held |
| SCRAPE, HARD under 64 | three streams of air (WINDHARP) | flows while the key is held |
| BOW | a whole small bow | is drawn there and back while the key is held |
| EBOW | an EBow's shell | its field pulses while the key is held |

They keep their height and do not touch the line; they are dim at rest and bright while they move. The swing runs by
the clock in steps of 10 ms (the screen draws at once on a note and every 20 ms while something swings). The pickup sits under the line
at the PICKUP position, and is gone when PICKUP is OFF. Neither follows the string. Each sound's picture, made of
marks, shows above its name for a moment when the sound changes; the maker's mark is the switch-on screen.

### The arp and the sequencer

16 arp presets (KNOB 1 on the ARP page; RATE, OCT and GATE can then be changed): RISE, FALL, ROCKER, PINCH, RAIN, STRUM, FOLK, GALLOP, CLAVE, 3-3-2, OCTAVIA, CASCADE, HARP, SWUNG, DRUNK, PEDAL. Each is a
note order with a 16-step rhythm, accents and octave jumps; the page shows the rhythm.

66 numbered patterns, then 16 of your own (KNOB 1 on the SEQ page; RATE, LEN, GATE): BERLIN, KOTO, RAGA, 3-3-2 B, SLIDER, MOTORIK, WALKER, PHASE, QUINT, BOUNCE, SPARSE, BLUES, WHOLE, GAMELAN, LOWLINE, STAIRS, DORIAN, PHRYG, LYDIAN, HIJAZ, PENTA, OCTAVES, TRIPLET, WALTZ, SEVEN, OFFBEAT, GLISS, BENDER, ROLLS, HABANRA, CLAVE, BAIAO, MINOR, MAJ7, DIMIN, CHROMA, FWDROLL, ALBERTI, DESCEND, ANCHOR, SYNCO, SPACE, MEEND, ELEVEN. A step can be a note, a rest,
an accent, a ratchet, or a **slide**: the string is not struck again, it glides to the new note. On the SEQ page,
**EDIT + a white key** turns that step on or off (the 16 white keys are the 16 steps, and light up as them), and
KNOB 1 with EDIT still held sets its note. A factory pattern that is changed goes on as USER 1 .. 16, in the first empty place, and is kept.
EDIT + REC empties a pattern of yours, or opens an empty one.

**REC with the sequencer playing** records: a key goes into the step nearest to the moment it is played. The note that
step already has: the step is muted instead, and pressed once more it is back. **REC with the arp on** is HOLD: the keys
that are down go on playing, and every key is a switch until REC is pressed again. STOP ends both.

The last 22 are dance figures, written for this firmware from the common progressions of each style (none is taken
from a record). Trance, a progression a bar at four steps a chord, with its bass and gate figures: ANTHEM, UPLIFT, EPIC, POPAXIS, CIRCLE, ANDALUZ, RISEUP, SUNRISE, GATED, ROLLBAS, OFFPROG, STABS, ACIDLN, TRIPLE, BREAKDN.
Progressive house, plucked arps over sevenths and ninths with a note held on top: TOPPED, NEON, OFFPLK, DRIFT, MINOR9, PROGHS, BITLINE.
Press a key to move the whole progression to another root.

What the arp and the sequencer play goes out over USB-MIDI.

### The sounds

| | |
| --- | --- |
| Plucked | 01 NYLON, 02 STEEL, 03 MUTED, 04 JAZZBOX, 05 TWANGER, 06 HARP, 07 KOTO, 08 BANJO, 09 OUD, 10 MANDOLIN, 11 UKULELE, 12 TWELVE |
| Bass | 13 UPRIGHT, 14 PBASS, 15 SLAP, 16 FRETLESS, 17 SUBWIRE |
| Struck | 18 CLAV, 19 DULCIMER, 20 FELT, 21 QUILL, 22 CIMBALOM, 23 MUSICBOX, 24 TINE, 25 KALIMBA |
| Buzzing and bent | 26 SITAR, 27 TANPURA, 28 SHAMISEN, 29 GUZHENG, 30 BERIMBAU, 31 SAZ |
| Held | 32 BOWED, 33 CELLO, 34 SCRAPER, 35 EBOW, 36 GLASSBOW, 37 WINDHARP |
| Looped | 38 TREMOLO, 39 RATCHET, 40 SWELLS, 41 PULSAR, 42 DICEPICK, 43 BUZZSAW, 44 HEARTBEAT |
| Extreme | 45 DIVEBOMB, 46 WHALE, 47 PYLON, 48 RUBBER |

Each is a row of 20 numbers in [`firmware/src/pk_presets.h`](firmware/src/pk_presets.h). They were written from the
model's behaviour and its measurements, not by ear: expect to retune them once you can hear the instrument.

### MIDI

In, over USB and the TRS jack: notes with velocity, pitch bend, mod wheel (vibrato), sustain, CC 7, all notes off;
**CC 20 .. 39** are the 20 values in the pages' order; a program change picks the sound. A MIDI clock leads the
tempo (SYNC AUTO). Out, over USB: the keys, or what the arp and the sequencer play.

## How the string works

[`firmware/src/pk_string.h`](firmware/src/pk_string.h). A voice is N + 1 points, both ends hinged, and a step is

    u+ = 2u - u-  +  lam2 D2 u  -  mu2 D4 u

with D2 and D4 the second and fourth differences along the string: tension and stiffness, stable while
lam2 + 4 mu2 <= 1. That is one multiply a point, two with stiffness. NESS's scheme carries the two losses in the
same line; here they are split off and applied every fourth step for four steps at once (each point gives up a
part of itself: DECAY and RING; and moves a little towards its neighbours' mean: BRIGHT), rounded by chance so
that a quiet string still dies.

The pitch is exact on any grid, stiff or not: the scheme's first mode sits where
sin^2(pi / P) = lam2 s + 4 mu2 s^2, s = sin^2(pi / 2N), and lam2 is solved from that in fixed point every control
interval (`pk_lam2`). A voice runs at 1/2 .. 1/32 of the sample rate, whichever makes its string 16 .. 32 intervals
at the pitch it is struck at, fewer if the stiffness needs it or the budget is spent (`pk_grid`).

PLUCK and PICK add a triangle to the string, its corner at the PICK point (rounded for a finger). MALLET is a
raised cosine of force. SCRAPE is noise as force. BOW is friction in two states, worked out implicitly at one
point: the force that would carry the point along at the bow's speed, held if the bow can hold it, a fifth of the
limit if not. EBOW adds a part of the point's own velocity, less as the level asked for is neared. The output is
the slope at the bridge times the tension left, or the velocity under the PICKUP. There is no float anywhere: the
chip has none.

It is not NESS: no modal or implicit schemes, no nonlinear string, no soundboard, no collisions beyond the one
barrier, and losses that NESS would not split. It is the same family of scheme, at the size this chip can run.

## First time on the hardware

Things only an FM-1 can tell:

- **Does it fit the audio interrupt?** Six voices take about 1,400 x86 instructions a sample in the simulator;
  Dinghy's yardstick for what fits is 1,000 .. 1,500. The **GLOBAL page shows `cpu` and `pk`** (mean and peak, percent
  of the 5.8 ms a render may take) and `v`, the voices in use. If renders run late, Lil Nessy gives up a voice at a time
  instead of stalling; `v` then reads under 6 until the next PRESETS turn. If it reads under 6 often, lower `PK_NV`.
- **Does the build pass its checks?** `./build.sh` fails, saying why, if the image, the RAM or the pool is too big,
  or if a constant looks like a ROM address ([docs/RULES.md](docs/RULES.md)). Lil Nessy puts about 260 KB of the 336 KB
  pool to use (the echo, the canvas).
- **The screen's speed.** A frame goes out every 40 ms, only the rows that changed.
- **The package identity.** Lil Nessy uses `FM-1_97N` (Pluckd KS: 96N). The hub's list was not checked for a clash: look before you
  publish, and change `BOARD_PREFIX` in `tools/build.py` if 97 is taken.
- **Newer FM-1s** (the UC25HQ80 flash, the newer screen) are handled by Dinghy 0.6.1's platform, which this is.

If it does not start: hold **OCT-** while switching on for the USB rescue and install something else. An FM-1 that
crashes twice at boot goes there by itself. [docs/RULES.md](docs/RULES.md) has the rest.

## Building

As Dinghy: Linux x86-64, or macOS / Windows with Docker (the build then runs JieLi's tools in a container).

```sh
pip3 install Pillow mido python-rtmidi numpy
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                                  # -> build/lilnessy.fwsc (identity FM-1_970)
./build.sh --release 0.5                    # -> build/lilnessy-0.5.fwsc
web/build.sh                                # -> build/web/lil-nessy.html, with the package inside
```

Without the toolchain you can still run everything but the device build:

```sh
tests/run_host.sh tests/scripts/tour.txt    # the firmware on this computer: build/host/lilnessy.wav and screens
web/build.sh                                # the page (needs clang with the wasm32 target, and wasm-ld)
sh tests/run_tests.sh                       # the tests
```

## Tests

`sh tests/run_tests.sh`: the string in tune to within 2 cents over five and a half octaves, soft to very stiff; the
peg on the octave; all 48 sounds under six notes and the peg's whole range; silence after a muted note; no trace of Nessie while the line moves; the vibrato's rate, TWANG's envelope, the number of voices; the
portamento up, down and on a stolen string; DETUNE; all 60 just
intervals to within 2 cents; recording, muting and HOLD; the arp's
and the sequencer's timing; the chip's rules (the whole app compiled for a stand-in 32-bit target must call no float
and no 64-bit division helper); the MIDI clock lock; the backup protocol. With a built package it also runs
Dinghy's tests of the update path.

## What it is built on

Lil Nessy is [Dinghy](https://github.com/zvenson/dinghy) (zvenson) with another app on top: the platform, the update
path, the USB rescue, the storage, the clock and MIDI kit are Dinghy's, which stands on
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) and
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89). `docs/API.md`, `docs/RULES.md` and
`docs/NEWER-FM1-SCREEN.md` are Dinghy's and describe that platform. The SMK-37 board layer is still in the tree but
Lil Nessy is not built or tested for it.

GPL-3.0-only; see [LICENSING.md](LICENSING.md). No warranty. Not made or endorsed by M-VAVE.
