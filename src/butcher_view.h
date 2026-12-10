// BUTCHER: the waveform's summaries, the view and the markers, as plain arithmetic for the display thread. No call of
// the base. What one frame does here is bounded whatever the sample's length (the host test counts it).
#ifndef BUTCHER_VIEW_H
#define BUTCHER_VIEW_H

#include "butcher_core.h"

enum { BC_COLUMNS = 456, BC_DIRECT = 32, BC_SUM_BUDGET = 2048 };

#ifndef BC_READ
#define BC_READ(n) ((void)0)                              // the host test counts what is read
#endif

static inline u32 bc_div(u32 a, u32 b) {                  // a pack links no division
    u32 q = 0, r = 0;
    for (int k = 31; k >= 0; --k) {
        r = r << 1 | (a >> k & 1u);
        if (r >= b) { r -= b; q |= 1u << k; }
    }
    return q;
}

// The coarse peaks: one for 16 blocks, the loudest of them. Built here, a little each frame, behind the recorder.
struct BcSummary { u32 number, done; };                   // of which recording; blocks summed up

static inline void bc_sum(BcSummary* c, const BcSample* s, u32 ready) {
    if (c->number != s->number) { c->number = s->number; c->done = 0; }
    const unsigned short* peaks = bc_peaks(s);
    unsigned short* coarse = bc_coarse(s);
    u32 to = ready - c->done > (u32)BC_SUM_BUDGET ? c->done + (u32)BC_SUM_BUDGET : ready;
    if (c->done > ready) return;
    for (u32 b = c->done; b < to; ++b) {
        u32 at = b >> 4, p = peaks[b];
        if (!(b & 15u) || p > coarse[at]) coarse[at] = (unsigned short)p;
    }
    BC_READ(to - c->done);
    c->done = to;
}

// The waveform: BC_COLUMNS peaks of `span` frames from `view` on. Up to 32 frames a column the sound itself is read;
// above, each column takes the blocks that begin in it, whole groups of 16 from the coarse peaks.
static inline void bc_columns(const BcSample* s, const BcSummary* c, u32 frames, u32 view, u32 span, unsigned short* out) {
    if (!frames || !span) {
        for (u32 k = 0; k < (u32)BC_COLUMNS; ++k) out[k] = 0;
        return;
    }
    const short* pcm = s->pcm;
    const unsigned short *peaks = bc_peaks(s), *coarse = bc_coarse(s);
    u32 step = bc_div(span << 8, BC_COLUMNS), blocks = frames >> 6, done = c->number == s->number ? c->done : 0u;
    u32 a = view;
    for (u32 k = 0; k < (u32)BC_COLUMNS; ++k) {
        u32 next = k + 1u == (u32)BC_COLUMNS ? view + span : view + ((k + 1u) * step >> 8), b = next;
        if (b > frames) b = frames;
        if (a >= frames) a = frames - 1u;
        if (b <= a) b = a + 1u;
        int most = 0;
        if (step >> 8 <= (u32)BC_DIRECT) {
            for (const short *p = pcm + 2u * a, *end = pcm + 2u * b; p < end; ++p) { int x = *p; most = bc_high(most, bc_high(x, ~x)); }
            BC_READ(2u * (b - a));
        } else {
            u32 i = (a + 63u) >> 6, to = (b + 63u) >> 6;
            if (i == to) i = a >> 6, to = i + 1u;
            if (to > blocks) to = blocks;
            while (i < to) {
                if (!(i & 15u) && i + 16u <= to && i + 16u <= done) { most = bc_high(most, coarse[i >> 4]); i += 16u; }
                else { most = bc_high(most, peaks[i]); ++i; }
                BC_READ(1);
            }
        }
        out[k] = (unsigned short)most;
        a = next;
    }
}

// What the trim page shows of the sample, and its two markers.
struct BcView { u32 number, zoom, view, marker; };        // `marker`: the one moved last, 0 the start, 1 the end

static inline u32 bc_span(u32 frames, u32 zoom) { return frames >> zoom; }

static inline void bc_look(BcView* v, u32 frames, u32 focus) {   // `focus` in the middle, inside the sample
    u32 span = bc_span(frames, v->zoom), half = span >> 1;
    u32 view = focus > half ? focus - half : 0u;
    v->view = view > frames - span ? frames - span : view;
}

static inline void bc_zoom(BcView* v, u32 frames, int steps, u32 focus) {
    for (; steps > 0 && bc_span(frames, v->zoom + 1u) >= (u32)BC_COLUMNS; --steps) ++v->zoom;
    for (; steps < 0 && v->zoom; ++steps) --v->zoom;
    bc_look(v, frames, focus);
}

static inline u32 bc_moved(u32 at, int steps, u32 by, u32 low, u32 high) {
    if (steps > 64) steps = 64;
    if (steps < -64) steps = -64;
    if (steps < 0) { u32 d = (u32)-steps * by; return at < low + d ? low : at - d; }
    u32 d = (u32)steps * by;
    return d > high || at > high - d ? high : at + d;
}

static inline void bc_scroll(BcView* v, u32 frames, int steps) {
    u32 span = bc_span(frames, v->zoom);
    v->view = bc_moved(v->view, steps, (span >> 4) ? span >> 4 : 1u, 0, frames - span);
}

// A coarse step is four columns of what is shown, a fine one a 32nd of that: both follow the zoom, down to one frame.
static inline u32 bc_by(const BcView* v, u32 frames, int fine) {
    u32 by = bc_div(bc_span(frames, v->zoom), BC_COLUMNS / 4);
    if (fine) by >>= 5;
    return by ? by : 1u;
}

static inline void bc_marker(BcView* v, BcSample* s, u32 marker, int steps, int fine) {
    u32 frames = s->frames, span = bc_span(frames, v->zoom), by = bc_by(v, frames, fine);
    u32 at;
    if (marker == 0) s->start = at = bc_moved(s->start, steps, by, 0, s->end - (u32)BC_LEAST_FRAMES);
    else s->end = at = bc_moved(s->end, steps, by, s->start + (u32)BC_LEAST_FRAMES, frames);
    v->marker = marker;
    if (at < v->view || at > v->view + span) bc_look(v, frames, at);
}

static inline void bc_whole(BcSample* s) {                // the full recording again; each store alone leaves a good region
    s->start = 0;
    s->end = s->frames;
}

static inline int bc_column(const BcView* v, u32 frames, u32 at) {   // where a frame stands, -1 outside the view
    u32 span = bc_span(frames, v->zoom);
    if (at < v->view || at > v->view + span) return -1;
    u32 x = bc_div((at - v->view) << 8, bc_div(span << 8, BC_COLUMNS));
    return (int)(x >= (u32)BC_COLUMNS ? (u32)BC_COLUMNS - 1u : x);
}

#endif
