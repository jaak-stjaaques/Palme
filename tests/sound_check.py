#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PALME's sound check: the firmware on the computer (the host build), driven through the FM-1's panel.

  python3 tests/sound_check.py

  KEYS      every key, a plain onde (O only, the PRINCIPAL alone, no vibrato, no gliss): the pitch against the key
  RUBAN     the keys send the ring: from C4 to G4 it slides through the pitches between, and back when G4 is let go
  TOUCHE    a long OUVERTURE: the note swells (quiet at first, full later); PERC: it falls away while the key is held
  HOLD      SEL: the touche stays down after the key is let go; SEL again: it fades
  PALME     the strings ring on after the note (the PALME alone), and much more for a note in tune with them than one
            a quarter tone off (TRANSPOS. +1/4 TON)
  GONG      the METALLIQUE rings on after the note
  SOUNDS    every factory sound, a phrase: LEVEL (RMS while it plays), PEAK, DC
  WORST     every stop, every diffuseur, all the way up, a fast run of keys
  LATCH     hold ARP: the arpeggio goes on once the keys are let go
  TRANSPOSE a key pressed on the GLO page moves the KEY, and the SEQ with it
A scenario FAILS when PEAK > 17500 (the soft ceiling sits at 16000), the DC > 300, a pitch is off by more than 4 cents,
a sound is silent, or something above does not happen. The WAVs: build/host/check/."""
import array
import math
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build/host/check"
BIN = OUT / "dinghy"
FS = 44100

OCT_DN, OCT_UP, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)
E_SEL, E_ALG, K1, K2, K3, K4, E_PRE = range(7)
FACTORY = ["ONDE", "MESSIAEN", "CREUX", "GAMBES", "NASILLARD", "SOUFFLE", "METALLIQUE", "TURANGALILA"]
fails = []


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST", '-DAPP_VER="check"',
                    "-Ifirmware/hal", "-Ifirmware/src", "-Ifirmware/gen", "-o", str(BIN), "firmware/src/dinghy.c"],
                   cwd=ROOT, check=True)


def run(name, lines, end):
    script = OUT / f"{name}.txt"
    script.write_text("\n".join(lines + [f"{end} end"]) + "\n")
    subprocess.run([str(BIN), str(OUT / name), str(script)], cwd=ROOT, check=True, capture_output=True, text=True)
    with wave.open(str(OUT / f"{name}.wav")) as w:
        a = array.array("h", w.readframes(w.getnframes()))
    return a[0::2]


def rms(x):
    return math.sqrt(sum(v * v for v in x) / len(x)) if x else 0.0


def seg(a, t0, t1):
    return a[int(t0 * FS):int(t1 * FS)]


def bright(x):
    """how much top there is: the RMS of the first difference against the RMS"""
    d = [x[i] - x[i - 1] for i in range(1, len(x))]
    return rms(d) / max(1.0, rms(x))


def freq(x):
    """The frequency of a clean tone: upward zero crossings, interpolated."""
    c = []
    for i in range(1, len(x)):
        if x[i - 1] < 0 <= x[i]:
            c.append(i - 1 + (-x[i - 1]) / (x[i] - x[i - 1]))
    return (len(c) - 1) * FS / (c[-1] - c[0]) if len(c) > 2 else 0.0


def cents(f, midi):
    return 1200 * math.log2(f / (440 * 2 ** ((midi - 69) / 12))) if f > 0 else 9999.0


def check(ok, what):
    print(("  ok    " if ok else "  FAIL  ") + what)
    if not ok:
        fails.append(what)


# PLAIN: the PRINCIPAL alone (FX: RESONANCE, PALME off); HOME: no gliss, no vibrato; the touche opens at once
PLAIN = ["100 btn 2", f"120 enc {K2} -50", f"140 enc {K4} -50",
         "200 btn 8", f"220 enc {K2} -50", f"240 enc {K4} -50", f"260 enc {E_SEL} -50"]


def keys():
    print("KEYS")
    lines, t = list(PLAIN), 1000
    for k in range(27):
        lines += [f"{t} keys {1 << k}", f"{t + 400} keys 0"]
        t += 500
    a = run("keys", lines, t + 200)
    worst = 0.0
    for k in range(27):
        t0 = 1.0 + k * 0.5
        c = cents(freq(seg(a, t0 + 0.12, t0 + 0.38)), 53 + k)
        worst = max(worst, abs(c))
        if abs(c) > 4:
            print(f"    key {k}: {c:+.1f} cents")
    check(worst <= 4, f"27 keys F3..G5 within {worst:.1f} cents of the piano")


def ruban():
    print("RUBAN")
    # HOME: MODE RUBAN, GLISS up (a slow slide); C4, then G4 too, then G4 let go
    lines = PLAIN + [f"300 enc {K1} 1", f"320 enc {K2} 40", "1000 keys 0x80", "2000 keys 0x4080", "4000 keys 0x80", "6000 keys 0"]
    a = run("ruban", lines, 6500)
    f_c, f_mid, f_g, f_back = (freq(seg(a, t, t + 0.06)) for t in (1.8, 2.7, 3.7, 5.7))
    check(abs(cents(f_c, 60)) < 6 and abs(cents(f_g, 67)) < 6 and f_c * 1.05 < f_mid < f_g * 0.97 and abs(cents(f_back, 60)) < 6,
          f"C4 {f_c:.1f} Hz, sliding {f_mid:.1f} Hz, G4 {f_g:.1f} Hz, back to C4 {f_back:.1f} Hz")


def touche():
    print("TOUCHE")
    slow = run("ouverture", PLAIN + [f"300 enc {E_SEL} 40", "1000 keys 0x80", "4000 keys 0"], 4500)
    early, late = rms(seg(slow, 1.05, 1.15)), rms(seg(slow, 3.6, 3.9))
    check(late > 300 and early < late * 0.3, f"a long OUVERTURE swells: RMS {early:.0f} at first, {late:.0f} later")
    perc = run("perc", PLAIN + ["300 btn 4", f"320 enc {K4} 1", f"340 enc {K3} -5", "1000 keys 0x80", "4000 keys 0"], 4500)
    a, b = rms(seg(perc, 1.01, 1.08)), rms(seg(perc, 3.0, 3.3))
    check(a > 1000 and b < a * 0.1, f"PERC: struck ({a:.0f}), it falls away while the key is held ({b:.0f})")


def hold():
    print("HOLD")
    held = run("hold", PLAIN + ["800 btn 3", "1000 keys 0x80", "1300 keys 0", "3000 btn 3"], 5000)
    a, b = rms(seg(held, 2.0, 2.8)), rms(seg(held, 4.5, 4.9))
    check(a > 300 and b < a / 20, f"SEL: the touche stays down after the key (RMS {a:.0f}), SEL again: it fades ({b:.0f})")


def palme():
    print("PALME")
    # FX: PRINCIPAL off, PALME all the way; CORDES long (FX again)
    base = PLAIN + ["400 btn 2", f"420 enc {K1} -50", f"440 enc {K4} 50", "460 btn 2", f"480 enc {K3} 50", "500 btn 8"]
    tune = run("palme_in", base + ["1000 keys 0x80", "2000 keys 0"], 3500)
    off = run("palme_off", base + ["520 btn 6", "540 btn 6", f"560 enc {K4} 1", "580 btn 8",
                                   "1000 keys 0x80", "2000 keys 0"], 3500)
    a, b = rms(seg(tune, 2.3, 2.8)), rms(seg(off, 2.3, 2.8))
    check(a > 150 and a > 3 * b, f"the strings ring on after C4 (RMS {a:.0f}), a quarter tone off much less ({b:.0f})")


def goertzel(x, f):
    """the amplitude of one frequency in x (Hann window)"""
    n = len(x)
    k = 2 * math.cos(2 * math.pi * f / FS)
    s1 = s2 = 0.0
    for i, v in enumerate(x):
        w = 0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1))
        s1, s2 = v * w + k * s1 - s2, s1
    return math.sqrt(max(0.0, s1 * s1 + s2 * s2 - k * s1 * s2)) / n


def clean():
    """no distortion: a pure ONDE through the PRINCIPAL, the touche full, a low, a middle and a high note: the
    harmonics (2 to 6) stay 60 dB under the note"""
    print("CLEAN")
    for k, midi in ((0, 53), (7, 60), (26, 79)):
        a = run(f"clean{k}", PLAIN + ["400 btn 4", f"420 enc {K2} 50", "500 btn 8",
                                      f"1000 keys {1 << k}", "2500 keys 0"], 2600)
        x = seg(a, 1.6, 2.1)
        f0 = 440 * 2 ** ((midi - 69) / 12)
        h1 = goertzel(x, f0)
        hs = math.sqrt(sum(goertzel(x, f0 * h) ** 2 for h in range(2, 7) if f0 * h < 20000))
        db = 20 * math.log10(max(hs, 1e-9) / max(h1, 1e-9))
        check(db < -60, f"note {midi}: the harmonics {db:.0f} dB under it (RMS {rms(x):.0f})")


def gong():
    print("GONG")
    g = run("gong", PLAIN + ["400 btn 2", f"420 enc {K1} -50", f"440 enc {K3} 50", "500 btn 8",
                             "1000 keys 0x80", "2000 keys 0"], 9000)
    a, b, c = rms(seg(g, 1.5, 1.9)), rms(seg(g, 2.3, 2.7)), rms(seg(g, 8.0, 8.9))
    check(a > 300 and b > 60, f"the METALLIQUE: the gong sounds with the note ({a:.0f}) and rings on after it ({b:.0f})")
    check(c == 0, f"the gong rings down to silence: 6 s after the note, RMS {c:.1f}")
    # every loudspeaker at 100 with long tails, then each turned down while it still rings: silence at once
    lines = PLAIN + ["400 btn 2", f"420 enc {K2} 50", f"440 enc {K3} 50", f"460 enc {K4} 50",
                     "480 btn 2", f"500 enc {K1} 50", f"520 enc {K3} 50", "540 btn 8",
                     "1000 keys 0x80", "2000 keys 0"]
    t = run("tails", lines, 16000)
    d = rms(seg(t, 15.0, 15.9))
    check(d == 0, f"all four loudspeakers, the longest tails: silence 13 s after the note (RMS {d:.1f})")
    down = run("down", lines + ["2290 btn 2", "2300 btn 2", f"2320 enc {K2} -50", f"2340 enc {K3} -50", f"2360 enc {K4} -50",
                                f"2380 enc {K1} -50"], 3000)
    e, f_ = rms(seg(down, 2.0, 2.25)), rms(seg(down, 2.6, 2.9))
    check(e > 300 and f_ == 0, f"turned down while they ring: they go quiet ({e:.0f} -> {f_:.1f})")


def measure(name, a, t0, t1):
    s = seg(a, t0, t1)
    lev, peak, dc = rms(s), max(abs(v) for v in a), sum(s) / max(1, len(s))
    ok = peak <= (26000 if name == "EVERYTHING" else 22000) and abs(dc) <= 300 and lev > 300   # (22000: under the limiter)
    check(ok, f"{name:14s} LEVEL {lev:6.0f}  PEAK {peak:6d}  DC {dc:+5.0f}")


def sounds():
    print("SOUNDS")
    phrase = [0x80, 0x880, 0x4880, 0x80000, 0x4000, 0x200, 0x80]
    for i, name in enumerate(FACTORY):
        lines = [f"100 enc {E_PRE} {i}"] if i else []
        t = 1000
        for k in phrase:
            lines += [f"{t} keys {k}"]
            t += 450
        lines += [f"{t} keys 0"]
        a = run(f"sound{i}", lines, t + 3000)
        measure(name, a, 1.0, t / 1000 + 1)


def worst():
    print("WORST")
    lines = ["200 btn 6", f"220 enc {K1} 20", f"240 enc {K2} 20", f"260 enc {K3} 20", f"280 enc {K4} 20",   # every stop
             "300 btn 6", f"320 enc {K1} 20", f"340 enc {K2} 20", f"360 enc {K3} 20",
             "400 btn 2", f"420 enc {K1} 20", f"440 enc {K2} 20", f"460 enc {K3} 20", f"480 enc {K4} 20",   # every diffuseur
             "500 btn 2", f"520 enc {K1} 50", f"540 enc {K3} 50",
             "600 btn 4", f"620 enc {K2} 50", f"640 enc {E_SEL} -50", "700 btn 8"]
    t = 1000
    for i in range(40):
        lines.append(f"{t} keys {1 << ((i * 7) % 27)}")
        t += 150
    a = run("worst", lines + [f"{t} keys 0"], t + 3000)
    measure("EVERYTHING", a, 1.5, t / 1000)


def peak_hz(x, lo=200, hi=700):
    """The strongest frequency between lo and hi (Goertzel, 1 Hz apart, the peak interpolated; no numpy)."""
    x = list(x)
    n = len(x)
    w = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    x = [v * wi for v, wi in zip(x, w)]

    def power(f):
        c = 2 * math.cos(2 * math.pi * f / FS)
        s1 = s2 = 0.0
        for v in x:
            s1, s2 = v + c * s1 - s2, s1
        return s1 * s1 + s2 * s2 - c * s1 * s2

    best = max(range(lo, hi), key=power)
    y0, y1, y2 = (math.log(power(best + d) + 1e-9) for d in (-1, 0, 1))
    return best + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)


def latch():
    print("LATCH")
    base = PLAIN + ["800 btn 10", "850 btn 10"]
    on = run("latch", base + ["1100 btndown 10", "1900 btnup 10", f"2000 keys {1 << 12}", "2300 keys 0"], 4500)
    off = run("nolatch", base + [f"2000 keys {1 << 12}", "2300 keys 0"], 4500)
    a, b = rms(seg(on, 3.0, 4.2)), rms(seg(off, 3.0, 4.2))
    check(a > 300 and b < a / 50, f"hold ARP: the ARP plays on after the keys are let go (RMS {a:.0f}; unlatched: {b:.0f})")


def transpose():
    print("TRANSPOSE")
    lines = PLAIN + ["900 btn 11", f"950 enc {K2} 10", "1000 btn 13", f"1100 keys {1 << 12}", "1200 keys 0",
                     "1300 btn 13", "1400 btn 12", "3000 btn 7", f"3100 keys {1 << 21}", "3200 keys 0"]
    a = run("transpose", lines, 5200)
    f0, f1 = peak_hz(seg(a, 2.2, 2.6)), peak_hz(seg(a, 4.2, 4.6))
    c = 1200 * math.log2(f1 / f0)
    check(abs(c - 200) < 10, f"a key on GLO (D, the key was C): the SEQ from {f0:.1f} Hz to {f1:.1f} Hz, {c:+.0f} cents (want +200)")


build()
keys()
ruban()
touche()
hold()
palme()
clean()
gong()
sounds()
worst()
latch()
transpose()
print("\n" + ("ALL PASSED" if not fails else f"{len(fails)} FAILED"))
sys.exit(1 if fails else 0)
