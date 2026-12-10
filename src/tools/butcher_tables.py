"""Writes butcher_tables.h: BUTCHER's levels, pitches, times and filters. Run: python -I examples/butcher/tools/butcher_tables.py"""
import math
import os

MS = [0, 1, 2, 3, 5, 7, 10, 15, 20, 30, 40, 50, 70, 100, 150, 200, 300, 400, 500, 700, 1000, 1500, 2000, 3000]
CUTS, RESOS = 64, 16

def level(db):
    gain, shift = 10 ** (db / 20), 0
    while gain > 1:
        gain, shift = gain / 2, shift + 1
    return round(gain * 32768) << 4 | shift

def rows(values, n=10):
    return "\n".join("    " + " ".join("%d," % v for v in values[i:i + n]) for i in range(0, len(values), n))

def cut_hz(i): return 40 * (18000 / 40) ** (i / (CUTS - 1))

filters = []
for i in range(CUTS):
    g = math.tan(math.pi * cut_hz(i) / 44100)
    for j in range(RESOS):
        k = 2 * 0.04 ** (j / (RESOS - 1))
        a1 = 1 / (1 + g * (g + k))
        filters += [min(0x7fffffff, round(v * 2 ** 31)) for v in (a1, g * a1, g * g * a1)]
damping = [min(0x7fffffff, round(0.04 ** (j / (RESOS - 1)) * 2 ** 31)) for j in range(RESOS)]
hertz = [round(cut_hz(i)) for i in range(CUTS)]

text = """// Made by tools/butcher_tables.py; change that, not this file.
#ifndef BUTCHER_TABLES_H
#define BUTCHER_TABLES_H

enum { BC_LEVEL_LOW = -48, BC_LEVEL_HIGH = 24, BC_DB_LOW = -60, BC_SEMI_LOW = -48, BC_SEMI_HIGH = 36,
       BC_TIMES = %d, BC_CUTS = %d, BC_RESOS = %d };

// -48 to +24 dB: a gain of 0 to 32768 (bits 4 and up), then a shift up (bits 0 to 3).
static const unsigned BC_LEVELS[73] = {
%s
};

// 0 to -60 dB of full scale as a 16-bit peak.
static const unsigned short BC_DB[61] = {
%s
};

// Speeds: semitones -48 to +36 with 20 bits behind the point; cents -50 to +50 with 30.
static const int BC_SEMIS[85] = {
%s
};
static const int BC_CENTS[101] = {
%s
};

// Attack and release: milliseconds, and the envelope's step a frame (the envelope is full at 2^30; 0 ms is 16 frames).
static const unsigned short BC_MS[BC_TIMES] = {
%s
};
static const int BC_STEPS[BC_TIMES] = {
%s
};

// A state variable filter (trapezoidal): for each cutoff and resonance a1, a2, a3; for each resonance half the damping.
static const unsigned short BC_HERTZ[BC_CUTS] = {
%s
};
static const int BC_FILTERS[BC_CUTS * BC_RESOS * 3] = {
%s
};
static const int BC_DAMPING[BC_RESOS] = {
%s
};

#endif
""" % (len(MS), CUTS, RESOS, rows([level(d) for d in range(-48, 25)]), rows([min(32767, round(32768 * 10 ** (-d / 20))) for d in range(61)], 12),
       rows([round(2 ** (s / 12) * 2 ** 20) for s in range(-48, 37)]), rows([round(2 ** (c / 1200) * 2 ** 30) for c in range(-50, 51)], 8),
       rows(MS, 12), rows([round(2 ** 30 / max(16, m * 44.1)) for m in MS]), rows(hertz, 12), rows(filters, 9), rows(damping, 8))
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "butcher_tables.h"), "w", newline="\n") as f:
    f.write(text)
