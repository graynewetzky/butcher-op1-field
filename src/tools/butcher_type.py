"""Draws BUTCHER's typeface and wordmark and writes butcher_type.h. Everything is drawn here, from strokes.

    python -I examples/butcher/tools/butcher_type.py

Capitals, figures and a few signs, one stroke weight, every corner cut off at 45 degrees. Four sizes: 16, 20, 34
and, for names beside a larger one, 13 pixels high. The controls' signs are round for a knob: an arrow around it is a
turn, an arrow down on it a click; a key is a rectangle with its name, drawn by the page. The wordmark is the same skeleton, heavy, cut through by a blade: what lies under the cut is pushed aside.
"""
import os

def shapes(W, H, s, k):
    L, R, T, B, C = s / 2, W - s / 2, s / 2, H - s / 2, W / 2
    M = round(H / 2 - s / 2) + s / 2
    P = M + (1 if H < 30 else 2)
    loop = [(L + k, T), (R - k, T), (R, T + k), (R, B - k), (R - k, B), (L + k, B), (L, B - k), (L, T + k), (L + k, T)]
    bowl = lambda t, b: [(L, t), (R - k, t), (R, t + k), (R, b - k), (R - k, b), (L, b)]
    return {
        'A': [[(L, B), (L, T + k), (L + k, T), (R - k, T), (R, T + k), (R, B)], [(L, P + s / 2), (R, P + s / 2)]],
        'B': [bowl(T, M), bowl(M, B), [(L, T), (L, B)]],
        'C': [[(R, T + k + s * .6), (R, T + k), (R - k, T), (L + k, T), (L, T + k), (L, B - k), (L + k, B), (R - k, B), (R, B - k), (R, B - k - s * .6)]],
        'D': [bowl(T, B), [(L, T), (L, B)]],
        'E': [[(R, T), (L, T), (L, B), (R, B)], [(L, M), (R - s * .5, M)]],
        'F': [[(R, T), (L, T), (L, B)], [(L, P), (R - s * .5, P)]],
        'G': [[(R, T + k + s * .4), (R, T + k), (R - k, T), (L + k, T), (L, T + k), (L, B - k), (L + k, B), (R - k, B), (R, B - k), (R, P), (C + s * .2, P)]],
        'H': [[(L, T), (L, B)], [(R, T), (R, B)], [(L, M), (R, M)]],
        'I': [[(C, T), (C, B)]],
        'J': [[(R, T), (R, B - k), (R - k, B), (L + k, B), (L, B - k), (L, B - k - s * .4)]],
        'K': [[(L, T), (L, B)], [(R, T), (R, T + s * .2), (L + s * .9, M), (R, B - s * .2), (R, B)]],
        'L': [[(L, T), (L, B), (R, B)]],
        'M': [[(L, B), (L, T)], [(L, T + s * .3), (C, M + s * .3), (R, T + s * .3)], [(R, T), (R, B)]],
        'N': [[(L, B), (L, T)], [(L, T + s * .4), (R, B - s * .4)], [(R, B), (R, T)]],
        'O': [loop],
        'P': [bowl(T, P + s * .5), [(L, T), (L, B)]],
        'Q': [loop, [(C + s * .2, B - k - s * .3), (R, B)]],
        'R': [bowl(T, P), [(L, T), (L, B)], [(C, P), (R, B - s * .3), (R, B)]],
        'S': [[(R, T + k + s * .2), (R, T + k), (R - k, T), (L + k, T), (L, T + k), (L, M - k), (L + k, M), (R - k, M), (R, M + k), (R, B - k), (R - k, B), (L + k, B), (L, B - k), (L, B - k - s * .2)]],
        'T': [[(L - s / 2 + s / 2, T), (R, T)], [(C, T), (C, B)]],
        'U': [[(L, T), (L, B - k), (L + k, B), (R - k, B), (R, B - k), (R, T)]],
        'V': [[(L, T), (L, M), (C, B - s * .2), (R, M), (R, T)]],
        'W': [[(L, T), (L, B)], [(L, B - s * .3), (C, M - s * .3), (R, B - s * .3)], [(R, T), (R, B)]],
        'X': [[(L, T), (L, T + s * .4), (R, B - s * .4), (R, B)], [(R, T), (R, T + s * .4), (L, B - s * .4), (L, B)]],
        'Y': [[(L, T), (L, M - k * .6), (C, M + k * .6), (R, M - k * .6), (R, T)], [(C, M + k * .4), (C, B)]],
        'Z': [[(L, T), (R, T), (R, T + s * .4), (L, B - s * .4), (L, B), (R, B)]],
        '0': [loop],
        '1': [[(C - k, T + k), (C, T), (C, B)], [(C - k - s * .2, T + k), (C, T + s * .2)]],
        '2': [[(L, T + k + s * .2), (L, T + k), (L + k, T), (R - k, T), (R, T + k), (R, M - k * .4), (L, B - s * .6), (L, B), (R, B)]],
        '3': [[(L, T + k), (L + k, T), (R - k, T), (R, T + k), (R, M - k), (R - k, M), (C - s * .4, M)], [(R - k, M), (R, M + k), (R, B - k), (R - k, B), (L + k, B), (L, B - k)]],
        '4': [[(L, T), (L, P + s * .5), (R, P + s * .5)], [(R, T), (R, B)]],
        '5': [[(R, T), (L, T), (L, M), (R - k, M), (R, M + k), (R, B - k), (R - k, B), (L + k, B), (L, B - k)]],
        '6': [[(R, T + k), (R - k, T), (L + k, T), (L, T + k), (L, B - k), (L + k, B), (R - k, B), (R, B - k), (R, M + k), (R - k, M), (L, M)]],
        '7': [[(L, T), (R, T), (R, T + s * .6), (C - s * .2, M + s * .4), (C - s * .2, B)]],
        '8': [[(L + k, T), (R - k, T), (R, T + k), (R, M - k), (R - k, M), (L + k, M), (L, M - k), (L, T + k), (L + k, T)], [(L + k, M), (R - k, M), (R, M + k), (R, B - k), (R - k, B), (L + k, B), (L, B - k), (L, M + k), (L + k, M)]],
        '9': [[(L, B - k), (L + k, B), (R - k, B), (R, B - k), (R, T + k), (R - k, T), (L + k, T), (L, T + k), (L, M - k), (L + k, M), (R, M)]],
        '.': [[(C, B), (C, B)]], ':': [[(C, M - s), (C, M - s)], [(C, B - s * .5), (C, B - s * .5)]], ',': [[(R, B - s * 1.4), (R, B - s * .5), (L, B + s * .3)], [(R, B - s * 1.4), (R, B - s * 1.4)]],
        '-': [[(L, M), (R, M)]], '+': [[(L, M), (R, M)], [(C, M - (W - s) / 2), (C, M + (W - s) / 2)]],
        '/': [[(L, B), (L, B - s * .4), (R, T + s * .4), (R, T)]], '#': [[(L + s * .7, T), (L + s * .7, B)], [(R - s * .7, T), (R - s * .7, B)], [(L, M - s), (R, M - s)], [(L, M + s * 1.2), (R, M + s * 1.2)]],
        '%': [[(L, T), (L, T + s * 1.2)], [(L + s, T), (L + s, T + s * 1.2)], [(R, B - s * 1.2), (R, B)], [(R - s, B - s * 1.2), (R - s, B)], [(R - s * .2, T), (R - s * .2, T + s * .5), (L + s * .2, B - s * .5), (L + s * .2, B)]],
        '?': [[(L, T + k), (L + k, T), (R - k, T), (R, T + k), (R, M - k * .6), (C, M + k * .2), (C, M + s)], [(C, B), (C, B)]],
        '<': [[(R, M - (W - s)), (L, M), (R, M + (W - s))]], '>': [[(L, M - (W - s)), (R, M), (L, M + (W - s))]],
        "'": [[(C, T), (C, T + s)]],
    }

WIDE = {'M': 1.3, 'W': 1.3, 'I': 0, '1': .62, '.': 0, ':': 0, ',': .42, "'": 0, '-': .7, '+': .85, '/': .85, 'E': .92, 'F': .9, 'L': .9, '<': .6, '>': .6, '%': 1.45, '#': 1.15, 'J': .92, 'T': 1.0}

def inside(px, py, strokes, s):
    h = s / 2
    for st in strokes:
        n = len(st)
        for i in range(n - 1):
            (x0, y0), (x1, y1) = st[i], st[i + 1]
            dx, dy = x1 - x0, y1 - y0
            d = (dx * dx + dy * dy) ** .5
            if d == 0:
                if abs(px - x0) <= h and abs(py - y0) <= h: return 1
                continue
            t, o = ((px - x0) * dx + (py - y0) * dy) / d, abs((px - x0) * dy - (py - y0) * dx) / d
            square = dx == 0 or dy == 0
            a = -h if square and i == 0 and st[0] != st[-1] else 0
            b = d + (h if square and i == n - 2 and st[0] != st[-1] else 0)
            if a <= t <= b and o <= h: return 1
            if 0 < i and (px - x0) ** 2 + (py - y0) ** 2 <= h * h * 1.15: return 1
            if st[0] == st[-1] and i == 0 and (px - x0) ** 2 + (py - y0) ** 2 <= h * h * 1.15: return 1
    return 0

def draw(strokes, W, H, s, move=None, Q=6):
    out = []
    for y in range(H):
        for x in range(W):
            n = 0
            for j in range(Q):
                for i in range(Q):
                    px, py = x + (i + .5) / Q, y + (j + .5) / Q
                    if move:
                        q = move(px, py)
                        if q is None: continue
                        px, py = q
                    n += inside(px, py, strokes, s)
            out.append(round(255 * n / (Q * Q)))
    return out

def face(H, W, s, k, gap, chars):
    glyphs, cover = [], []
    for c in chars:
        w = s if WIDE.get(c, 1) == 0 else max(s * 2, round(W * WIDE.get(c, 1)))
        if c in 'TIVY' and (w - s) % 2 and c != 'I': w += 1
        glyphs.append((c, w, len(cover)))
        cover += draw(shapes(w, H, s, k)[c], w, H, s)
    return glyphs, cover

ALL = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:,-+/#%?<>'"
SIZES = [("SMALL", 16, 9, 2, 2, 2, ALL), ("MIDDLE", 20, 12, 3, 3, 3, ALL), ("LARGE", 34, 20, 5, 5, 4, "0123456789.:SARMED"), ("TINY", 13, 7, 2, 2, 2, ALL)]

def sign(W, H, hit, Q=8):
    return [round(255 * sum(hit(x + (i + .5) / Q, y + (j + .5) / Q) for j in range(Q) for i in range(Q)) / (Q * Q)) for y in range(H) for x in range(W)]

def disc(size): return sign(size, size, lambda x, y: (x - size / 2) ** 2 + (y - size / 2) ** 2 <= (size / 2) ** 2)

def turn(x, y):                                            # a ring, open at the top right, with an arrow head; the knob's middle
    import math
    dx, dy = x - 8.5, y - 8.5
    d, a = math.hypot(dx, dy), math.degrees(math.atan2(dy, dx)) % 360
    head = abs((x - 13.2) + (y - 5.6)) < 0 or (9.6 <= x <= 16.4 and 1.4 <= y <= 7.4 and (x - 9.6) >= (7.4 - y) * 1.0 - 0.0 and x <= 16.4 and (x - 9.6) + (y - 1.4) >= 6.0)
    return d <= 2.2 or (5.3 <= d <= 7.6 and 5 <= a <= 305) or head

def press(x, y):                                           # an arrow down onto a bar
    u = abs(x - 8.5)
    return (u <= 1.3 and 3 <= y <= 7.5) or (7 <= y <= 11 and u <= (11 - y) * 1.05) or (12 <= y <= 13.9 and u <= 4.2)

def swap(x, y):                                            # to the other one and back
    a = (2 <= y <= 3.8 and x <= 6) or (4.6 <= x <= 8 and abs(y - 2.9) <= (8 - x) * .85)
    b = (7.2 <= y <= 9 and x >= 2) or (0 <= x <= 3.4 and abs(y - 8.1) <= x * .85)
    return a or b

SIGNS = [("SIGN_TURN", 17, 17, lambda: sign(17, 17, turn)), ("SIGN_DISC", 17, 17, lambda: disc(17)), ("SIGN_CORE", 17, 17, lambda: sign(17, 17, lambda x, y: (x - 8.5) ** 2 + (y - 8.5) ** 2 <= 7.1 ** 2)),
         ("SIGN_PRESS", 17, 17, lambda: sign(17, 17, press)), ("SIGN_CAP", 19, 19, lambda: disc(19)), ("SIGN_SWAP", 8, 11, lambda: sign(8, 11, swap))]

def rows(v, n=24): return "\n".join("    " + ",".join(map(str, v[i:i + n])) + "," for i in range(0, len(v), n))

def wordmark():
    H, W, s, k, gap = 52, 37, 12, 9, 5
    strokes, x = [], 0
    for c in "BUTCHER":
        w = W + (1 if c == 'T' else 0)
        # the mark's C has open arms: at this weight the text's would close to an O
        own = [[(w - s / 2, s / 2), (s / 2 + k, s / 2), (s / 2, s / 2 + k), (s / 2, H - s / 2 - k), (s / 2 + k, H - s / 2), (w - s / 2, H - s / 2)]]
        strokes += [[(a + x, b) for a, b in st] for st in (own if c == 'C' else shapes(w, H, s, k)[c])]
        x += w + gap
    total, push = x - gap, 5
    edge = lambda px: 36 - px * 16 / total                 # the blade: from low on the left to high on the right
    def move(px, py):
        e = edge(px)
        if py < e - 1.3: return px, py
        if py > e + 1.7: return px - push, py
        return None
    return total + push, H, draw(strokes, total + push, H, s, move, 5)

if __name__ == "__main__":
    text = ["// Made by tools/butcher_type.py; change that, not this file. The letters are drawn there, from strokes.",
            "#ifndef BUTCHER_TYPE_H", "#define BUTCHER_TYPE_H", "",
            "struct TypeGlyph { unsigned char letter, wide; unsigned short at; };",
            "struct TypeFace { int tall, gap, space, count; const TypeGlyph* glyphs; const unsigned char* cover; };", ""]
    names = []
    for name, H, W, s, k, gap, chars in SIZES:
        g, c = face(H, W, s, k, gap, chars)
        text += ["static const TypeGlyph TYPE_%s_GLYPHS[%d] = {" % (name, len(g)), "    " + " ".join("{%d,%d,%d}," % (ord(a), w, o) for a, w, o in g), "};",
                 "static const unsigned char TYPE_%s_COVER[%d] = {" % (name, len(c)), rows(c), "};", ""]
        names.append("    {%d, %d, %d, %d, TYPE_%s_GLYPHS, TYPE_%s_COVER}," % (H, gap, round(W * .62), len(g), name, name))
    W, H, c = wordmark()
    text += ["static const TypeFace TYPE[%d] = {" % len(names)] + names + ["};", "", "enum { WORDMARK_WIDE = %d, WORDMARK_TALL = %d };" % (W, H),
             "static const unsigned char WORDMARK[WORDMARK_WIDE * WORDMARK_TALL] = {", rows(c, 32), "};", "", "// The signs of the controls.", "enum { SIGN = 17, SIGN_CAP_WIDE = 19, SIGN_SWAP_WIDE = 8, SIGN_SWAP_TALL = 11 };"]
    for name, w, h, made in SIGNS: text += ["static const unsigned char %s[%d] = {" % (name, w * h), rows(made(), 34), "};"]
    text += ["", "#endif", ""]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "butcher_type.h"), "w", newline="\n") as f:
        f.write("\n".join(text))
