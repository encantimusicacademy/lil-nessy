# SPDX-License-Identifier: GPL-3.0-only
"""Lil Nessy on the host: does the string play in tune, end when it should, and stay within its level?
   python3 tests/lilnessy_test.py      (from the repo root; builds build/host/lilnessy-test; needs numpy)
The sound is rendered by the firmware's own code (tests/host.c); the pitch is read from its spectrum."""
import re, subprocess, sys, wave
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build/host"
FS = 44100
NAMES = re.findall(r'\{"([A-Z0-9 ]+)",\s+\{', (ROOT / "firmware/src/pk_presets.h").read_text())
fails = []


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / "lilnessy-test"
    subprocess.run(["cc", "-O2", "-w", "-DDINGHY_HOST", '-DAPP_VER="test"', f"-I{ROOT / 'firmware/hal'}",
                    f"-I{ROOT / 'firmware/src'}", f"-I{ROOT / 'firmware/gen'}", "-o", str(exe),
                    str(ROOT / "firmware/src/lilnessy.c")], check=True)
    return exe


def run(exe, script):
    base = OUT / "t"
    (OUT / "t.txt").write_text(script)
    log = subprocess.run([str(exe), str(base), str(OUT / "t.txt")], capture_output=True, text=True, check=True).stdout
    with wave.open(str(OUT / "t.wav")) as w:
        d = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2).astype(float)
    return d, log


def pitch(x, expect):
    x = x - x.mean()
    n = len(x)
    mag = np.abs(np.fft.rfft(x * np.hanning(n), 8 * n))
    fr = np.fft.rfftfreq(8 * n, 1 / FS)
    lo, hi = np.searchsorted(fr, expect * 0.7), np.searchsorted(fr, expect * 1.4)
    k = lo + int(np.argmax(mag[lo:hi]))
    a, b, c = np.log(mag[k - 1:k + 2] + 1e-12)
    return (k + 0.5 * (a - c) / (a - 2 * b + c)) * FS / (8 * n)


def check(ok, what):
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        fails.append(what)


def nessie(ms):
    """is anything but the string's line in the field's quiet end? (more than one lit run in a column)"""
    raw = (OUT / f"t-{ms}.ppm").read_bytes()
    a = np.frombuffer(raw[-240 * 240 * 3:], dtype=np.uint8).reshape(240, 240, 3).max(2)[16:144, 146:240] > 30
    return any((np.diff(np.r_[0, a[:, c].astype(int)]) == 1).sum() > 1 for c in range(a.shape[1]))


def main():
    exe = build()
    # 0. Nessie: there while the line is still, no trace of her while it moves
    seen, bad = 0, []
    for name in ("NYLON", "BOWED", "TREMOLO", "SUBWIRE", "PYLON"):
        shots = range(6200, 7700, 100)
        run(exe, f"100 midi 0xC0 {NAMES.index(name)} 0\n5800 shot\n6000 midi 0x90 45 110\n"
            + "".join(f"{t} shot\n" for t in shots) + "7800 end\n")
        seen += nessie(5800)
        bad += [f"{name} {t}" for t in shots if nessie(t)]
    check(seen == 5 and not bad, f"Nessie: up over a still string ({seen} of 5), no trace of her while it moves {bad or ''}")
    # 1. in tune: sounds without TWANG or VIB, soft to very stiff, low to high
    # (SUBWIRE is a bass string: dark, and above A4 it is gone before there is a pitch to read)
    for name, limit in (("SUBWIRE", 1.0), ("MUSICBOX", 2.0), ("PYLON", 2.0), ("FELT", 2.0)):
        prog, worst = NAMES.index(name), 0.0
        for note in ((28, 33, 45, 57, 69) if name == "SUBWIRE" else (28, 33, 45, 57, 69, 81, 93)):
            d, _ = run(exe, f"100 midi 0xC0 {prog} 0\n300 midi 0x90 {note} 110\n1400 midi 0x80 {note} 0\n1500 end\n")
            f = 440 * 2 ** ((note - 69) / 12)
            worst = max(worst, abs(1200 * np.log2(pitch(d[int(0.45 * FS):int(1.35 * FS), 0], f) / f)))
        check(worst < limit, f"{name}: within {worst:.2f} cents of equal temperament, low to high (limit {limit})")
    # 1b. no images: a string that runs at 1 / 2^k of the rate leaves nothing mirrored round its own rate (pk_up2)
    worst = -200.0
    for name in ("STEEL", "FELT"):
        for note in (28, 33, 45, 57, 69, 81):
            d, _ = run(exe, f"100 midi 0xC0 {NAMES.index(name)} 0\n150 midi 0xB0 38 0\n300 midi 0x90 {note} 120\n1500 end\n")
            x = d[int(0.4 * FS):int(1.4 * FS), 0]
            m = np.abs(np.fft.rfft(x * np.blackman(len(x)), 2 * len(x)))
            fr = np.fft.rfftfreq(2 * len(x), 1 / FS)
            f0 = 440 * 2 ** ((note - 69) / 12)
            lev = lambda f: m[np.searchsorted(fr, f - 4):np.searchsorted(fr, f + 4)].max()
            at = [r + sgn * f0 for r in (1378.125, 2756.25, 5512.5, 11025, 22050) for sgn in (-1, 1) if 8 * f0 < r + sgn * f0 < 22040]
            for f in at:                        # (a true partial may lie there: only what stands alone counts)
                p = round(f / f0)
                if f < 2500 or abs(f - p * f0) < 12:
                    continue
                worst = max(worst, 20 * np.log10(lev(f) / m.max()))
    check(worst < -75, f"no images of the strings round their own rates: {worst:.0f} dB at the most (limit -75)")
    # 2. the peg, set before the note: an octave down and two up land on the octave
    prog = NAMES.index("MUSICBOX")
    for turn, semis in ((-12, -12), (24, 24)):
        d, _ = run(exe, f"100 midi 0xC0 {prog} 0\n150 enc 1 {turn}\n900 midi 0x90 57 110\n2200 end\n")
        f = 220 * 2 ** (semis / 12)
        cents = 1200 * np.log2(pitch(d[int(1.1 * FS):int(2.1 * FS), 0], f) / f)
        check(abs(cents) < 2, f"peg {semis:+d} semitones: {cents:+.2f} cents off")
    # 2b. the grid: a string slackened while it sounds lands on the pitch; one asked to go up stays where it is
    prog = NAMES.index("FELT")
    for turn, semis in ((-12, -12), (-24, -24), (12, 0)):
        d, _ = run(exe, f"100 midi 0xC0 {prog} 0\n300 midi 0x90 57 110\n400 enc 1 {turn}\n2400 end\n")
        f = 220 * 2 ** (semis / 12)
        cents = 1200 * np.log2(pitch(d[int(1.2 * FS):int(2.3 * FS), 0], f) / f)
        check(abs(cents) < 2, f"peg {turn:+d} semitones after the strike: the string sounds {semis:+d}, {cents:+.2f} cents off")
    # 3. every sound: six notes, the peg to both ends, the whammy; it never sticks to the rail, and a muted one ends
    worst_rail = 0.0
    for prog in range(len(NAMES)):
        s = f"50 midi 0xC0 {prog} 0\n" + "".join(f"{200 + i * 30} midi 0x90 {n} 120\n" for i, n in enumerate((36, 43, 52, 57, 64, 72)))
        s += "1200 enc 1 -60\n2400 enc 1 120\n3600 enc 1 -60\n3800 btndown 13\n4300 btnup 13\n"
        s += "".join(f"4600 midi 0x80 {n} 0\n" for n in (36, 43, 52, 57, 64, 72)) + "6000 end\n"
        d, _ = run(exe, s)
        worst_rail = max(worst_rail, float((np.abs(d[:, 0]) >= 32700).mean()))
    check(worst_rail < 0.05, f"all {len(NAMES)} sounds under the peg's whole range: at most {worst_rail * 100:.1f} % of samples at full scale")
    d, _ = run(exe, f"50 midi 0xC0 {NAMES.index('MUTED')} 0\n200 midi 0x90 57 120\n700 midi 0x80 57 0\n2500 end\n")
    check(np.abs(d[-FS // 2:]).max() < 4, "MUTED: silent a second after the key is up (no DC, no ghost)")
    # 4. the arp and the sequencer keep time: sixteenths at 110 BPM are 136.4 ms apart
    _, log = run(exe, "200 btn 10\n300 btn 10\n500 keys 0x4880\n2500 keys 0\n2700 end\n")
    on = [int(t) for t, st in re.findall(r"(\d+) ms  MIDI out (\w\w)", log) if st == "90"]
    gaps = np.diff(on)
    check(len(on) >= 14 and abs(gaps.mean() - 136.4) < 1.0 and gaps.max() - gaps.min() <= 8, f"arp: {len(on)} notes, {gaps.mean():.1f} ms apart")
    _, log = run(exe, "200 btn 11\n300 btn 11\n400 btn 12\n3200 btn 12\n3400 end\n")
    notes = [int(n) for st, n in re.findall(r"MIDI out (\w\w) (\d+)", log) if st == "90"]
    check(notes[:8] == [45, 57, 45, 57, 45, 57, 52, 57], f"sequencer: BERLIN from its first step ({notes[:8]})")
    # 5. the EDIT page: the vibrato's rate, TWANG's own envelope, the voices
    felt = NAMES.index("FELT")

    def track(d, t0, t1, f, step=0.01, win=0.06):   # the pitch over time, cents from f
        x = d[:, 0]
        t = np.arange(int(win * FS)) / FS
        w = np.hanning(len(t))
        out = []
        for at in np.arange(t0, t1, step):
            seg = x[int(at * FS):int(at * FS) + len(t)] * w
            c = np.arange(-300, 900, 10.0)
            m = np.abs(np.exp(-2j * np.pi * np.outer(f * 2 ** (c / 1200), t)) @ seg)
            out.append(c[int(np.argmax(m))])
        return np.array(out)
    for clicks, hz in ((0, 5.5), (-25, 3.0)):
        d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n80 midi 0xB0 35 127\n100 btn 6\n200 enc 2 {clicks}\n400 midi 0x90 69 120\n3000 end\n")
        p = track(d, 0.5, 2.5, 440)
        p = p - p.mean()
        k = np.abs(np.fft.rfft(p * np.hanning(len(p)), 4096))
        got = np.fft.rfftfreq(4096, 0.01)[int(np.argmax(k))]
        check(abs(got - hz) < 0.15, f"VIB HZ {hz}: the pitch swings at {got:.2f} Hz")
    # T.ATK 8 -> about 9 ms, T.DEC 85 -> 473 ms or so: up at once, and home while the string still rings
    d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n80 midi 0xB0 34 60\n100 btndown 6\n120 btnup 6\n200 enc 4 28\n400 midi 0x90 69 127\n3000 end\n")
    p = track(d, 0.42, 1.6, 440)
    check(p[0] > 300 and abs(p[60:80].mean()) < 12, f"T.DEC 473 ms: TWANG {p[0]:+.0f} cents at the strike, {p[60:80].mean():+.0f} after 0.7 s")
    d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n80 midi 0xB0 34 60\n100 btn 6\n200 enc 3 28\n250 enc 4 40\n400 midi 0x90 69 127\n3000 end\n")
    p = track(d, 0.42, 1.6, 440)
    check(p[0] < 120 and p.max() > 350 and 0.3 < p.argmax() * 0.01 < 0.6, f"T.ATK 473 ms: TWANG {p[0]:+.0f} cents at the strike, {p.max():+.0f} at {p.argmax() * 10 + 20} ms")
    for turn, want in ((0, 6), (-5, 1), (-2, 4)):
        d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n100 btn 6\n200 enc 5 {turn}\n"
                        + "".join(f"{400 + 20 * i} midi 0x90 {n} 110\n" for i, n in enumerate((45, 50, 56, 63, 70, 78))) + "1500 end\n")
        x = d[int(0.7 * FS):int(1.4 * FS), 0]
        m = np.abs(np.fft.rfft(x * np.hanning(len(x)), 8 * len(x)))
        fr = np.fft.rfftfreq(8 * len(x), 1 / FS)
        lev = [m[np.searchsorted(fr, 440 * 2 ** ((n - 69.3) / 12)):np.searchsorted(fr, 440 * 2 ** ((n - 68.7) / 12))].max() for n in (45, 50, 56, 63, 70, 78)]
        got = sum(v > max(lev) / 60 for v in lev)
        check(got == want, f"VOICES {want}: {got} of six notes sound")
    # 5b. portamento. MONO: always, from the last note, up as well as down, and it ends on the note
    def near(d, t, note, span=1.0):             # the pitch at t, in semitones, looked for within `span` of a note
        n = np.arange(int(0.05 * FS)) / FS
        c = np.arange(note - span, note + span, 0.02)
        seg = d[int(t * FS):int(t * FS) + len(n), 0] * np.hanning(len(n))
        return c[int(np.argmax(np.abs(np.exp(-2j * np.pi * np.outer(440 * 2 ** ((c - 69) / 12), n)) @ seg)))]
    nylon = NAMES.index("NYLON")
    glide = lambda t, a, b: b + (a - b) * np.exp(-t / tau)   # (t from the strike, the middle of the window)
    tau = 0.001 * 2500 ** ((32 + 70 * 95 // 127) / 127)
    for a, b in ((57, 69), (69, 50)):
        d, _ = run(exe, f"50 midi 0xC0 {nylon} 0\n60 midi 0xB0 33 70\n70 midi 0xB0 34 0\n100 btn 6\n200 enc 5 -5\n500 midi 0x90 {a} 110\n800 midi 0x80 {a} 0\n1500 midi 0x90 {b} 110\n4000 end\n")
        got = [near(d, 1.5 + t - 0.02, glide(t, a, b)) for t in (0.1, 0.2, 0.4)]
        want = [glide(t, a, b) for t in (0.1, 0.2, 0.4)]
        end = 1200 * np.log2(pitch(d[int(2.9 * FS):int(3.9 * FS), 0], 440 * 2 ** ((b - 69) / 12)) / (440 * 2 ** ((b - 69) / 12)))
        check(max(abs(g - w) for g, w in zip(got, want)) < 0.5 and abs(end) < 2, f"MONO {a} -> {b}, not legato: glides through {got[0]:.1f} {got[1]:.1f} {got[2]:.1f}, ends {end:+.2f} cents off")
    # VOICES 2: the third key takes the first's string, and glides from its pitch; the second's stays
    d, _ = run(exe, f"50 midi 0xC0 {nylon} 0\n60 midi 0xB0 33 70\n70 midi 0xB0 34 0\n100 btn 6\n200 enc 5 -4\n500 midi 0x90 45 110\n700 midi 0x90 76 60\n1200 midi 0x90 57 127\n3500 end\n")
    g = near(d, 1.28, glide(0.1, 45, 57))
    check(abs(g - glide(0.1, 45, 57)) < 0.6, f"VOICES 2: a stolen string glides (at {g:.1f} on its way from 45 to 57)")
    # 5c. DETUNE: six strings on their own tunings; none at 0
    for det, lo, hi in ((0, 0.0, 1.0), (21, 15.0, 60.0), (43, 90.0, 200.0)):
        d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n100 btn 6\n250 btn 6\n400 enc 5 {det}\n"
                        + "".join(f"{1000 + 1000 * i} midi 0x90 57 110\n{1800 + 1000 * i} midi 0x80 57 0\n" for i in range(6)) + "7200 end\n")
        c = [1200 * np.log2(pitch(d[int((1.1 + i) * FS):int((1.78 + i) * FS), 0], 220) / 220) for i in range(6)]
        check(lo <= max(c) - min(c) <= hi, f"DETUNE {min(det * 3, 127)}: the same key six times, {' '.join(f'{x:+.0f}' for x in c)} cents")
    # 6. just intonation: every style, every degree, measured
    from math import log2
    text = (ROOT / "firmware/src/pk_tables.h").read_text()
    styles = re.findall(r'\{("1/1".*?)\}', text)
    for s, row in enumerate(styles):
        want = [1200 * log2(int(a) / int(b)) for a, b in re.findall(r"(\d+)/(\d+)", row)]
        d, _ = run(exe, f"50 midi 0xC0 {felt} 0\n100 btn 6\n250 btn 6\n400 enc 2 1\n450 enc 3 9\n500 enc 4 {s}\n"
                        + "".join(f"{1000 + 1000 * i} midi 0x90 {57 + i} 110\n{1800 + 1000 * i} midi 0x80 {57 + i} 0\n" for i in range(12)) + "13200 end\n")
        off = [1200 * log2(pitch(d[int((1.1 + i) * FS):int((1.78 + i) * FS), 0], 220 * 2 ** (c / 1200)) / 220) - c for i, c in enumerate(want)]
        check(len(want) == 12 and max(map(abs, off)) < 2, f"just intonation, style {s + 1} of {len(styles)}, tonic A: within {max(map(abs, off)):.2f} cents of its twelve ratios")
    # 7. REC while the sequencer plays. An empty pattern (EDIT + REC), 110 BPM: a step is 136.4 ms, a bar 2182 ms
    head = "200 btn 11\n300 btn 11\n400 btndown 6\n420 btn 13\n440 btnup 6\n1000 btn 12\n1100 btn 13\n"

    def played(log, a, b):
        return [(int(t), int(n)) for t, st, n in re.findall(r"(\d+) ms  MIDI out (\w\w) (\d+)", log) if st == "90" and a <= int(t) < b]
    bar, st = 2181.8, 136.36
    at = lambda b, k, late: int(1003 + b * bar + k * st + late)
    # bar 1: a note 40 ms late on step 4, one 40 ms early on step 8; bar 3: the first again (muted)
    script = head + f"{at(0, 4, 40)} midi 0x90 60 100\n{at(0, 4, 90)} midi 0x80 60 0\n{at(0, 8, -40)} midi 0x90 64 100\n{at(0, 8, 20)} midi 0x80 64 0\n"
    script += f"{at(2, 4, 30)} midi 0x90 60 100\n{at(2, 4, 60)} midi 0x80 60 0\n{at(3, 8, 10)} midi 0x90 67 100\n{at(3, 8, 60)} midi 0x80 67 0\n{at(5, 0, 0)} end\n"
    _, log = run(exe, script)
    bars = [played(log, at(b, 0, -20), at(b + 1, 0, -20)) for b in range(5)]
    steps = [[(round((t - at(b, 0, 0)) / st), n) for t, n in bars[b]] for b in range(5)]
    check(steps[0] == [(4, 60), (8, 64)] and steps[1] == [(4, 60), (8, 64)], f"REC: notes go to the nearest step and play from there {steps[:2]}")
    check(steps[3] [:1] == [(8, 64)], f"REC: the same key on its own step mutes it {steps[3]}")
    check(steps[4] == [(8, 67)], f"REC: another key on a step takes its place {steps[4]}")
    # 8. REC with the arp on: HOLD. A chord is held and let go of; one of its notes pressed again is muted, once more it is back
    _, log = run(exe, "200 btn 10\n300 btn 10\n500 midi 0x90 60 100\n510 midi 0x90 64 100\n520 midi 0x90 67 100\n900 btn 13\n1000 midi 0x80 60 0\n1010 midi 0x80 64 0\n"
                      "1020 midi 0x80 67 0\n3000 midi 0x90 64 100\n3050 midi 0x80 64 0\n5000 midi 0x90 64 100\n5050 midi 0x80 64 0\n7000 btn 13\n8000 end\n")
    pcs = lambda a, b: sorted({n % 12 for _, n in played(log, a, b)})
    check(pcs(1200, 2900) == [0, 4, 7] and pcs(3200, 4900) == [0, 7] and pcs(5200, 6900) == [0, 4, 7] and not played(log, 7200, 8000),
          f"HOLD: {pcs(1200, 2900)}, E muted {pcs(3200, 4900)}, back {pcs(5200, 6900)}, off: silent")
    _, log = run(exe, "200 btn 10\n300 btn 10\n500 midi 0x90 60 100\n510 midi 0x90 64 100\n900 btn 13\n1000 midi 0x80 60 0\n2000 btn 13\n3500 end\n")
    check(pcs(2200, 3400) == [4], f"HOLD off: only the key still down plays on {pcs(2200, 3400)}")
    print("ALL LIL NESSY TESTS PASSED" if not fails else f"{len(fails)} FAILED")
    sys.exit(1 if fails else 0)


main()
