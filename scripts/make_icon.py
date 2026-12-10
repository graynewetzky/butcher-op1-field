"""Draws thumbs/butcher.png, the catalog picture: 300 x 240 (5:4), RGBA on a transparent ground: a sampler's screen with a
waveform, a cleaver through it, BUTCHER's own wordmark (src/tools/butcher_type.py) and its four knobs. Needs only Python 3,
and is deterministic.
   python3 -I scripts/make_icon.py thumbs/butcher.png"""
import importlib.util
import math
import os
import struct
import sys
import zlib

W, H, SS = 300, 240, 4                                  # drawn SS times as large, then averaged down
INK, PANEL, WELL, EDGE = (0x10, 0x0F, 0x0E), (0x2C, 0x2A, 0x27), (0x0A, 0x09, 0x08), (0x58, 0x53, 0x4B)
CREAM, GREY, AMBER = (0xEE, 0xE6, 0xD6), (0x86, 0x80, 0x74), (0xFF, 0xB0, 0x30)
NAVY, TAN, ORANGE = (0x24, 0x3C, 0x64), (0xCF, 0xA4, 0x70), (0xEE, 0x5E, 0x2C)
STEEL, SHINE, SHADE = (0xC9, 0xC6, 0xBE), (0xF4, 0xF1, 0xEA), (0x8E, 0x8A, 0x82)
CUT = 176.0                                             # where the blade stands


class Picture:
    def __init__(self):
        self.p = [[None] * (W * SS) for _ in range(H * SS)]

    def fill(self, x0, y0, x1, y1, inside, colour):
        for py in range(max(0, int(y0 * SS)), min(H * SS, math.ceil(y1 * SS))):
            for px in range(max(0, int(x0 * SS)), min(W * SS, math.ceil(x1 * SS))):
                if inside((px + 0.5) / SS, (py + 0.5) / SS):
                    self.p[py][px] = colour

    def box(self, x, y, w, h, colour, r=0.0):
        def inside(cx, cy):
            dx, dy = max(x + r - cx, cx - (x + w - r), 0), max(y + r - cy, cy - (y + h - r), 0)
            return dx * dx + dy * dy <= r * r if r else x <= cx < x + w and y <= cy < y + h
        self.fill(x, y, x + w, y + h, inside, colour)

    def shape(self, points, colour):
        """A polygon."""
        n = len(points)
        def inside(x, y):
            odd = False
            for i in range(n):
                (xa, ya), (xb, yb) = points[i], points[(i + 1) % n]
                if (ya > y) != (yb > y) and x < (xb - xa) * (y - ya) / (yb - ya) + xa:
                    odd = not odd
            return odd
        xs, ys = [q[0] for q in points], [q[1] for q in points]
        self.fill(min(xs), min(ys), max(xs), max(ys), inside, colour)

    def png(self):
        rows = []
        for y in range(H):
            row = bytearray([0])
            for x in range(W):
                got = [c for sy in range(SS) for c in self.p[y * SS + sy][x * SS:(x + 1) * SS] if c is not None]
                if got:
                    row += bytes(int(round(sum(c[i] for c in got) / len(got))) for i in range(3))
                    row.append(int(round(255 * len(got) / (SS * SS))))
                else:
                    row += b"\0\0\0\0"
            rows.append(bytes(row))

        def chunk(tag, data):
            return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


def loud(x):
    """The waveform's half height at x: a kick, a hat, a snare, a hat."""
    total = 0.0
    for at, high, fall in ((34, 40, 17), (76, 15, 6), (112, 34, 12), (150, 14, 6), (186, 40, 17), (226, 16, 6), (254, 30, 10)):
        if x >= at:
            total = max(total, high * math.exp(-(x - at) / fall))
    return max(1.2, total * (0.86 + 0.14 * math.cos(x * 2.1)))


def wordmark():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    spec = importlib.util.spec_from_file_location("butcher_type", os.path.join(here, "src", "tools", "butcher_type.py"))
    made = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(made)
    return made.wordmark()


def main(path):
    p = Picture()
    p.box(6, 14, 288, 222, INK, 16)                     # the machine: outline, edge, faceplate
    p.box(10, 18, 280, 214, EDGE, 13)
    p.box(12, 21, 276, 211, PANEL, 11)
    p.box(22, 32, 256, 104, INK, 5)                     # the screen
    p.box(25, 35, 250, 98, WELL, 3)
    for k in range(80):                                 # the sound: what lies right of the blade has dropped
        x = 29 + k * 3.05
        if x < CUT - 5:
            h, y, c = loud(x), 84, CREAM if x >= 110 else GREY
        elif x > CUT + 5 and x < 272:
            h, y, c = loud(x), 92, AMBER
        else:
            continue
        p.box(x, y - h, 2.1, 2 * h, c)
    s, c = math.sin(math.radians(9)), math.cos(math.radians(9))
    def place(points): return [(CUT + x * c - y * s, 118 + x * s + y * c) for x, y in points]   # the cleaver, its edge's foot at the cut
    p.shape(place([(-5, 9), (-5, -113), (66, -113), (66, -27), (52, 9)]), INK)
    p.shape(place([(-1, 4), (-1, -109), (62, -109), (62, -28), (49, 4)]), STEEL)
    p.shape(place([(-1, 4), (-1, -109), (9, -109), (9, 4)]), SHINE)     # the ground edge
    p.shape(place([(55, -109), (62, -109), (62, -28), (49, 4), (44, 4), (55, -26)]), SHADE)
    hole = place([(44, -92)])[0]
    p.box(hole[0] - 6.5, hole[1] - 6.5, 13, 13, INK, 6.5)
    wide, tall, cover = wordmark()
    scale = 252.0 / wide
    def mark(x, y):
        u, v = int((x - 24) / scale), int((y - 150) / scale)
        return 0 <= u < wide and 0 <= v < tall and cover[v * wide + u] > 127
    p.fill(24, 150, 276, 150 + tall * scale, mark, CREAM)
    for k, colour in enumerate((NAVY, TAN, CREAM, ORANGE)):             # the four knobs
        x = 60 + k * 60
        p.box(x - 9.5, 203.5, 19, 19, INK, 9.5)
        p.box(x - 7.5, 205.5, 15, 15, colour, 7.5)
        p.box(x - 1, 206.5, 2, 5.5, CREAM if k == 0 else INK)
    with open(path, "wb") as f:
        f.write(p.png())


main(sys.argv[1])
