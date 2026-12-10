"""Writes butcher_colors.h: the four colours at 20 amounts each. Run: python -I examples/butcher/tools/butcher_color.py

What is known of the machines, and what was made of it (README.md says it for the owner):
  SP-1200  12 bits linear at 26,040 Hz, samples held, no interpolation, light output filters: grit and images
  MPC60    12 bits that follow the level (non-linear) at 40,000 Hz, interpolated, warm analogue stages
  S950     12 bits at a rate of its own (here 20,000 Hz), steep low pass before and after: dark
  DIRTY    no machine: hard drive, 8 bits, 13,000 Hz held
These are approximations by ear and data sheet, not models of circuits. A colour's amount moves every part of it from
nothing to the whole. Each entry's gain makes a drum and bass loop as loud as it was; it is found here by running the
same steps as butcher_color.h in floating point."""
import math
import os
import random

RATE, STEPS = 44100, 20
#        name      rate  held bits follows before  after  q    drive low  dB
COLORS = [("SP1200", 26040, 1, 12, 0, 12000, 13000, 0.72, 5.0, 0.0),
          ("MPC60", 40000, 0, 12, 1, 17000, 12000, 0.80, 5.0, 2.5),
          ("S950", 20000, 0, 12, 0, 8500, 6000, 0.90, 2.5, 1.0),
          ("DIRTY", 13000, 1, 8, 0, 15000, 8000, 0.90, 17.0, 3.0)]


def between(a, b, x): return a * (b / a) ** x


def low_pass(hz, q):
    w = 2 * math.pi * hz / RATE
    al, c = math.sin(w) / (2 * q), math.cos(w)
    return (1 - c) / 2 / (1 + al), 2 * c / (1 + al), -(1 - al) / (1 + al)   # b0; the two of what came out


def entry(color, x):
    _, rate, held, bits, follows, before, after, q, drive, low = color
    return {"step": round(65536 * between(RATE, rate, x) / RATE), "held": held, "bits": 16 - (16 - bits) * x, "follows": follows,
            "before": low_pass(between(20000, before, x), 0.7071), "after": low_pass(between(20000, after, x), 0.7071 + (q - 0.7071) * x),
            "drive": 10 ** (drive * x / 20), "bend": 4 / 27 * min(1.0, 1.5 * x), "low": 10 ** (low * x / 20) - 1}


def music():
    """Two seconds of a drum and bass loop, its peak at -2 dB."""
    random.seed(5)
    y = []
    for n in range(2 * RATE // 2):
        t = n / RATE
        at, which = t % 0.25, int(t / 0.25) & 3
        noise = random.uniform(-1, 1)
        if which == 0: v = math.exp(-9 * at) * math.sin(2 * math.pi * (55 + 160 * math.exp(-30 * at)) * at)
        elif which == 2: v = 0.8 * math.exp(-16 * at) * (0.7 * noise + 0.5 * math.sin(2 * math.pi * 190 * at))
        else: v = 0.3 * math.exp(-50 * at) * noise
        v += 0.22 * math.sin(2 * math.pi * 82 * t) + 0.08 * math.sin(2 * math.pi * 660 * t) * (1 + math.sin(2 * math.pi * 3 * t)) + 0.02 * noise
        y.append(v)
    top = max(abs(v) for v in y)
    return [v / top * 0.8 for v in y]


def loudness(y):
    """Mean square after a rough ear: nothing below 60 Hz, +4 dB above 1.5 kHz."""
    h = s = total = 0.0
    a, b = 1 - math.exp(-2 * math.pi * 60 / RATE), 1 - math.exp(-2 * math.pi * 1500 / RATE)
    for v in y:
        h += a * (v - h)
        u = v - h
        s += b * (u - s)
        u += 0.58 * (u - s)
        total += u * u
    return total / len(y)


def color(y, e):
    out, k, phase, lp, held, last, was = [], 1 - math.exp(-2 * math.pi * 140 / RATE), 0, 0.0, 0.0, 0.0, 0.0
    a, b = [0.0] * 4, [0.0] * 4
    (b0, b1, b2), (c0, c1, c2) = e["before"], e["after"]
    size = 2 ** (1 - round(e["bits"]))
    for x in y:
        v = b0 * (x + 2 * a[0] + a[1]) + b1 * a[2] + b2 * a[3]
        a = [x, a[0], v, a[2]]
        lp += k * (v - lp)
        v = (v + e["low"] * lp) * e["drive"]
        v = max(-1.5, min(1.5, v))
        v -= e["bend"] * v ** 3
        phase += e["step"]
        if phase >= 65536:
            phase -= 65536
            at = v - (v - was) * phase / e["step"]
            last, held = held, round(at / size) * size if not e["follows"] else at
        was = v
        w = held if e["held"] else last + (held - last) * phase / 65536
        z = c0 * (w + 2 * b[0] + b[1]) + c1 * b[2] + c2 * b[3]
        b = [w, b[0], z, b[2]]
        out.append(z)
    return out


def q31(v): return max(-0x7fffffff, min(0x7fffffff, round(v * 2 ** 31)))


def main():
    y = music()
    was = loudness(y)
    rows = []
    for c in COLORS:
        rows.append("    {   // " + c[0])
        for n in range(1, STEPS + 1):
            e = entry(c, n / STEPS)
            gain = math.sqrt(was / loudness(color(y, e)))
            bits = round(e["bits"])
            rows.append("        {%s}," % ", ".join("%d" % v for v in (
                e["step"], round(2 ** 30 / e["step"]), e["held"], 28 - bits, e["follows"],
                q31(e["before"][0]), q31(e["before"][1] / 2), q31(e["before"][2]), q31(e["after"][0]), q31(e["after"][1] / 2), q31(e["after"][2]),
                q31(e["drive"] / 16), q31(e["bend"] / 2), q31(e["low"]), q31(gain / 4))))
        rows.append("    },")
    text = """// Made by tools/butcher_color.py; change that, not this file.
#ifndef BUTCHER_COLORS_H
#define BUTCHER_COLORS_H

enum { BC_COLOR_STEPS = %d, BC_COLORS = %d, BC_COLOR_WARM = %d };   // WARM: the low end's one pole

// One colour at one amount. Factors with 31 bits behind the point, some a half, a quarter or a 16th of what they stand for.
struct BcColorSet {
    unsigned step, inverse, held, size, follows;          // the rate against 44,100 with 16 bits; 2^30 over it; samples are held, not joined; the last bit's place; its size follows the level
    int b0, b1, b2, c0, c1, c2;                           // the low pass before and the one after
    int drive, bend, low, gain;
};
static const BcColorSet BC_COLOR_SETS[BC_COLORS][BC_COLOR_STEPS] = {
%s
};

#endif
""" % (STEPS, len(COLORS), q31(1 - math.exp(-2 * math.pi * 140 / RATE)), "\n".join(rows))
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "butcher_colors.h"), "w", newline="\n") as f:
        f.write(text)


main()
