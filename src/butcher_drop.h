// BUTCHER: what was lifted from the tape, dropped into BUTCHER. The unit can only drop into a sampler's own buffer, so
// the drum sound BUTCHER rides lends its: the kit's sound there changes places with the end of the buffer the import
// will fill, the unit drops, the clip is copied over, and the kit's sound goes back. A drop the unit refuses changes
// nothing. 20 seconds of stereo is the most a drum sound's buffer holds; 40 of BUTCHER's 60 stand between the clip and
// the kit. As plain arithmetic, for the display thread, which moves everything; the key thread only asks the unit.
#ifndef BUTCHER_DROP_H
#define BUTCHER_DROP_H

#include "butcher_truncate.h"

enum { BC_KIT_WORDS = 882000,                             // the drum sampler's buffer: 20 s of left/right pairs
       BC_KIT_AT = BC_MOST_FRAMES - BC_KIT_WORDS,
       BC_DROP_MOST = (BC_KIT_AT / BC_FRAMES) * BC_FRAMES,   // what fits before the kit's place
       BC_DROP_WORDS = 131072,                            // moved a frame: a quarter of a second in all
       BC_DROP_WAIT = 900 };                              // frames the unit is given to answer
// Room is made; there is room, for as long as `open` says the drop may still come; the unit drops; the clip is copied;
// the kit's sound goes back; all goes back.
enum { BC_DROP_NONE = 0, BC_DROP_ROOM = 1, BC_DROP_READY = 2, BC_DROP_WAITS = 3, BC_DROP_COPIES = 4, BC_DROP_RETURNS = 5, BC_DROP_UNDOES = 6 };

struct BcDrop {
    bc_word* kit;                                         // the drum sound's buffer, and whether it is stereo: the display's
    u32 stereo, capacity, place;
    volatile u32 job, held;                               // held: DROP is down
    u32 target, at, frames, put, waited, ticket, cut;
    volatile u32 mark;                                    // the unit has to keep the kit's buffer again: at the next key
    u32 head[BC_LEAST_FRAMES];                            // a clip too short to keep wrote over these words of the last take
    volatile int error;                                   // why there was no drop, for the page: OP1F_*, or 0
};

static inline void bc_exchange(bc_word* a, bc_word* b, u32 from, u32 to) { for (u32 k = from; k < to; ++k) { u32 w = a[k]; a[k] = b[k]; b[k] = w; } }

static inline int bc_drop_ready(const BcDrop* d, const BcRecorder* r) {
    return d->job == (u32)BC_DROP_NONE && d->kit && r->state == (u32)BC_IDLE && r->ask == r->taken && !r->loading && r->s[r->current == (u32)BC_NONE ? 0 : 1].pcm;
}

// On the key's own thread: DROP is down, the display begins to make room; then, once there is room, what the base said.
static inline void bc_drop_begin(BcDrop* d, BcRecorder* r) {
    r->loading = 1;                                       // nothing is recorded, swapped or read meanwhile
    d->target = r->current == (u32)BC_NONE ? 0u : r->current ^ 1u;
    d->at = 0;
    d->job = BC_DROP_ROOM;
}
static inline void bc_drop_asked(BcDrop* d, int answer) {
    d->waited = d->at = d->cut = 0;
    d->ticket = answer > 0 ? (u32)answer : 0u;
    d->error = answer > 0 ? 0 : answer ? answer : (int)OP1F_FAILED;
    d->job = answer > 0 ? BC_DROP_WAITS : BC_DROP_UNDOES;
}

// A frame's work. `done`, `answer`: the base's word on the ticket; `dropped`: what it says lies in the drum sound now,
// which changes when another sound is loaded there: that one is left alone. Answers 1 when the import is there, -1 when
// there is none.
static inline int bc_drop_step(BcDrop* d, BcRecorder* r, u32 open, u32 done, int answer, u32 dropped) {
    if (d->job == (u32)BC_DROP_NONE) return 0;
    BcSample* s = &r->s[d->target];
    bc_word* kept = (bc_word*)s->pcm + BC_KIT_AT;
    u32 to = d->at + (u32)BC_DROP_WORDS;
    if (d->job == (u32)BC_DROP_ROOM) {
        if (!d->at) for (u32 k = 0; k < (u32)BC_LEAST_FRAMES; ++k) d->head[k] = kept[k];
        if (to > (u32)BC_KIT_WORDS) to = BC_KIT_WORDS;
        bc_exchange(kept, d->kit, d->at, to);
        d->at = to;
        if (to == (u32)BC_KIT_WORDS) { d->at = 0; d->job = BC_DROP_READY; }
        return 0;
    }
    if (d->job == (u32)BC_DROP_READY) { if (!open) d->job = BC_DROP_UNDOES; return 0; }
    if (d->job == (u32)BC_DROP_WAITS) {
        if (done != d->ticket && ++d->waited < (u32)BC_DROP_WAIT) return 0;
        if (done != d->ticket || answer < BC_LEAST_FRAMES) { d->error = OP1F_FAILED; d->job = BC_DROP_UNDOES; return 0; }
        d->frames = d->put = (u32)answer;
        d->cut = (u32)answer >= d->capacity || (u32)answer > (u32)BC_DROP_MOST;   // the unit stops where the sound's room ends
        if (d->frames > (u32)BC_DROP_MOST) d->frames = BC_DROP_MOST;
        s->frames = 0;                                    // now the take that was here makes room
        r->numbers = r->numbers + 1u;
        s->number = r->numbers;
        s->blocks = s->peak = s->silent = s->full = s->pre = 0;
        d->job = BC_DROP_COPIES;
        return 0;
    }
    if (d->job == (u32)BC_DROP_COPIES) {
        if (dropped != d->put) { s->blocks = 0; d->error = OP1F_FAILED; d->job = BC_DROP_NONE; r->loading = 0; return -1; }
        u32 whole = (d->frames + (u32)BC_FRAMES - 1u) & ~(u32)(BC_FRAMES - 1);
        if (to > whole) to = whole;
        bc_word* out = (bc_word*)s->pcm;
        const short* mono = (const short*)d->kit;
        for (u32 k = d->at; k < to; ++k) out[k] = k >= d->frames ? 0u : d->stereo ? d->kit[k] : ((u32)mono[k] & 0xffffu) * 0x10001u;
        bc_peaks_of(s, d->at >> 6, to >> 6);
        s->blocks = to >> 6;
        d->at = to;
        if (to == whole) { d->at = 0; d->job = BC_DROP_RETURNS; }
        return 0;
    }
    if (to > (u32)BC_KIT_WORDS) to = BC_KIT_WORDS;
    int good = d->job == (u32)BC_DROP_RETURNS, other = good && dropped != d->put;
    if (!good) bc_exchange(kept, d->kit, d->at, to);
    else if (other) to = BC_KIT_WORDS;
    else for (u32 k = d->at; k < to; ++k) d->kit[k] = kept[k];
    d->at = to;
    if (to < (u32)BC_KIT_WORDS) return 0;
    if (!good) for (u32 k = 0; k < (u32)BC_LEAST_FRAMES; ++k) kept[k] = d->head[k];
    d->mark = !other;
    if (good) {
        s->start = 0;
        s->end = d->frames;
        bc_plain(&s->sheet);
        s->frames = s->blocks * (u32)BC_FRAMES;
        r->current = d->target;
    }
    d->job = BC_DROP_NONE;
    r->loading = 0;
    return good ? 1 : -1;
}

#endif
