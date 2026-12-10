// BUTCHER: what makes a new recording out of the one that is there, as plain arithmetic for the display thread: a
// colour written into it, or its trimmed part brought up to a peak. As with truncating, the other buffer takes the new
// one and the source stays whole as the last take. The markers, the chops and their settings go along as they are:
// nothing moves in time. A resampled performance is brought to its level here too, in its own place.
#ifndef BUTCHER_PROCESS_H
#define BUTCHER_PROCESS_H

#include "butcher_truncate.h"
#include "butcher_color.h"

enum { BC_DO_NOTHING = 0, BC_DO_COLOR = 1, BC_DO_NORMAL = 2, BC_DO_LEVEL = 3 };
enum { BC_PEAK_WANTED = 29204,                            // -1 dB of full scale
       BC_PEAK_NEAR = 340,                                // a tenth of a dB: there already
       BC_PEAK_LEAST = 33,                                // -60 dB: nothing to bring up but noise
       BC_PEAK_MOST = 32700,
       BC_COLOR_BLOCKS = 192, BC_GAIN_BLOCKS = 512 };     // done a frame

struct BcProcess {
    u32 on, from, to, at, blocks, again, peak, start, end;
    u32 gain;                                             // 16 bits behind the point; a colour's: how far the whole was turned down
    const BcColorSet* set;
    BcColor state;
};

static inline u32 bc_region_peak(const BcSample* s) {     // the loudest frame between the markers, both sides alike
    u32 most = 0, a = s->start, end = s->end;
    const short* pcm = s->pcm;
    while (a < end) {
        if (!(a & 63u) && a + 64u <= end) { u32 p = bc_peaks(s)[a >> 6]; if (p > most) most = p; a += 64u; continue; }
        int x = pcm[2u * a], y = pcm[2u * a + 1u];
        x = bc_high(bc_high(x, ~x), bc_high(y, ~y));
        if ((u32)x > most) most = (u32)x;
        ++a;
    }
    return most;
}
static inline int bc_peak_there(u32 peak) { return peak + (u32)BC_PEAK_NEAR >= (u32)BC_PEAK_WANTED && peak <= (u32)(BC_PEAK_WANTED + BC_PEAK_NEAR); }

static inline int bc_process_begin(BcProcess* p, BcRecorder* r, u32 what, const BcColorSet* set) {
    const BcSample* s = &r->s[r->current & 1u];
    u32 peak = what == (u32)BC_DO_NORMAL ? bc_region_peak(s) : 0u;
    if (p->on || (what == (u32)BC_DO_COLOR && !set) || (what == (u32)BC_DO_NORMAL && (peak < (u32)BC_PEAK_LEAST || bc_peak_there(peak))) || !bc_take_other(r)) return 0;
    p->from = r->current;
    p->to = p->from ^ 1u;
    p->at = p->again = p->peak = 0;
    p->blocks = s->blocks;
    p->start = s->start;
    p->end = s->end;
    p->set = set;
    p->peak = peak;
    p->gain = what == (u32)BC_DO_NORMAL ? bc_div((u32)BC_PEAK_WANTED << 16, peak) : 65536u;
    if (what == (u32)BC_DO_COLOR) { p->peak = 0; bc_color_fresh(&p->state); }
    p->on = what;
    return 1;
}

// A performance was recorded at half its level, so that keys over each other have room, and through LEVEL, `db`. Both
// are taken back, as far as its peak allows: it then plays as it was played. Answers 0 when there is nothing to do.
static inline int bc_level_begin(BcProcess* p, BcRecorder* r, int db) {
    u32 c = r->current, word = BC_LEVELS[bc_held(-db, -24, 24) - BC_LEVEL_LOW], gain = (word >> 4) << ((word & 15u) + 2u), peak = r->s[c & 1u].peak;
    if (p->on || c > 1u || r->loading || !peak) return 0;
    u32 most = bc_div((u32)BC_PEAK_MOST << 16, peak);
    r->loading = 1;
    p->from = p->to = c;
    p->at = 0;
    p->blocks = r->s[c].blocks;
    p->again = gain > most;                               // it had to be turned down
    p->gain = gain > most ? most : gain;
    r->numbers = r->numbers + 1u;
    r->s[c].peak = 0;
    r->s[c].number = r->numbers;                          // another sound from here on: its picture is made anew
    p->on = BC_DO_LEVEL;
    return 1;
}

static inline int bc_gained(int x, u32 gain) { return (int)((u32)(x * (int)gain) + 0x8000u) >> 16; }   // |x| times the gain is under full scale

static inline u32 bc_process_step(BcProcess* p, BcRecorder* r) {   // what it was when it is done, else 0
    u32 what = p->on;
    if (!what) return 0;
    BcSample *s = &r->s[p->from], *o = &r->s[p->to];
    u32 to = p->at + (what == (u32)BC_DO_COLOR ? (u32)BC_COLOR_BLOCKS : (u32)BC_GAIN_BLOCKS);
    if (to > p->blocks) to = p->blocks;
    if (what == (u32)BC_DO_COLOR) {
        static int left[BC_FRAMES], right[BC_FRAMES];
        int scale = (int)(p->gain >> 2), most = (int)p->peak;
        for (u32 b = p->at; b < to; ++b) {
            const short* a = s->pcm + b * (2u * BC_FRAMES);
            short* w = o->pcm + b * (2u * BC_FRAMES);
            for (u32 k = 0; k < (u32)BC_FRAMES; ++k) { left[k] = a[2u * k]; right[k] = a[2u * k + 1u]; }
            bc_color(&p->state, p->set, left, right);
            for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
                int l = left[k], q = right[k];
                most = bc_high(most, bc_high(bc_high(l, ~l), bc_high(q, ~q)));
                if (scale != 16384) { l = (l * (scale >> 1)) >> 13; q = (q * (scale >> 1)) >> 13; }
                w[2u * k] = (short)bc_held(l, -32768, 32767);
                w[2u * k + 1u] = (short)bc_held(q, -32768, 32767);
            }
        }
        p->peak = (u32)most;
    } else if (what == (u32)BC_DO_LEVEL) {
        short* w = o->pcm + p->at * (2u * BC_FRAMES);
        for (u32 n = (to - p->at) * (2u * BC_FRAMES); n; --n, ++w) *w = (short)bc_gained(*w, p->gain);
    } else {                                              // the rest of the take is copied; over 64 frames beside each marker the gain comes and goes
        const bc_word* a = (const bc_word*)s->pcm;
        bc_word* w = (bc_word*)o->pcm;
        u32 f = p->at * (u32)BC_FRAMES, n = to * (u32)BC_FRAMES;
        while (f < n) {
            u32 until;
            if (f >= p->start && f < p->end) {
                until = n < p->end ? n : p->end;
                const short* in = s->pcm + 2u * f;
                short* out = o->pcm + 2u * f;
                for (u32 k = 2u * (until - f); k; --k) *out++ = (short)bc_gained(*in++, p->gain);
                f = until;
                continue;
            }
            u32 away = f < p->start ? p->start - f : f - p->end + 1u;
            if (away < 64u) {
                for (u32 c = 0; c < 2u; ++c) {
                    int x = s->pcm[2u * f + c], g = x > (int)p->peak ? BC_PEAK_WANTED : x < -(int)p->peak ? -BC_PEAK_WANTED : bc_gained(x, p->gain);
                    o->pcm[2u * f + c] = (short)(x + (((g - x) * (int)(64u - away)) >> 6));
                }
            } else w[f] = a[f];
            ++f;
        }
    }
    bc_peaks_of(o, p->at, to);
    p->at = to;
    if (what != (u32)BC_DO_LEVEL) o->blocks = to;
    if (to < p->blocks) return 0;
    if (what == (u32)BC_DO_COLOR && p->peak > 32767u && !p->again) {   // it came out over full scale: once more, that much lower
        p->again = 1;
        p->gain = bc_div((u32)BC_PEAK_MOST << 16, p->peak);
        p->at = 0;
        o->blocks = o->peak = o->silent = 0;
        bc_color_fresh(&p->state);
        return 0;
    }
    if (what != (u32)BC_DO_LEVEL) {
        bc_copy(&o->sheet, &s->sheet, sizeof(BcSheet));
        o->start = p->start;
        o->end = p->end;
        o->frames = p->blocks * (u32)BC_FRAMES;
        r->current = p->to;
    }
    p->on = BC_DO_NOTHING;
    r->loading = 0;
    return what;
}

#endif
