// BUTCHER: the voices, as plain arithmetic for the audio thread. Nothing here waits, allocates or divides.
//
// A voice renders 64 frames at 44,100 Hz in passes over a scratch block: the sound at its pitch and direction, the
// filter, then envelope, level and pan, put out as 128 frames at 88,200 Hz. It takes its region and key when the note
// begins; the chop's level, pan, pitch and filter are read every block, so turning them is heard at once.
#ifndef BUTCHER_VOICE_H
#define BUTCHER_VOICE_H

#include "butcher_color.h"
#include "butcher_tables.h"

enum { BC_SINCE = 4 };                                    // pack 3 wrote 0: its chops were gated, and nobody had chosen that
enum { BC_VOICES = 8, BC_ROOT = 7,                        // the key that plays a chop at its own pitch when played chromatically: the first C
       BC_MARKS = 32 };
enum { BC_LAZY_OFF = 0, BC_LAZY_ARMED = 1, BC_LAZY_RUNS = 2, BC_LAZY_DONE = 3 };

// How the keys play: the display's, kept in the files. `octave` -2 to 2, `master` in dB.
struct BcPlay { u32 chromatic, mono, velocity; int octave, master; u32 since, chosen, spare; };   // `since`: BC_SINCE of the pack that kept it; `chosen`: the owner set mono or poly

struct BcVoice {
    u32 sounding, sample, number, chop, key, choke, start, end;
    int at, part, way, gain;                              // the frame, 16 bits behind it; 1 or -1; the velocity's
    u32 ending, one_shot, plain, hushed, trial;                          // 1: let go, 2: cut; trial: a key of the trim page, 2: of the color page; plain: the sample itself, for chopping by ear
    int env, extra;                                       // the envelope, full at 2^30; semitones of the key
    int last[2], out[2], tail[2], low[4];                 // the frame before; the last put out; what a cut note leaves; the filter's
};

struct BcEngine {
    BcVoice v[BC_VOICES];
    volatile u32 hits, hit_key, lazy, lazy_voice, marks;  // keys struck and the last; chopping by ear; marks made
    volatile u32 mark[BC_MARKS];
    volatile u32 trials, trial_key, trial_at, trying;     // the trim page's keys: struck, the last, where it began; the display's: that page is up, or 2: the color page
    const BcColorSet* volatile set;                       // the display's: the colour the color page's key is heard through, or 0
    BcColor color;
    u32 wet;                                              // how much of it, 0 to 64: it comes and goes in a block
    volatile u32 taps;                                    // the recorder takes what the voices play
    int bus[2 * BC_FRAMES];                               // their sum in this block, at 44,100; 0 while nobody takes it
    volatile u32 misses, miss_key, hush;                  // keys struck that have no chop; the display's: counted up, every note ends
    u32 struck;                                           // the voice struck last
};

static int bc_left[BC_FRAMES], bc_right[BC_FRAMES], bc_shape[BC_FRAMES];   // the scratch block: one voice renders at a time

static inline int bc_held(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline int bc_speed(int semis, int cents) {        // 16 bits behind the point
    semis = bc_held(semis, BC_SEMI_LOW, BC_SEMI_HIGH);
    return (bc_mul(BC_SEMIS[semis - BC_SEMI_LOW] << 5, BC_CENTS[bc_held(cents, -50, 50) + 50]) + 128) >> 8;
}

static const BcChop BC_PLAIN = {0, 0, 0, 0, 0, 0, 0, 0, BC_ONE_SHOT, 0, 0, 63, 0, 0, {0, 0, 0}};

static inline void bc_off(BcVoice* v) {                   // ends at once; what it sounded last fades in the next block
    if (v->sounding) { v->tail[0] = v->out[0]; v->tail[1] = v->out[1]; }
    v->sounding = 0;
}

static inline void bc_begin_voice(BcVoice* v, const BcRecorder* r, u32 start, u32 end, const BcChop* c) {
    u32 k = r->current;
    v->sample = k;
    v->number = r->s[k].number;
    v->start = start;
    v->end = end;
    v->way = c->reverse ? -1 : 1;
    v->at = (int)(c->reverse ? end - 1u : start);
    v->part = 0;
    v->one_shot = c->mode == BC_ONE_SHOT;
    v->choke = c->choke;
    v->ending = v->plain = v->trial = 0;
    v->env = v->extra = 0;
    v->gain = 32768;
    for (u32 n = 0; n < 4u; ++n) v->low[n] = 0;
    v->last[0] = v->last[1] = v->out[0] = v->out[1] = 0;
    v->sounding = 1;
}

static inline void bc_note(BcEngine* e, const BcRecorder* r, const BcPlay* p, u32 n, u32 key, int velocity) {
    BcVoice* v = &e->v[n];
    bc_off(v);
    u32 k = r->current;
    if (k > 1u) return;
    const BcSample* s = &r->s[k];
    const BcSheet* h = &s->sheet;
    u32 frames = s->frames, count = h->count, chop = !count ? 0u : p->chromatic ? h->selected : key;
    if (chop >= (u32)BC_CHOPS || (count && chop >= count)) { e->miss_key = key; e->misses = e->misses + 1u; return; }
    const BcChop* c = &h->c[chop];
    u32 start = count ? c->start : s->start, end = count ? c->end : s->end;
    if (end > frames) end = frames;
    if (start >= end || end - start < (u32)BC_LEAST_FRAMES) return;
    for (u32 j = 0; j < (u32)BC_VOICES; ++j) {            // chokes: the group, every voice in mono, the same key struck again
        BcVoice* o = &e->v[j];
        if (o->sounding && (p->mono || o->key == key || (c->choke && o->choke == c->choke))) o->ending = 2;
    }
    bc_begin_voice(v, r, start, end, c);
    v->chop = chop;
    v->key = key;
    v->hushed = e->hush;
    if (p->chromatic) v->extra = (int)key - BC_ROOT + 12 * p->octave;
    if (p->velocity) v->gain = bc_held((velocity >> 24) * 258, 258, 32768);
    e->struck = n;
    e->hit_key = key;
    e->hits = e->hits + 1u;
}

// The trim page's keys, to hear the trimmed part quickly: twenty from its start on, a twentieth of it apart, then the
// last four seconds, two, one and a half before its end. Nothing that is kept changes by it, nor the chosen chop.
enum { BC_TRIAL_STEPS = 20 };
static const u32 BC_LAST[4] = {176400, 88200, 44100, 22050};
#define BC_PART(k) ((int)((k) * 0x7fffffffLL / BC_TRIAL_STEPS))
static const int BC_PARTS[BC_TRIAL_STEPS] = {BC_PART(0), BC_PART(1), BC_PART(2), BC_PART(3), BC_PART(4), BC_PART(5), BC_PART(6), BC_PART(7), BC_PART(8), BC_PART(9),
                                             BC_PART(10), BC_PART(11), BC_PART(12), BC_PART(13), BC_PART(14), BC_PART(15), BC_PART(16), BC_PART(17), BC_PART(18), BC_PART(19)};
static inline u32 bc_trial_at(u32 start, u32 end, u32 key) {
    u32 size = end - start;
    if (key < (u32)BC_TRIAL_STEPS) {
        u32 at = (u32)bc_mul((int)size, BC_PARTS[key]);
        return start + (at + (u32)BC_LEAST_FRAMES > size ? size - (u32)BC_LEAST_FRAMES : at);
    }
    u32 back = BC_LAST[(key - (u32)BC_TRIAL_STEPS) & 3u];
    return back >= size ? start : end - back;
}

static inline void bc_trial(BcEngine* e, const BcRecorder* r, u32 n, u32 key) {
    BcVoice* v = &e->v[n];
    bc_off(v);
    u32 k = r->current;
    if (k > 1u || key > 23u) return;
    const BcSample* s = &r->s[k];
    u32 color = e->trying == 2u, start = s->start, end = s->end < s->frames ? s->end : s->frames, at;
    if (color && s->sheet.count) {                        // the color page's keys: the chops as they were cut
        if (key >= s->sheet.count) { e->miss_key = key; e->misses = e->misses + 1u; return; }
        start = s->sheet.c[key].start;
        end = s->sheet.c[key].end < s->frames ? s->sheet.c[key].end : s->frames;
    }
    if (start >= end || end - start < (u32)BC_LEAST_FRAMES) return;
    at = color && s->sheet.count ? start : bc_trial_at(start, end, key);
    for (u32 j = 0; j < (u32)BC_VOICES; ++j) if (e->v[j].sounding) { if (e->v[j].trial == 2u) bc_off(&e->v[j]); else e->v[j].ending = 2; }   // one at a time
    if (color) { bc_color_fresh(&e->color); e->wet = e->set ? 64u : 0u; }
    bc_begin_voice(v, r, at, end, &BC_PLAIN);
    v->trial = color ? 2u : 1u;
    v->key = key;
    v->chop = 0;
    v->hushed = e->hush;
    e->struck = n;
    e->trial_key = key;
    e->trial_at = at;
    e->trials = e->trials + 1u;
}

// The sound of 64 frames into the scratch. Answers how many there were before the region's end; `*near` when its end
// or a fade is inside this block, and bc_shape then holds the fade.
static inline u32 bc_fetch(BcVoice* v, const short* pcm, int speed, u32* near) {
    int at = v->at, part = v->part, way = v->way, rest = way > 0 ? (int)v->end - 1 - at : at - (int)v->start;
    int reach = (speed >> 10) + 66;                       // frames 64 steps cover, and the fade
    if (rest > reach) {
        *near = 0;
        if (speed == 65536 && part == 0) {
            const short* from = pcm + 2 * at;
            int hop = 2 * way;
            for (u32 k = 0; k < (u32)BC_FRAMES; ++k) { bc_left[k] = from[0]; bc_right[k] = from[1]; from += hop; }
            v->at = at + way * BC_FRAMES;
            return BC_FRAMES;
        }
        int step = way > 0 ? speed : -speed;
        for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
            const short* from = pcm + 2 * at;
            int l = from[0], q = from[1], x = part >> 1;
            bc_left[k] = l + (((from[2] - l) * x) >> 15);
            bc_right[k] = q + (((from[3] - q) * x) >> 15);
            part += step;
            at += part >> 16;
            part &= 0xffff;
        }
        v->at = at;
        v->part = part;
        return BC_FRAMES;
    }
    *near = 1;
    int step = way > 0 ? speed : -speed;
    u32 n = 0;
    for (; n < (u32)BC_FRAMES; ++n) {
        rest = way > 0 ? (int)v->end - 1 - at : at - (int)v->start;
        if (rest < 0) break;
        const short* from = pcm + 2 * at;                 // the frame behind the last is the sample's or the spare one
        int l = from[0], q = from[1], x = part >> 1;
        bc_left[n] = l + (((from[2] - l) * x) >> 15);
        bc_right[n] = q + (((from[3] - q) * x) >> 15);
        bc_shape[n] = rest > 63 ? 32767 : rest * 512;
        part += step;
        at += part >> 16;
        part &= 0xffff;
    }
    for (u32 k = n; k < (u32)BC_FRAMES; ++k) bc_left[k] = bc_right[k] = bc_shape[k] = 0;
    v->at = at;
    v->part = part;
    return n;
}

template <int KIND> static inline void bc_filter_as(int* x, int* low, const int* a, int damping) {
    int a1 = a[0], a2 = a[1], a3 = a[2], s1 = low[0], s2 = low[1];
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int in = *x * 1024, v3 = in - s2;                  // 5 bits of room over full scale for the resonance
        int band = bc_mul(a1, s1) + bc_mul(a2, v3), l = s2 + bc_mul(a2, s1) + bc_mul(a3, v3);
        s1 = 2 * band - s1;
        s2 = 2 * l - s2;
        int y = KIND == BC_FILTER_LOW ? l : KIND == BC_FILTER_BAND ? 2 * bc_mul(damping, band) : in - 2 * bc_mul(damping, band) - l;
        *x++ = bc_held((y + 512) >> 10, -32768, 32767);
    }
    low[0] = s1;
    low[1] = s2;
}

static inline void bc_filter(int* x, int* low, u32 kind, const int* a, int damping) {
    if (kind == (u32)BC_FILTER_LOW) bc_filter_as<BC_FILTER_LOW>(x, low, a, damping);
    else if (kind == (u32)BC_FILTER_BAND) bc_filter_as<BC_FILTER_BAND>(x, low, a, damping);
    else bc_filter_as<BC_FILTER_HIGH>(x, low, a, damping);
}

// Without a shift up nothing can pass full scale, and the rails are left out.
template <int SHAPED, int SHIFTS> static inline void bc_put(BcVoice* v, int* out, int gl, int gr, int shift) {
    int most = 0x7fffffff >> shift, least = -most, pl = v->last[0], pr = v->last[1], hl = gl, hr = gr;
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int l = bc_left[k], q = bc_right[k];
        if (SHAPED) { int g = bc_shape[k]; hl = (gl * g) >> 15; hr = (gr * g) >> 15; }
        out[0] = SHIFTS ? (int)((u32)bc_high(bc_low(((pl + l) >> 1) * hl, most), least) << shift) : ((pl + l) >> 1) * hl;
        out[1] = SHIFTS ? (int)((u32)bc_high(bc_low(((pr + q) >> 1) * hr, most), least) << shift) : ((pr + q) >> 1) * hr;
        out[2] = SHIFTS ? (int)((u32)bc_high(bc_low(l * hl, most), least) << shift) : l * hl;
        out[3] = SHIFTS ? (int)((u32)bc_high(bc_low(q * hr, most), least) << shift) : q * hr;
        out += 4;
        pl = l;
        pr = q;
    }
    v->last[0] = pl;
    v->last[1] = pr;
}

// The color page's one voice, through the colour that stands there now.
static inline void bc_tint(BcEngine* e) {
    static int left[BC_FRAMES], right[BC_FRAMES];
    static const BcColorSet* last;
    const BcColorSet* set = e->set;
    u32 wet = e->wet, want = set ? 64u : 0u;
    if (set) last = set;
    if (!(wet | want) || !last) return;
    if (wet != want) for (u32 k = 0; k < (u32)BC_FRAMES; ++k) { left[k] = bc_left[k]; right[k] = bc_right[k]; }
    bc_color(&e->color, last, bc_left, bc_right);
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) { bc_left[k] = bc_held(bc_left[k], -65536, 65535); bc_right[k] = bc_held(bc_right[k], -65536, 65535); }
    if (wet == want) return;
    for (int k = 0; k < BC_FRAMES; ++k) {                 // switched on or off under the key: over this block
        int w = want ? k + 1 : 63 - k;
        bc_left[k] = left[k] + (((bc_left[k] - left[k]) * w) >> 6);
        bc_right[k] = right[k] + (((bc_right[k] - right[k]) * w) >> 6);
    }
    e->wet = want;
}

static inline u32 bc_sound(BcEngine* e, BcVoice* v, const BcRecorder* r, const BcPlay* p, int* out) {
    const BcSample* s = &r->s[v->sample & 1u];
    if (v->sounding && (s->number != v->number || !s->frames)) bc_off(v);   // recorded over, or its file is read in
    if (!v->sounding) {
        for (u32 k = 0; k < 4u * BC_FRAMES; ++k) out[k] = 0;
    } else {
        const BcChop* c = v->plain || v->trial ? &BC_PLAIN : &s->sheet.c[v->chop];
        if (v->trial && !(v->trial == 2u && s->sheet.count)) {   // it ends where the marker stands now
            u32 end = s->end < s->frames ? s->end : s->frames;
            if (end != v->end) { v->end = end; if ((int)end <= v->at) { v->end = (u32)v->at + 1u; v->ending = 2; } }
        }
        u32 near, n = bc_fetch(v, s->pcm, bc_speed(c->semis + v->extra, c->cents), &near);
        if (v->trial == 2u) bc_tint(e);
        if (c->filter) {
            const int* a = &BC_FILTERS[3 * (BC_RESOS * (c->cutoff & 63) + (c->reso & 15))];
            int d = BC_DAMPING[c->reso & 15];
            bc_filter(bc_left, v->low, c->filter, a, d);
            bc_filter(bc_right, v->low + 2, c->filter, a, d);
        }
        u32 word = BC_LEVELS[bc_held(p->master + c->level, BC_LEVEL_LOW, BC_LEVEL_HIGH) - BC_LEVEL_LOW];
        int gain = ((int)(word >> 4) * v->gain) >> 15, pan = bc_held(c->pan, -50, 50);
        int gl = pan > 0 ? (gain * ((50 - pan) * 655)) >> 15 : gain, gr = pan < 0 ? (gain * ((50 + pan) * 655)) >> 15 : gain;
        int env = v->env, full = 1 << 30;
        if (!near && !v->ending && env == full) word & 15u ? bc_put<0, 1>(v, out, gl, gr, (int)(word & 15u)) : bc_put<0, 0>(v, out, gl, gr, 0);
        else {
            int change = v->ending == 2u ? -(full >> 6) : v->ending ? -(BC_STEPS[c->release < BC_TIMES ? c->release : 0] >> (c->release ? 0 : 2)) : BC_STEPS[c->attack < BC_TIMES ? c->attack : 0];
            for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
                env = bc_high(bc_low(env + change, full), 0);
                int g = bc_low(env >> 15, 32767);
                bc_shape[k] = near ? bc_low(g, bc_shape[k]) : g;
            }
            v->env = env;
            word & 15u ? bc_put<1, 1>(v, out, gl, gr, (int)(word & 15u)) : bc_put<1, 0>(v, out, gl, gr, 0);
        }
        v->out[0] = out[4 * BC_FRAMES - 2];
        v->out[1] = out[4 * BC_FRAMES - 1];
        if (n < (u32)BC_FRAMES || (near && (v->way > 0 ? v->at >= (int)v->end : v->at < (int)v->start)) || (v->ending && env == 0)) v->sounding = 0;
    }
    if (v->tail[0] | v->tail[1]) {                        // the note this voice was taken from, over 64 frames
        int tl = v->tail[0] >> 6, tr = v->tail[1] >> 6, l = tl * 63, q = tr * 63;
        for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
            out[0] = bc_add(out[0], l); out[1] = bc_add(out[1], q); out[2] = bc_add(out[2], l); out[3] = bc_add(out[3], q);
            out += 4;
            l -= tl;
            q -= tr;
        }
        v->tail[0] = v->tail[1] = 0;
    }
    return v->sounding;
}

// One voice's block and what the unit says of it. While chopping by ear is armed the first key starts the sample's
// region, which then plays on whatever happens to its key; every key after that only leaves a mark where it plays.
static inline u32 bc_voice(BcEngine* e, const BcRecorder* r, const BcPlay* p, u32 n, u32 key, int velocity, u32 begins, u32 ends, u32 cut, u32 fresh, int* out) {
    BcVoice* v = &e->v[n & 7u];
    n &= 7u;
    if (fresh) bc_off(v);
    u32 lazy = e->lazy, mine = lazy == (u32)BC_LAZY_RUNS && e->lazy_voice == n;
    if (begins) {
        if (lazy == (u32)BC_LAZY_ARMED && r->current < 2u) {
            const BcSample* s = &r->s[r->current];
            for (u32 j = 0; j < (u32)BC_VOICES; ++j) if (e->v[j].sounding) e->v[j].ending = 2;
            bc_off(v);
            bc_begin_voice(v, r, s->start, s->end, &BC_PLAIN);
            v->plain = 1;
            v->key = 99;
            e->marks = 0;
            e->lazy_voice = e->struck = n;
            e->lazy = BC_LAZY_RUNS;
            mine = 1;
        } else if (lazy == (u32)BC_LAZY_RUNS) {
            u32 m = e->marks;
            if (m < (u32)BC_MARKS) { e->mark[m] = (u32)e->v[e->lazy_voice].at; e->marks = m + 1u; }
            if (!mine) bc_off(v);
        } else if (lazy == (u32)BC_LAZY_OFF) { if (e->trying) bc_trial(e, r, n, key); else bc_note(e, r, p, n, key, velocity); }
    }
    if (!mine) {
        if (ends && !v->one_shot && !v->ending) v->ending = 1;
        if (cut && !begins) v->ending = 2;
        if (v->plain && v->sounding) v->ending = 2;       // chopping by ear was left
        else if (v->sounding && v->hushed != e->hush) v->ending = 2;
    }
    u32 sounds = bc_sound(e, v, r, p, out);
    if (e->taps) {                                        // every second frame of the output is one of the sample's own rate
        int* bus = e->bus;
        for (u32 k = 0; k < (u32)BC_FRAMES; ++k) { bus[2u * k] = bc_add(bus[2u * k], out[4u * k + 2u]); bus[2u * k + 1u] = bc_add(bus[2u * k + 1u], out[4u * k + 3u]); }
    }
    if (mine && !sounds) e->lazy = BC_LAZY_DONE;
    return sounds;
}

#endif
