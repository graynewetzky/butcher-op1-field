// BUTCHER: the recorder and what a sample is, as plain arithmetic. No firmware address, no call of the base: the host test
// runs this file on a computer as it is.
//
// A sample is one buffer of 16-bit left/right pairs at 44,100 Hz. The recorder writes it once, 64 frames (one audio
// block) at a time, and nothing changes it afterwards. What is played of it, its region, stands beside it in words of
// its own: trimming moves `start` and `end`, chopping fills the sheet, and neither touches the sound.
//
// There are two buffers. A recording goes into the one that is not `current`, so the current sample stays whole, and
// playable, until the new one is complete, and it stays in its buffer after that. Without the second buffer the
// recorder still works, and the sample before is given up when the new recording begins.
//
// Threads. The recorder (a sound stage) and the voices (a drum engine's render) run on the audio thread one after the
// other and need no lock. The key thread only writes `ask`. The display thread writes the settings and the current
// sample's region, and reads the rest, a word at a time.
#ifndef BUTCHER_CORE_H
#define BUTCHER_CORE_H

typedef unsigned int u32;
typedef u32 __attribute__((may_alias)) bc_word;

enum { BC_FRAMES = 64,                                    // one audio block
       BC_BLOCKS = 41343,                                 // 60 s: 2,645,952 frames
       BC_GROUP = 16,                                     // blocks one coarse peak covers
       BC_MOST_FRAMES = BC_BLOCKS * BC_FRAMES,
       BC_PCM_BYTES = BC_MOST_FRAMES * 4 + 4,             // and one frame nothing plays, for the voice's look ahead
       BC_PEAK_BYTES = (BC_BLOCKS + 1) * 2,
       BC_COARSE_BYTES = (BC_BLOCKS / BC_GROUP + 1) * 2,
       BC_MEMORY = BC_PCM_BYTES + BC_PEAK_BYTES + BC_COARSE_BYTES };
enum { BC_LEAST_FRAMES = 441,                             // 10 ms: the shortest region, and the shortest sample kept
       BC_PRE_MOST = 345,                                 // 500 ms of pre-roll
       BC_HOLD = 172,                                     // 250 ms after arming: the click of the knob itself is not a start
       BC_OVER = 3,                                       // frames of a block over the threshold: a lone tick is not a start
       BC_HUSH = 8 };                                     // blocks in which what sounded before has ended: a performance starts with a key after them
enum { BC_IDLE = 0, BC_ARMED = 1, BC_RECORDING = 2, BC_SETTLING = 3 };
enum { BC_ASK_NONE = 0, BC_ASK_RECORD = 1, BC_ASK_ARM = 2, BC_ASK_STOP = 3, BC_ASK_CANCEL = 4, BC_ASK_SWAP = 5, BC_ASK_PERFORM = 6 };
enum { BC_KEPT = 1, BC_CANCELLED = 2, BC_SHORT = 3, BC_DISARMED = 4 };
enum { BC_NONE = 2 };                                     // `current` while there is no sample

enum { BC_CHOPS = 24 };
enum { BC_GATED = 0, BC_ONE_SHOT = 1 };
enum { BC_FILTER_OFF = 0, BC_FILTER_LOW = 1, BC_FILTER_HIGH = 2, BC_FILTER_BAND = 3 };

// A chop: a region of the sample and how it plays. 32 bytes, as they stand in a file.
struct BcChop {
    u32 start, end;                                       // in frames
    signed char semis, cents, level, pan;                 // -24 to 24; -50 to 50; dB -48 to 12; -50 (left) to 50
    unsigned char attack, release, mode, choke;           // places in BC_MS; BC_GATED or BC_ONE_SHOT; 0 none, 1 to 4
    unsigned char filter, cutoff, reso, reverse;          // BC_FILTER_*; places in the filters' table
    u32 spare[3];
};

// The chops of a sample. With `count` 0 every key plays the sample's region, with the settings of the first chop.
struct BcSheet { u32 count, selected; BcChop c[BC_CHOPS]; };

struct BcSample {
    short* volatile pcm;                                  // 0 until the memory was handed over
    volatile u32 number;                                  // counts recordings: a voice of another number ends
    volatile u32 blocks, frames;                          // written so far; 0 frames until it is complete
    volatile u32 peak, silent, full, pre;                 // its peak, blocks of digital silence, stopped at the end, blocks of pre-roll
    volatile u32 start, end;                              // the region, in frames
    BcSheet sheet;
};

struct BcRecorder {
    volatile u32 ask, taken;                              // the key thread's: count << 3 | BC_ASK_*; the last one carried out
    volatile u32 state, target, current, numbers;
    volatile u32 threshold, pre, page_up, loading;       // the display's: a 16-bit peak; blocks of pre-roll; BUTCHER's page is shown; files fill a buffer
    volatile u32 meter;                                   // the loudest since the display set it to 0: 0 to 32767
    volatile u32 inner, heeds;                            // this recording is of BUTCHER's own voices, not of the input; the display's: somebody looks at the meter
    volatile u32 ends, outcome;                           // counts recordings ended; how the last one did
    u32 armed, ring, ring_at, oldest, have, copied;       // blocks heard since armed; the ring's size and place; what is to be copied
    BcSample s[2];
};

static inline unsigned short* bc_peaks(const BcSample* s) { return (unsigned short*)((char*)s->pcm + BC_PCM_BYTES); }
static inline unsigned short* bc_coarse(const BcSample* s) { return (unsigned short*)((char*)s->pcm + BC_PCM_BYTES + BC_PEAK_BYTES); }
static inline int bc_low(int a, int b) { return a < b ? a : b; }
static inline int bc_high(int a, int b) { return a > b ? a : b; }

static inline int bc_16(int x) {                          // Q1.31 to 16 bits, rounded, held at full scale
    return x > 0x7fff7fff ? 32767 : (x + 0x8000) >> 16;
}

// One block measured, and written to `to` when there is one: its peak, and how many frames reach the threshold.
template <int WRITES> static inline int bc_scan(const int* left, const int* right, u32 apart, short* to, int threshold, u32* over) {
    int most = 0;
    u32 n = 0;
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        int l = bc_16(*left), r = bc_16(*right);
        left += apart;
        right += apart;
        if (WRITES) { to[0] = (short)l; to[1] = (short)r; to += 2; }
        l = bc_high(l, ~l);
        r = bc_high(r, ~r);
        l = bc_high(l, r);
        most = bc_high(most, l);
        n += l >= threshold;
    }
    *over = n;
    return most;
}

static inline void bc_plain(BcSheet* h) {                 // no chops, and every setting as a new sample has it
    h->count = h->selected = 0;
    for (u32 k = 0; k < (u32)BC_CHOPS; ++k) {
        BcChop* c = &h->c[k];
        for (u32 n = 0; n < sizeof(BcChop) / 4u; ++n) ((bc_word*)c)[n] = 0;
        c->cutoff = 63;
    }
}

static inline void bc_end(BcRecorder* r, u32 outcome) {
    BcSample* t = &r->s[r->target];
    if (outcome == (u32)BC_KEPT) {
        u32 frames = t->blocks * (u32)BC_FRAMES;
        t->start = 0;
        t->end = frames;
        bc_plain(&t->sheet);
        t->frames = frames;
        r->current = r->target;
    }                                                     // else its frames stay 0: it is no sample
    r->outcome = outcome;
    r->ends = r->ends + 1u;
    r->state = BC_IDLE;
}

static inline void bc_begin(BcRecorder* r, u32 state, u32 inner = 0) {
    u32 target = r->current == (u32)BC_NONE ? 0u : r->s[1].pcm ? r->current ^ 1u : 0u;
    if (target == r->current) r->current = BC_NONE;       // one buffer only: the sample before is given up now
    BcSample* t = &r->s[target];
    r->numbers = r->numbers + 1u;
    t->frames = 0;                                        // these two first: no voice plays on in what is written over
    t->number = r->numbers;
    t->blocks = t->peak = t->silent = t->full = t->pre = 0;
    r->target = target;
    r->inner = inner;
    u32 pre = inner ? 0u : r->pre;
    r->ring = (pre > (u32)BC_PRE_MOST ? (u32)BC_PRE_MOST : pre) + 1u;
    r->armed = r->ring_at = r->oldest = r->have = r->copied = 0;
    r->state = state;
}

// The pre-roll is kept in the last blocks of the buffer the recording will fill, a ring of the pre-roll's length and
// the block that started it. From the start on the recording goes on behind the place the ring's blocks belong, and
// they are moved there two at a time.
static inline void bc_start(BcRecorder* r) {
    BcSample* t = &r->s[r->target];
    u32 have = r->armed < r->ring ? r->armed : r->ring;
    r->have = have;
    r->copied = 0;
    r->oldest = have < r->ring ? 0u : r->ring_at;
    t->blocks = have;
    t->pre = have ? have - 1u : 0u;
    r->state = BC_RECORDING;
}

static inline void bc_settle(BcRecorder* r) {
    BcSample* t = &r->s[r->target];
    unsigned short* peaks = bc_peaks(t);
    for (u32 n = 0; n < 2u && r->copied < r->have; ++n) {
        u32 to = r->copied, from = r->oldest + to;
        if (from >= r->ring) from -= r->ring;
        from += (u32)BC_BLOCKS - r->ring;
        const bc_word* a = (const bc_word*)t->pcm + from * BC_FRAMES;
        bc_word* b = (bc_word*)t->pcm + to * BC_FRAMES;
        for (u32 k = 0; k < (u32)BC_FRAMES; ++k) *b++ = *a++;
        u32 peak = peaks[from];
        peaks[to] = (unsigned short)peak;
        if (peak > t->peak) t->peak = peak;
        if (peak == 0) t->silent = t->silent + 1u;
        r->copied = to + 1u;
    }
}

static inline void bc_commands(BcRecorder* r) {
    u32 ask = r->ask;
    if (ask == r->taken) return;
    r->taken = ask;
    if (r->loading) return;                               // the display fills a buffer from files: nothing begins
    u32 kind = ask & 7u, state = r->state;
    if (kind == (u32)BC_ASK_RECORD) {
        if (state == (u32)BC_IDLE) bc_begin(r, BC_RECORDING);
        else if (state == (u32)BC_ARMED) bc_start(r);     // armed, and not waited for
    } else if (kind == (u32)BC_ASK_ARM) {
        if (state == (u32)BC_IDLE) bc_begin(r, BC_ARMED);
    } else if (kind == (u32)BC_ASK_PERFORM) {             // what the keys play of the current sample, into the other buffer
        if (state == (u32)BC_IDLE && r->current < 2u && r->s[1].pcm) bc_begin(r, BC_ARMED, 1);
    } else if (kind == (u32)BC_ASK_STOP) {
        if (state == (u32)BC_RECORDING) r->state = BC_SETTLING;
        else if (state == (u32)BC_ARMED) bc_end(r, BC_CANCELLED);
    } else if (kind == (u32)BC_ASK_CANCEL) {
        if (state != (u32)BC_IDLE) bc_end(r, BC_CANCELLED);
    } else if (kind == (u32)BC_ASK_SWAP) {
        u32 c = r->current;
        if (state == (u32)BC_IDLE && c < 2u && r->s[c ^ 1u].frames) r->current = c ^ 1u;
    }
}

// One audio block: `left` and `right` are the input's samples, `apart` words from one to the next (2: one interleaved
// buffer, 1: two buffers).
static inline void bc_tap(BcRecorder* r, const int* left, const int* right, u32 apart) {
    bc_commands(r);
    if (r->state == (u32)BC_ARMED && !r->page_up) bc_end(r, BC_DISARMED);   // never armed where nobody sees it
    u32 state = r->state, over;
    BcSample* t = &r->s[r->target];
    int threshold = (int)r->threshold, most;
    if (state == (u32)BC_ARMED) {
        u32 at = (u32)BC_BLOCKS - r->ring + r->ring_at;
        most = bc_scan<1>(left, right, apart, t->pcm + at * (2u * BC_FRAMES), threshold, &over);
        bc_peaks(t)[at] = (unsigned short)most;
        r->ring_at = r->ring_at + 1u == r->ring ? 0u : r->ring_at + 1u;
        r->armed = r->armed + 1u;
        if (r->inner ? most > 0 && r->armed > (u32)BC_HUSH : over >= (u32)BC_OVER && r->armed > (u32)BC_HOLD) bc_start(r);
    } else if (state == (u32)BC_RECORDING) {
        u32 block = t->blocks;
        most = bc_scan<1>(left, right, apart, t->pcm + block * (2u * BC_FRAMES), threshold, &over);
        bc_peaks(t)[block] = (unsigned short)most;
        if ((u32)most > t->peak) t->peak = (u32)most;
        if (most == 0) t->silent = t->silent + 1u;
        t->blocks = ++block;
        bc_settle(r);
        if (block == (u32)BC_BLOCKS) { t->full = 1; bc_end(r, BC_KEPT); }   // the pre-roll was moved long before
    } else if (state == (u32)BC_IDLE && !r->heeds) return;   // nothing to write, nobody who looks: most of the day
    else {
        most = bc_scan<0>(left, right, apart, 0, threshold, &over);
        if (state == (u32)BC_SETTLING) {
            bc_settle(r);
            if (r->copied == r->have) bc_end(r, t->blocks * (u32)BC_FRAMES < (u32)BC_LEAST_FRAMES ? (u32)BC_SHORT : (u32)BC_KEPT);
        }
    }
    if ((u32)most > r->meter) r->meter = (u32)most;
}

#endif
