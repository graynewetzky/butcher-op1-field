// BUTCHER: the colours of old samplers, as plain arithmetic: 64 frames at a time, the same steps whether a key of the
// COLOR page is heard through them (the audio thread, one voice) or a whole recording is written through them (the
// display thread). No allocation, no division, nothing but the state handed in.
//
//   low pass, a little low end, drive into a soft bend, the machine's rate and bits, low pass, gain
//
// Left and right share the machine's clock and nothing else. Off, it is not run: the sound is untouched.
#ifndef BUTCHER_COLOR_H
#define BUTCHER_COLOR_H

#include "butcher_core.h"
#include "butcher_colors.h"

#ifdef OP1F_HOST
static inline int bc_mul(int a, int b) { return (int)(((long long)a * b) >> 31); }
static inline int bc_add(int a, int b) { long long s = (long long)a + b; return s > 0x7fffffffll ? 0x7fffffff : s < -0x80000000ll ? (int)0x80000000 : (int)s; }
#else
static inline int bc_mul(int a, int b) { int r; asm("%0 = %1 * %2 (T);" : "=d"(r) : "d"(a), "d"(b)); return r; }
static inline int bc_add(int a, int b) { return __builtin_bfin_add_fr1x32(a, b); }
#endif

struct BcColorSide { int low[2], warm, before, held, last, after[2]; };   // what the first low pass keeps, the low end, what came to the clock, what the second keeps
struct BcColor { u32 phase; BcColorSide side[2]; };

// Each step is a pass of its own over the 64 frames: the processor then keeps all a pass needs in its registers.
// Full scale is 2^27 inside, so that what a filter or the drive adds has room.
template <int LAST> static inline void bc_low_pass(int* x, int* kept, int b0, int b1, int b2, int gain) {   // the first takes 16 bits in, the last gives them out
    int s = kept[0], t = kept[1];
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int in = bc_mul(LAST ? *x : *x * 4096, b0), y = in + s;
        s = 2 * (in + bc_mul(y, b1)) + t;
        t = in + bc_mul(y, b2);
        *x++ = LAST ? (bc_mul(y, gain) + 512) >> 10 : y;
    }
    kept[0] = s;
    kept[1] = t;
}

static inline void bc_drive(int* x, int* kept, int low, int drive, int bend) {   // bent up to one and a half times full scale, flat from there
    const int rail = 3 << 22;
    int warm = *kept;
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int v = *x;
        warm += bc_mul(v - warm, BC_COLOR_WARM);
        v = bc_mul(v + bc_mul(warm, low), drive);
        int q = bc_high(bc_low(v, rail), -rail) * 128;   // one is 2^30
        *x++ = (q >> 3) - bc_mul(bc_mul(bc_mul(q, q), q), bend);
    }
    *kept = warm;
}

// The machine's clock: its tick falls between two samples, there the sound is read and rounded to the machine's bits;
// between ticks it is held, or joined by a line.
static inline void bc_clock(BcColorSide* s, const BcColorSet* c, u32 phase, int* x) {
    const u32 step = c->step;
    const int line = c->held ? 0 : -1;
    int before = s->before, held = s->held, last = s->last;
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int v = *x;
        phase += step;
        if (phase >> 16) {
            phase &= 0xffffu;
            int at = v - bc_mul(v - before, (int)((u32)bc_low((int)((phase >> 1) * c->inverse), 0x1fffffff) << 2));
            u32 bits = c->size;
            if (c->follows) { int m = bc_high(at, ~at); bits -= m < 1 << 23 ? 4u : m < 1 << 25 ? 2u : m < 1 << 26; }
            last = held;
            held = (int)((u32)(at + (1 << (bits - 1u))) >> bits << bits);
        }
        before = v;
        *x++ = line ? last + bc_mul(held - last, (int)(phase << 15)) : held;
    }
    s->before = before;
    s->held = held;
    s->last = last;
}

// `x` is 16 bits of sound and may come back over them, at most four times: whoever keeps it holds it or turns it down.
static inline void bc_color_side(BcColorSide* s, const BcColorSet* c, u32 phase, int* x) {
    bc_low_pass<0>(x, s->low, c->b0, c->b1, c->b2, 0);
    bc_drive(x, &s->warm, c->low, c->drive, c->bend);
    bc_clock(s, c, phase, x);
    bc_low_pass<1>(x, s->after, c->c0, c->c1, c->c2, c->gain);
}

static __attribute__((noinline)) void bc_color(BcColor* s, const BcColorSet* c, int* left, int* right) {
    u32 phase = s->phase;
    bc_color_side(&s->side[0], c, phase, left);
    bc_color_side(&s->side[1], c, phase, right);
    s->phase = (phase + c->step * (u32)BC_FRAMES) & 0xffffu;
}

static inline void bc_color_fresh(BcColor* s) { bc_word* w = (bc_word*)s; for (u32 n = sizeof *s >> 2; n; --n) *w++ = 0; }

#endif
