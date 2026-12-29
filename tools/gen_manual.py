# SPDX-License-Identifier: GPL-3.0-only
"""The parameter manual shown inside the demo page."""
import html,re,sys
def T(rows, head=("knob","parameter","range","what it does")):
    o=['<table><thead><tr>'+''.join(f'<th>{h}</th>' for h in head)+'</tr></thead><tbody>']
    for r in rows: o.append('<tr>'+''.join(f'<td>{c}</td>' for c in r)+'</tr>')
    o.append('</tbody></table>'); return '\n'.join(o)
c=lambda s:f'<code>{html.escape(s)}</code>'
S=[]
S.append(("around","Getting around",'''<p>Each page shows four parameters, one per knob (KNOB 1 to 4, left to right). Sound parameters run 0 to 127 unless noted. A knob detent moves a 0 to 127 value by 3; hold EDIT to move by 1.</p>'''+T([
("HOME, SEL, ENV, LFO, FX","Open the STRING, EXCITER, LOOP, BEND and FX pages. HOME pressed again on STRING toggles the wide view."),
("ARP, SEQ","Open that page. Pressed again while on the page, switch the arp or sequencer on and off."),
("GLO","Opens GLOBAL; pressed again, returns to STRING."),
("PRESETS","Picks the sound: 48 factory sounds, then 16 user slots."),
("ALGORITHM","The tuning peg, -60 to +60 semitones. With EDIT held it moves an octave a detent."),
("REC","Three jobs. While the sequencer plays: record, on and off. While the arp is on: hold, on and off. Otherwise the whammy: while held, the pitch bends by RANGE, and a short tap resets the peg to 0."),
("EDIT","Tapped: the EDIT page, then TUNING, then back. Held: finer knobs, and the steps on SEQ."),
("SELECT","Tempo, 40 to 240 BPM."),
("PLAY","Starts and stops the clock (arp and sequencer)."),
("SAVE","Press, pick a user slot with PRESETS, press SAVE again to write. Any other button cancels."),
("Octave down / up","Shifts the keyboard, -3 to +3 octaves."),
],("control","what it does"))+'''<p>Over MIDI, CC 20 to 39 are the twenty sound parameters in page order, and program change picks the sound (program 0 is sound 01).</p>'''))
S.append(("string","STRING (HOME)",'<p>The string itself: how long it rings and how it loses energy.</p>'+T([
("1","DECAY","0 to 126, INF","How long the string rings while the key is held: a T60 of about 0.08 s at 0 up to 32 s at 126. INF (127) has no loss at all."),
("2","RING","0 to 126, OPEN","How long it rings after the key is released: about 0.02 s at 0 (a hard mute) up to 32 s. OPEN (127) ignores the release and lets DECAY carry on. If DECAY is already shorter than RING, DECAY wins."),
("3","BRIGHT","0 to 127","How fast the high partials die relative to the fundamental. 127 loses nothing extra in the highs; low values give a dull, quickly darkening string. It follows the keyboard so highs die at a similar pace on every note."),
("4","STIFF","0 to 127","Stiffness: pushes the upper partials sharp, as on a thick string or a bar. Low values are a slight piano-like stretch; high values are bell and tine sounds. The fundamental stays in tune."),
])))
S.append(("pluck","EXCITER (SEL)",'<p>What sets the string going, and where it is heard.</p>'+T([
("1","TYPE","6 kinds","The exciter. The knob goes round: past EBOW it is PLUCK again. PLUCK: a burst of noise one period long, the soft classic pluck. PICK: a short sharp impulse. MALLET: a rounded bump, like a hammer. SCRAPE: continuous noise while the key is held. BOW: a sawtooth drive at the note's pitch while held. EBOW: feedback that sustains the string while held. The drawing over the string on screen follows TYPE."),
("2","HARD","0 to 127","Brightness of the exciter: a low-pass on it from about 150 Hz (0) to fully open (127). For MALLET it also sets the strike length: harder is shorter. It tracks the keyboard slightly so high notes are not duller."),
("3","PICK","0 to 127","Where along the string the exciter acts: 0 at the bridge, 127 at the middle. It removes the partials that have a node there, so near the bridge is thin and nasal, the middle is hollow. The pick drawing moves with it."),
("4","PICKUP","OFF, 1 to 127","Where the string is heard. OFF takes the output straight from the string. Otherwise a pickup position: 1 is at the middle, 127 is by the bridge. Like PICK, it combs out partials by position. The pickup drawing moves with it and disappears at OFF."),
])))
S.append(("loop","LOOP (ENV)",'<p>The exciter\'s envelope. It decides how much exciter gets into the string over time, either once after the strike or round and round while the key is held. The strip above the knobs draws the envelope over one cycle with a marker at the current position.</p>'+T([
("1","RATE","ONCE, 8 synced, 11 free","ONCE runs the envelope a single time after the strike. Synced rates loop it in time with the tempo: 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32. Free rates loop it at 0.5, 1, 2, 3, 4, 6, 8, 12, 16, 24 or 32 Hz."),
("2","SHAPE","5 shapes",f"The envelope's contour within its WIDTH. {c(chr(92)+'_')} falls away like a pluck. {c('_/')} swells up. {c('/'+chr(92))} rises then falls. {c('[]')} is a flat gate, full level for the whole width. {c('?'+chr(92))} is the falling shape at a different random height each cycle."),
("3","WIDTH","0 to 127","How long the envelope lasts. Looping: the share of each cycle it fills, from 1/128 of the cycle to all of it; the rest of the cycle is silent. ONCE: its length, about 10 ms to 2.5 s."),
("4","AMOUNT","0 to 127","How much the envelope lets in. With PLUCK, PICK and MALLET it is the level of noise fed into the string: at ONCE a noise tail under the strike, when looping a re-excitation every cycle (tremolo picking, swells, bursts). With SCRAPE, BOW and EBOW when looping it is the depth of the held drive; at ONCE those three ignore it and stay at full for as long as the key is down."),
])+'<p>A quick way to hear SHAPE: pick TREMOLO, set RATE to 1/8 and WIDTH to about 60, then step through the five shapes while holding a key.</p>'))
S.append(("bend","BEND (LFO)",'<p>Everything that moves the pitch.</p>'+T([
("1","RANGE","-60 to +60 st","How far the whammy (REC held, with the arp off and the sequencer stopped) bends, and in which direction. It is also the reach of a MIDI pitch wheel; at 0 the wheel gets 2 semitones. Moves one semitone a detent."),
("2","GLIDE","0 to 127","How fast bends arrive: the peg, the whammy and the wheel are all slewed by it, from about 1 ms (0) to 2.5 s (127). It also sets the speed of sequencer slide steps, and of the portamento (see VOICES on the EDIT page)."),
("3","TWANG","0 to 127","Pitch that follows loudness: a hard strike starts sharp and settles as the string dies, as a real string does when stretched (or in a time of its own: T.ATK and T.DEC on the EDIT page). About 0.1 semitone per unit at full level, so 6 is a subtle guitar twang and 127 is a full octave drop."),
("4","VIB","0 to 127","Vibrato, up to about 2 semitones each way at 127. The MIDI mod wheel adds to it. Its rate is VIB HZ on the EDIT page, 5.5 Hz to begin with."),
])))
S.append(("fx","FX",T([
("1","BUZZ","0 to 127","The string meeting the bridge on one side, as on a sitar or tanpura. 0 is off. Raising it lowers the point where the string touches, so more of each cycle buzzes and the sound gains a bright, rattling edge. It acts inside the string, so it changes with level as the note decays."),
("2","DRIVE","0 to 127","Gain into a soft clipper on the mixed output, from clean (0) to about 8 times (127). It acts on all voices together, so chords intermodulate."),
("3","ECHO","0 to 127","A tempo-synced ping-pong echo: how much is sent to it and how long it repeats, together. 0 is off."),
("4","TIME","6 values","The echo time against the tempo: 1/16, 1/8T, 1/8, 1/8D, 1/4, 1/4D. Changing it slides the delay like tape rather than jumping."),
])))
S.append(("arp","ARP",'<p>Press ARP to open the page, ARP again to switch the arpeggiator on or off, PLAY to run the clock. Hold keys and it plays them. REC is HOLD: press it with keys down and they go on playing when you let go. While it is on every key is a switch, so a held note pressed again is muted and once more brings it back, and a new note joins in. REC again lets go of everything not under a finger; stopping the transport ends it too. The strip above the knobs shows 16 steps with the current one marked.</p>'+T([
("1","ARP","16 presets","The arp style. Each preset is an order through the held notes plus its own accents, swing and default rate, octaves and gate: RISE, FALL, ROCKER, PINCH, RAIN, STRUM, FOLK, GALLOP, CLAVE, 3-3-2, OCTAVIA, CASCADE, HARP, SWUNG, DRUNK, PEDAL. Choosing one loads its defaults into the other three knobs."),
("2","RATE","6 values","Step length: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32."),
("3","OCT","1 to 4","How many octaves the pattern climbs through."),
("4","GATE","5 to 100 %","How much of each step the note is held. Short gates let RING mute each note; 100 runs them together. Moves 5 a detent, 1 with EDIT."),
])))
S.append(("seq","SEQ",'<p>Press SEQ to open the page, SEQ again to switch the sequencer on or off, PLAY to run it. A pattern is up to 16 steps of semitone offsets from a root; the root is the last key you pressed, so playing a key transposes the pattern. On this page the white keys light to show which steps are on.</p>'+T([
("1","PAT 01","66 patterns, 16 USER","The pattern. Each carries its own notes, accents, slides, double hits, swing, rate, length and gate; choosing one loads all of them. The last 22 are trance and progressive-house figures: whole four-chord progressions in a bar (ANTHEM, UPLIFT, EPIC, NEON, DRIFT ...) and bass and gate figures (ROLLBAS, GATED, OFFPLK ...). Its number is over its name, and both are at the foot of the screen. Numbers 67 to 82 are USER 1 to 16, empty until you fill them: changing a step of a factory pattern copies it to the first empty one."),
("2","RATE","6 values","Step length: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32."),
("3","LEN","1 to 16","How many steps play before the pattern repeats. Odd lengths against a 4/4 echo or arp are where the phasing patterns come from."),
("4","GATE","5 to 100 %","How much of each step the note is held. Moves 5 a detent, 1 with EDIT."),
])+f'<p>Editing steps: hold EDIT and press one of the first 16 white keys to switch that step on or off. While still holding EDIT, KNOB 1 sets that step\'s note, -24 to +36 semitones from the root. EDIT and REC together empty the pattern (one of your own), or open an empty one (from a factory pattern).</p><p>Recording: with the sequencer playing, press REC. Keys now write notes instead of moving the root. A note goes into the step nearest to the moment you play it and replays from there every time round; one step holds one note. Play the note a step already has, as it plays, and the step is muted; play it again and it is back. A hard note over MIDI (velocity 112 and up) is an accent. REC again, or PLAY to stop, ends recording. Slides and double hits come from the factory patterns and cannot be entered yet.</p><p>In the step strip, {c("O")} and {c("o")} are accented and plain notes, {c("~")} is a slide (the string is not struck again, it glides to the new pitch at the GLIDE speed), and {c(".")} is a rest.</p>'))
S.append(("global","GLOBAL (GLO)",'<p>Settings for the instrument rather than the sound; they are not stored in presets. The rule above the knobs shows how busy the audio interrupt is and how many voices it is currently allowed.</p>'+T([
("1","MIDI","OMNI, 1 to 16","The MIDI channel it listens on."),
("2","SYNC","AUTO, INT","AUTO follows an incoming MIDI clock when there is one and runs on its own tempo otherwise. INT always uses its own tempo."),
("3","TEMPO","40 to 240 BPM","The internal tempo, the same value SELECT sets. It drives the arp, the sequencer, synced LOOP rates and the echo TIME."),
("4","VIEW","PAGE, WIDE","PAGE shows the string above the four knobs. WIDE gives the whole screen to the string on the STRING to FX pages; HOME pressed twice does the same."),
])))
S.append(("edit","EDIT (EDIT, tapped)",'<p>Tap EDIT to open this page, tap it again for TUNING, and once more to go back to where you were. Holding EDIT together with something else still does what it did: fine knobs, octaves on the peg, the steps on SEQ. These four values and DETUNE belong to the sound and are saved with it in a user slot; the factory sounds all start at 5.5 Hz, 0 ms, STRING, 6 and no detune. The rule above the knobs shows VIB and TWANG from the BEND page, since KNOB 1 to 3 do nothing while those are 0.</p>'+T([
("1","VIB HZ","0.1 to 20.0 Hz","The vibrato's rate, 0.1 Hz a detent. Its depth is VIB on the BEND page, plus the mod wheel."),
("2","T.ATK","0 ms, 5 ms to 5 s","TWANG's attack: how long the pitch takes to rise to its peak. At 0 it is there at the strike."),
("3","T.DEC","STRING, 5 ms to 5 s","TWANG's decay: the time in which the pitch falls to a hundredth of the peak, once it has risen. The peak is then set by velocity. STRING lets the pitch follow the string's own level instead, as a real string does."),
("4","VOICES","MONO, 2 to 6","How many strings may sound at once. MONO is one string with portamento always on: every note is struck and glides from the pitch before it, whether or not the keys overlap. At 2 to 5 a note glides when it takes over a string that is still sounding; at 6 only when that string's key is still down, so that strings left to ring do not set off glides. GLIDE on the BEND page is the speed, shown in the rule above the knobs: 0 is no portamento, 30 is quick (a time constant of about 28 ms), 127 is 2.5 s. Fewer strings also leave each one more of the chip's time, so chords get finer grids."),
])))
S.append(("tuning","TUNING (EDIT, tapped twice)",'<p>Just intonation, and DETUNE. The tonic keeps its equal-tempered pitch and the other eleven keys are tuned to whole-number ratios above it. The first three knobs are a setting of the instrument, not of the sound, and stay on when the sound changes. They apply from the next note, to the keys, the arp, the sequencer and MIDI alike; notes sent out over MIDI are ordinary note numbers. The rule above the knobs shows the last note, its ratio, and how many cents it lies from equal temperament.</p>'+T([
("1","JUST","OFF, ON","OFF is twelve-tone equal temperament."),
("2","TONIC","C to B","The key that is 1/1. The knob goes round."),
("3","STYLE","5 sets of ratios","Which twelve ratios, below."),
("4","DETUNE","0 to 127","Pulls the strings away from each other, in the manner of the OB-6's Detune knob: each of the six has a small error of its own and drifts slowly round it. The amount grows with the square of the knob: up to 6 cents either way at 32, 25 at 64, a semitone at 127. While it is up the strings take turns, so a repeated key is never quite the same twice. The first string has no error of its own, so MONO only drifts. It is saved with the sound."),
])+T([
("5-LIM","1/1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5 15/8","Pure thirds and fifths on the tonic, subdominant and dominant: the common asymmetric five-limit scale."),
("PYTHAG","1/1 256/243 9/8 32/27 81/64 4/3 729/512 3/2 128/81 27/16 16/9 243/128","Three-limit: a chain of pure fifths. Wide major thirds."),
("7-LIM","1/1 21/20 9/8 7/6 5/4 4/3 7/5 3/2 14/9 5/3 7/4 15/8","Kraig Grady's Centaur: a five-limit major scale with septimal accidentals."),
("HARMON","1/1 17/16 9/8 19/16 5/4 21/16 11/8 3/2 13/8 27/16 7/4 15/8","Wendy Carlos's harmonic scale: harmonics 16 to 30 of the tonic, four octaves down, without 23, 25 and 29."),
("WTP","1/1 567/512 9/8 147/128 21/16 1323/1024 189/128 3/2 49/32 7/4 441/256 63/32","La Monte Young's <i>The Well-Tuned Piano</i>, in the order of the keys as Kyle Gann gives it. Two pairs of keys run backwards in pitch (4 and 5, 9 and 10 semitones up). Young's tonic is E flat: set TONIC to D#. His A was 440 Hz, which puts his E flat about 75 cents below the one here."),
],("style","ratios, tonic upward","what it is"))))
# where the finite-difference string differs, its own wording (section, parameter) -> text
FD_ROWS={
("around","ALGORITHM"):"The tuning peg, -60 to +60 semitones. With EDIT held it moves an octave a detent. A note that is sounding only follows it downward; upward it takes effect at the next note.",
("around","REC"):"Three jobs. While the sequencer plays: record, on and off. While the arp is on: hold, on and off. Otherwise the whammy: while held, the pitch bends by RANGE, and a short tap resets the peg to 0. A sounding note only bends downward unless RANGE is positive.",
("string","BRIGHT"):"How fast the high partials die relative to the fundamental: the loss that grows with frequency in the string equation. 127 loses almost nothing extra in the highs; low values give a dull, quickly darkening string.",
("string","STIFF"):"The stiffness term of the string equation: pushes the upper partials sharp, as on a thick string or a bar. Low values are a slight piano-like stretch; high values are bell and tine sounds. The fundamental stays in tune. High values shrink the grid, so there are fewer partials, and set a lowest pitch the string cannot be bent below.",
("pluck","TYPE"):"The exciter. The knob goes round: past EBOW it is PLUCK again. PLUCK: the string is let go from a rounded triangle, as from a fingertip. PICK: the same with a sharp corner, plus a short click. MALLET: a pulse of force, like a hammer. SCRAPE: noise as a force while the key is held. BOW: stick-slip friction at the PICK point while held. EBOW: the string's own velocity fed back until it reaches a level, while held. The drawing over the string on screen follows TYPE.",
("pluck","HARD"):"For PLUCK, how sharp the triangle's corner is. For MALLET, the strike length: harder is shorter. For BOW, how hard the bow is pressed. For the noise of PICK and SCRAPE, a low-pass from about 150 Hz (0) to fully open (127).",
("pluck","PICK"):"The point on the string where the exciter acts: 0 at the bridge, 127 at the middle. It removes the partials that have a node there, so near the bridge is thin and nasal, the middle is hollow. On a small grid it moves in steps. The exciter drawing moves with it.",
("pluck","PICKUP"):"Where the string is heard. OFF is the force on the bridge, which fades as the string is slackened. Otherwise the string's velocity under a pickup: 1 is at the middle, 127 is by the bridge, and partials with a node there are missing. The pickup drawing moves with it and disappears at OFF.",
("bend","RANGE"):"How far the whammy (REC held, with the arp off and the sequencer stopped) bends, and in which direction. A grid can only be slackened, so a negative RANGE costs nothing, while a positive one leaves headroom at every strike: the string rests slacker and duller the more headroom it has. It is also the reach of a MIDI pitch wheel; at 0 the wheel gets 2 semitones. Moves one semitone a detent.",
("bend","TWANG"):"Pitch that follows loudness: a hard strike starts sharp and settles as the string dies (or in a time of its own: T.ATK and T.DEC on the EDIT page). About 0.1 semitone per unit at full level. The grid is cut for the sharpest point, so large values leave the resting string slacker and its upper partials flatter.",
("bend","VIB"):"Vibrato, up to about 2 semitones each way at 127. The MIDI mod wheel adds to it. Its rate is VIB HZ on the EDIT page, 5.5 Hz to begin with. The grid is cut for the top of the swing, so deep vibrato leaves the string a little slacker at rest.",
("fx","BUZZ"):"A barrier the string meets by the bridge on one side, as on a sitar or tanpura. 0 is off. Raising it moves the barrier closer, so more of each cycle buzzes and the sound gains a bright, rattling edge. It acts inside the string, so it changes with level as the note decays.",
}
FD_SEQ_NOTE='<p>A slide to a note above what the sounding string\'s grid allows is played as a new note.</p>'
ENGINE="fd"
def build(fd):
    secs=[]
    for sid,title,body in S:
        if fd:
            for (s2,par),txt in FD_ROWS.items():
                if s2!=sid: continue
                pat=re.compile(r'(<td>(?:\d</td><td>)?'+re.escape(par)+r'</td>(?:<td>[^<]*</td>)?<td>).*?(</td></tr>)',re.S)
                body,n=pat.subn(lambda m:m.group(1)+txt+m.group(2),body,1)
                assert n==1,(sid,par)
            if sid=="seq": body+=FD_SEQ_NOTE
        secs.append((sid,title,body))
    nav=''.join(f'<a href="#man-{i}">{t.split(" (")[0].upper()}</a>' for i,t,_ in secs)
    body=''.join(f'<section id="man-{i}"><h3>{t}</h3>{b}</section>' for i,t,b in secs)
    return f'''<aside id="manual" hidden aria-label="Parameter manual">
  <header><b>MANUAL</b><span>every knob on every page</span><button id="manclose" title="Close (Esc)">[ x ]</button></header>
  <nav>{nav}</nav>
  <div class="manbody">{body}</div>
</aside>
'''
# python3 tools/gen_manual.py   (from the repo root) -> web/manual.html, which web/build.sh puts into the page
open('web/manual.html','w').write(build(ENGINE=="fd"))
