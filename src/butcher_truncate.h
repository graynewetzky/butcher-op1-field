// BUTCHER: truncating, as plain arithmetic for the display thread. What the trim markers hold is copied, sample for
// sample, into the other buffer and becomes a recording of its own; the full one stays where it is, whole, as the last
// take. So nothing is written over that cannot be had back, in memory or on the disk.
#ifndef BUTCHER_TRUNCATE_H
#define BUTCHER_TRUNCATE_H

#include "butcher_store.h"

enum { BC_TRUNCATE_BLOCKS = 512 };                        // copied a frame: 128 KB

struct BcTruncate { u32 on, from, at, start, length, blocks; };   // from: the buffer

static inline u32 bc_is_whole(const BcSample* s) { return s->start == 0 && s->frames - s->end < (u32)BC_FRAMES; }   // a truncated one may end in a block's rest

// The chops in the new recording's time. A chop outside is gone, one that is cut keeps what is inside, one with less
// than 10 ms left is gone; the rest move up on the keys in their order, each with its settings. A single chop left is
// the sample itself, with that chop's settings.
static inline void bc_rebase(BcSheet* to, const BcSheet* h, u32 start, u32 end, u32* from, u32* until) {
    u32 n = 0;
    bc_plain(to);
    *from = 0;
    *until = end - start;
    for (u32 k = 0; k < h->count; ++k) {
        u32 a = h->c[k].start < start ? start : h->c[k].start, b = h->c[k].end > end ? end : h->c[k].end;
        if (b < a + (u32)BC_LEAST_FRAMES) continue;
        to->c[n] = h->c[k];
        to->c[n].start = a - start;
        to->c[n].end = b - start;
        if (k == h->selected) to->selected = n;
        ++n;
    }
    if (n > 1u) { for (u32 k = n; k < (u32)BC_CHOPS; ++k) to->c[k].mode = BC_ONE_SHOT; to->count = n; return; }
    if (n == 1u) { *from = to->c[0].start; *until = to->c[0].end; }
    else to->c[0] = h->c[0];
    to->selected = 0;
}

// The buffer that is not the current sample's, emptied for a new recording made from that one; 0 when it may not be had.
static inline BcSample* bc_take_other(BcRecorder* r) {
    u32 c = r->current;
    if (c > 1u || r->state != (u32)BC_IDLE || r->ask != r->taken || r->loading || !r->s[c ^ 1u].pcm) return 0;
    r->loading = 1;                                       // nothing is recorded, swapped or loaded meanwhile
    BcSample* o = &r->s[c ^ 1u];
    o->frames = 0;                                        // first: no voice plays on in what is written over
    r->numbers = r->numbers + 1u;
    o->number = r->numbers;
    o->blocks = o->peak = o->silent = o->full = o->pre = 0;
    return o;
}

static inline int bc_truncate_begin(BcTruncate* t, BcRecorder* r) {
    u32 c = r->current;
    if (t->on || c > 1u || bc_is_whole(&r->s[c])) return 0;
    const BcSample *s = &r->s[c], *o = bc_take_other(r);
    if (!o) return 0;
    t->from = c;
    t->at = 0;
    t->start = s->start;
    t->length = s->end - s->start;
    t->blocks = (t->length + (u32)BC_FRAMES - 1u) >> 6;
    t->on = 1;
    return 1;
}

static inline int bc_truncate_step(BcTruncate* t, BcRecorder* r) {   // 1 when it is done
    if (!t->on) return 0;
    const BcSample* s = &r->s[t->from];
    BcSample* o = &r->s[t->from ^ 1u];
    u32 to = t->at + (u32)BC_TRUNCATE_BLOCKS;
    if (to > t->blocks) to = t->blocks;
    const bc_word* a = (const bc_word*)s->pcm + t->start + t->at * (u32)BC_FRAMES;
    bc_word* b = (bc_word*)o->pcm + t->at * (u32)BC_FRAMES;
    u32 n = to * (u32)BC_FRAMES, f = t->at * (u32)BC_FRAMES;
    for (; f < n && f < t->length; ++f) *b++ = *a++;
    for (; f < n; ++f) *b++ = 0;                          // the last block's rest
    bc_peaks_of(o, t->at, to);
    t->at = to;
    o->blocks = to;
    if (to < t->blocks) return 0;
    u32 from, until;
    bc_rebase(&o->sheet, &s->sheet, t->start, t->start + t->length, &from, &until);
    o->start = from;
    o->end = until;
    o->frames = t->blocks * (u32)BC_FRAMES;
    r->current = t->from ^ 1u;
    r->loading = 0;
    t->on = 0;
    return 1;
}

#endif
