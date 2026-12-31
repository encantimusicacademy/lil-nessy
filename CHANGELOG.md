# Changelog

## 0.11

- No more inharmonic tones above a bright note. A string runs at 1/2 to 1/32 of the sample rate, and its samples were
  joined by straight lines: that left images of its partials, mirrored round 5.5, 11 and 22 kHz, clearest with PICK, a
  high BRIGHT and several strings ringing. A half-band filter (`pk_up2`) takes them out. Below half a string's own
  rate the sounds have the same level and tone as before.
- A string that changes its grid while it glides does so without a step.

## 0.10

- One voice is MONO, with portamento always on: every note glides from the one before, at GLIDE's speed. With 2 to 5
  voices a note glides when it takes over a sounding string, with 6 when it takes one whose key is still down.
- A sounding string can go over to another grid (`pk_regrid`), which is how it glides up, and stays bright gliding down.
- DETUNE on the TUNING page: each string has an error and a slow drift of its own. Kept with the sound.
- The tunings 5-LIMIT and 7-LIMIT are written 5-LIM and 7-LIM, to leave room for DETUNE.
- Settings and user sounds saved by 0.8 and 0.9 are read. With 6 voices and DETUNE at 0, the 48 sounds are as in 0.9.

## 0.9

- EDIT, tapped, opens a page: the vibrato's rate, an attack and a decay for TWANG, the number of voices. They are
  kept with the sound. Tapped again: TUNING, just intonation with a tonic and five styles. Held with something else,
  EDIT does what it did.
- REC records while the sequencer plays (a key goes to the nearest step; the note a step already has mutes it), and
  is a HOLD switch while the arp is on. The whammy and the peg's reset are there when neither runs.
- 16 USER patterns instead of one that was lost at a turn of the knob. EDIT + REC empties one.
- The patterns are numbered.
- The vibrato ran at 1.26 Hz, not the 5.5 Hz it said. It is 5.5 Hz now. That changes the ten sounds that use VIB (OUD,
  TWELVE, FRETLESS, TINE, GUZHENG, BOWED, CELLO, EBOW, WINDHARP, WHALE); set VIB HZ to 1.3 for how they were.
- A note tied to a slide ends if the slide is muted, and the end of a slid note goes out over MIDI.
- Nessie's humps are further apart.
- Settings and user sounds saved by 0.8 are read.

## 0.8

- Nessie goes under the moment the string moves, all of her, and nothing of her shows until the line has been still
  for 0.7 s. Then she comes up, head first.
- She is bigger and drawn anew: line art as thick as the string, a round head with a side and a front, eyes that
  blink and smile, a neck that bends, two humps and a tail (`pk_nessie.h`).
- Seven idle acts (look round, sing, catch a fish, roll, peek, flick the tail, yawn), sleep after 45 s untouched, and
  a bob on the beat when the tempo runs over a still string.

## 0.7

- The page number at the end of the rule (7/8) is gone: beside the step strip it read as a time signature.
- Nessie lives on the string, at its quiet end: her head by the nut, looking back along it, her humps further out.
  Each part of her rides the line where it is, and she nods on the beat when the tempo runs.
- PLUCK's drawing is a whole hand with one finger out; it flicks from the wrist,
  a little, like the plectrum. (The crooked finger is gone.)
- The TYPE knob goes round: past EBOW it is PLUCK again, and back the other way.
- 22 more sequencer patterns (66 in all): trance progressions, basses and gates, and progressive-house arps.
  A saved setting that pointed at USER (number 45 before) now points at ANTHEM.
- Pluckd is Lil Nessy from here on (the page is `lil-nessy.html`, the files `lilnessy.*`). The waveguide version
  stays Pluckd KS. The header reads LIL NESSY; the save line is shorter to make room.
- The PLUCK page is the EXCITER page.
- The banner at a change of sound shows the exciter's drawing beside the name.
- The demo page: EDIT latches on a click and follows the Shift key (a mouse cannot hold two things).

Below, the project is still called Pluckd, as it was.

## 0.6

- The finite-difference string is Pluckd from here on. The waveguide version carries on beside it as Pluckd KS.
- The banner at a change of sound names its exciter under the sound's name.
- The demo page carries the manual (a panel, `?` or M), written for this string, and its sources.

## fd-0.1 (the finite-difference string, as a fork called Pluckd FD)

- Pluckd FD: Pluckd 0.5 with the waveguide taken out and a finite-difference string put in (`pk_string.h`): the
  explicit stiff-string scheme, the losses split off, sub-rate grids of 6 .. 32 intervals, a shared budget of
  points for the six voices.
- The string tunes down only; a slide up is a new note; the bridge output falls with the tension.
- The bow is stick-slip friction, the EBow velocity feedback, BUZZ a barrier, all at points of the grid.
- The screen's line is the grid's own points.
- Its own settings tag and package identity (FM-1_97N), so it does not read Pluckd's settings.

What follows is the history up to that fork, which Pluckd KS shares.

## 0.5

- The plectrum's flick is a swing: thrown to one side the moment a note sounds (the other side at the next), then
  back and forth to rest over a third of a second, in steps of 3 degrees every 10 ms. The screen draws at once on
  a note and every 20 ms while something swings; the string's slow motion keeps its speed whatever the frame rate.
- A drawing for each kind of exciter, following TYPE: a soft floppy plectrum (PLUCK), a hard one (PICK), piano hammer
  (MALLET), scraper, a whole small bow,
  EBow, and air for a soft SCRAPE (HARD under 64) as in WINDHARP. The bow, the scraper, the EBow and the air move
  for as long as a key is held.

## 0.4

- The plectrum and the pickup are line art in the screen's own green, a pixel wide, nothing filled: an outline of
  a plectrum, and a box with four pole pieces.
- The plectrum keeps its height. At a note it flicks to one side and then the other, and brightens while it does;
  it does not touch the string.

## 0.3

- The field while you play: the string, the plectrum, the pickup, nothing else. The maker's mark is the switch-on
  screen only; a sound's picture shows only with its name when the sound changes.
- The plectrum and the pickup are small pixel pictures that keep their places. The plectrum dips through the line at
  every note; the pickup moves with PICKUP and is gone at OFF.
- 44 sequencer patterns (were 16): modes and scales, arpeggios, odd lengths (5, 7/8, 11, 12), triplets, a
  waltz, clave and baiao rhythms, slides and rolls.

## 0.2

- The field is one line: the string itself, in slow motion. The line shows where the string is (the wave in the
  delay line summed once along its length, both ends pinned), looked at once a frame at a phase that creeps round
  the period, so a pick's kink and a mallet's bump can be watched travelling. The text behind it is gone.
- The plectrum is a small wedge over the PICK position that comes down with the exciter; the PICKUP a wedge under
  the string.
- Every factory sound has a picture made of marks (no letters), in the field's corner and over its name when the
  sound changes. `tools/gen_pk_art.py` holds them.
- The Encanti mark, turned into marks in the firmware's own font: the switch-on screen, and behind the string while
  nothing sounds. The page shows it on its power button.

## 0.1

The first version. It runs in the host simulator and in the browser; it has not been on an FM-1 yet.

- The string: a digital waveguide per voice, 6 voices, integers only. DECAY, RING, BRIGHT, STIFF; six exciters
  (PLUCK, PICK, MALLET, SCRAPE, BOW, EBOW) with HARD, PICK and PICKUP positions; BUZZ, DRIVE, a tempo echo.
- LOOP: the exciter's envelope going round while a key is held (RATE synced or free, SHAPE, WIDTH, AMOUNT).
- The bend: a tuning peg on ALGORITHM (-60 .. +60 semitones), a whammy on REC (RANGE, GLIDE), TWANG, VIB, the MIDI
  wheel. A voice started low runs at a fraction of the sample rate, down to about 1.4 Hz; the top is about 5.5 kHz.
- 48 factory sounds, 16 user places. 16 arp presets, 16 sequencer patterns and one of your own.
- The screen: a 30 x 15 grid of type; the string is spelled with the sound's name and moves with the real wave.
- One page (web/build.sh) that plays the firmware in a browser and installs a built package over WebMIDI.
- A processor meter on the GLOBAL page, and a guard that gives up a voice when renders run late.
