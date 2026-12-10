// BUTCHER: chopping, as plain arithmetic for the display thread. A chop is two places in the sample; nothing here
// touches the sound. Each change leaves every chop at least BC_LEAST_FRAMES long and inside the sample after every
// single store, because a note may begin between two of them.
#ifndef BUTCHER_CHOP_H
#define BUTCHER_CHOP_H

#include "butcher_view.h"

enum { BC_NOVEL_BUDGET = 192, BC_GAP = 35, BC_SNAP_MOST = 441 };   // blocks a frame; 50 ms between two hits; 10 ms

static inline int bc_mono(const short* pcm, u32 at) { return pcm[2u * at] + pcm[2u * at + 1u]; }

// The nearest place from `low` to `high` where left and right together cross zero, or `at` when none is within 10 ms.
static inline u32 bc_snap(const short* pcm, u32 at, u32 low, u32 high) {
    for (u32 d = 0; d < (u32)BC_SNAP_MOST; ++d) {
        if (at >= low + d + 1u && at - d <= high) { int a = bc_mono(pcm, at - d - 1u), b = bc_mono(pcm, at - d); if ((a < 0) != (b < 0) || !b) return at - d; }
        if (at + d >= low + 1u && at + d <= high) { int a = bc_mono(pcm, at + d - 1u), b = bc_mono(pcm, at + d); if ((a < 0) != (b < 0) || !b) return at + d; }
    }
    return at;
}

static inline void bc_region(const BcSample* s, u32 chop, u32* start, u32* end) {
    *start = s->sheet.count ? s->sheet.c[chop].start : s->start;
    *end = s->sheet.count ? s->sheet.c[chop].end : s->end;
}

static inline void bc_sound_of(BcChop* to, const BcChop* from) {   // everything but the place
    u32 start = to->start, end = to->end;
    *to = *from;
    to->start = start;
    to->end = end;
}

// A whole sample plays while its key is held; its chops, from the first cut on, play to their ends at a tap.
static inline void bc_first_cut(BcSheet* h) { for (u32 k = 0; k < (u32)BC_CHOPS; ++k) h->c[k].mode = BC_ONE_SHOT; }

// A cut at `at`: the chop it falls into becomes two, the new one with the settings of the old on the key behind it.
// Answers the new chop, or 0 when there is no room.
static inline u32 bc_split(BcSample* s, u32 at) {
    BcSheet* h = &s->sheet;
    if (!h->count) {
        h->c[0].start = s->start;
        h->c[0].end = s->end;
        h->count = 1;
    }
    u32 n = h->count, i = h->selected < n ? h->selected : 0u;
    if (!(at > h->c[i].start && at < h->c[i].end)) for (i = 0; i < n; ++i) if (at > h->c[i].start && at < h->c[i].end) break;
    if (i == n || n == (u32)BC_CHOPS || at - h->c[i].start < (u32)BC_LEAST_FRAMES || h->c[i].end - at < (u32)BC_LEAST_FRAMES) {
        if (n == 1u) h->count = 0;
        return 0;
    }
    if (n == 1u) bc_first_cut(h);
    for (u32 k = n; k > i; --k) h->c[k] = h->c[k - 1u];
    h->c[i + 1u].start = at;
    h->c[i].end = at;
    h->count = n + 1u;
    h->selected = i + 1u;
    return i + 1u;
}

static inline void bc_unsplit(BcSample* s, u32 i) {       // a chop away: the one before takes its place in the sound when they touched
    BcSheet* h = &s->sheet;
    u32 n = h->count;
    if (i >= n) return;
    if (n <= 2u) { h->count = h->selected = 0; h->c[0].mode = BC_GATED; return; }  // one chop is the whole region again
    if (i && h->c[i - 1u].end == h->c[i].start) h->c[i - 1u].end = h->c[i].end;
    else if (!i && h->c[0].end == h->c[1].start) h->c[1].start = h->c[0].start;
    h->count = n - 1u;
    for (u32 k = i; k + 1u < n; ++k) h->c[k] = h->c[k + 1u];
    h->selected = i ? i - 1u : 0u;
}

// A chop's start (`which` 0) or end (1) moved to `at`. `joined`: the neighbour that touches it there moves along.
static inline u32 bc_edge(BcSample* s, u32 i, u32 which, u32 at, int joined, int snap) {
    BcSheet* h = &s->sheet;
    BcChop* c = &h->c[i];
    const u32 least = BC_LEAST_FRAMES;
    if (which == 0) {
        BcChop* o = joined && i && h->c[i - 1u].end == c->start ? &h->c[i - 1u] : 0;
        u32 low = o ? o->start + least : 0u, high = c->end - least;
        at = at < low ? low : at > high ? high : at;
        if (snap) at = bc_snap(s->pcm, at, low, high);
        if (o && at < c->start) o->end = at;
        c->start = at;
        if (o) o->end = at;
    } else {
        u32 low = c->start + least, high = s->frames;
        at = at < low ? low : at > high ? high : at;
        if (snap && at < high) at = bc_snap(s->pcm, at, low, high - 1u);
        c->end = at;
    }
    return at;
}

// The chops from cuts in rising order; each runs to the next. Cuts too near the one before are left out. The settings
// stay with the keys.
static inline void bc_from(BcSample* s, const u32* cut, u32 cuts) {
    BcSheet* h = &s->sheet;
    u32 n = 0, at = s->start, end = s->end, first = !h->count;
    h->count = 0;
    for (u32 k = 0; k < cuts && n + 1u < (u32)BC_CHOPS; ++k) {
        if (cut[k] < at + (u32)BC_LEAST_FRAMES || cut[k] + (u32)BC_LEAST_FRAMES > end) continue;
        h->c[n].start = at;
        h->c[n].end = cut[k];
        at = cut[k];
        ++n;
    }
    h->c[n].start = at;
    h->c[n].end = end;
    h->selected = 0;
    if (n && first) bc_first_cut(h);
    h->count = n ? n + 1u : 0u;
}

static inline void bc_equal(BcSample* s, u32 n, int snap) {
    u32 cut[BC_CHOPS], cuts = 0, step = bc_div((s->end - s->start) << 8, n);
    for (u32 k = 1; k < n; ++k) {
        u32 at = s->start + (step * k >> 8);
        cut[cuts++] = snap ? bc_snap(s->pcm, at, s->start + 1u, s->end - 1u) : at;
    }
    bc_from(s, cut, cuts);
}

// What is new in the sound, a number a block: how far the sound jumps from frame to frame, and a part of its peak.
// Built a little each frame after a sample is there.
struct BcNovelty { u32 number, done; unsigned short* of; };

static inline void bc_novel(BcNovelty* w, const BcSample* s) {
    if (!w->of || !s->frames) return;
    if (w->number != s->number) { w->number = s->number; w->done = 0; }
    u32 blocks = s->blocks, to = blocks - w->done > (u32)BC_NOVEL_BUDGET ? w->done + (u32)BC_NOVEL_BUDGET : blocks;
    const unsigned short* peaks = bc_peaks(s);
    for (u32 b = w->done; b < to; ++b) {
        const short* p = s->pcm + b * (2u * BC_FRAMES);
        int l = p[0], r = p[1], sum = 0;
        for (u32 k = 1; k < (u32)BC_FRAMES; ++k) {
            p += 2;
            int dl = p[0] - l, dr = p[1] - r;
            l = p[0];
            r = p[1];
            sum += bc_high(dl, -dl) + bc_high(dr, -dr);
        }
        u32 v = ((u32)sum >> 7) + (peaks[b] >> 2);
        w->of[b] = (unsigned short)(v > 65535u ? 65535u : v);
    }
    w->done = to;
}

// Up to `n` chops at the strongest hits of the region. A hit is a block well over the eight before it, the strongest
// within 50 ms; the cut stands where its sound begins to rise.
static inline void bc_hits(BcSample* s, const BcNovelty* w, u32 n, int snap) {
    u32 at[BC_CHOPS], found = 0, want = n - 1u;
    int force[BC_CHOPS];
    u32 first = (s->start >> 6) + 8u, last = s->end >> 6, candidate = 0;
    int strength = 0, sum = 0;
    if (w->number != s->number || last > w->done) last = w->number == s->number ? w->done : 0u;
    for (u32 b = first - 8u; b < first && b < last; ++b) sum += w->of[b];
    for (u32 b = first; b <= last; ++b) {
        int up = 0;
        if (b < last) {
            int mean = sum >> 3;
            up = w->of[b] - mean;
            if (up * 4 < mean || up < 24) up = 0;
            sum += w->of[b] - w->of[b - 8u];
        }
        if (strength && (b == last || b - candidate >= (u32)BC_GAP)) {   // the candidate stands: is it among the strongest?
            u32 k = found;
            if (found == want) { k = 0; for (u32 j = 1; j < found; ++j) if (force[j] < force[k]) k = j; if (want == 0 || force[k] >= strength) k = BC_CHOPS; }
            if (k < (u32)BC_CHOPS) { at[k] = candidate; force[k] = strength; if (k == found) ++found; }
            strength = 0;
        }
        if (up > strength) { strength = up; candidate = b; }
    }
    for (u32 i = 1; i < found; ++i) for (u32 j = i; j && at[j] < at[j - 1u]; --j) { u32 t = at[j]; at[j] = at[j - 1u]; at[j - 1u] = t; }
    for (u32 i = 0; i < found; ++i) {
        u32 b = at[i], f = (b - 1u) << 6, to = (b + 1u) << 6;
        int level = bc_high(bc_peaks(s)[b], b + 1u < s->blocks ? bc_peaks(s)[b + 1u] : 0) >> 2;
        while (f < to) { int l = s->pcm[2u * f], q = s->pcm[2u * f + 1u]; if (bc_high(bc_high(l, ~l), bc_high(q, ~q)) >= level) break; ++f; }
        f -= 16u;                                         // a third of a millisecond of air
        at[i] = snap ? bc_snap(s->pcm, f, s->start + 1u, f) : f;   // back only: the hit itself is never clipped
    }
    bc_from(s, at, found);
}

#endif
