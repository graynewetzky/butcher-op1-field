// BUTCHER: hearing the input, as plain arithmetic for the audio thread. The input is added to the unit's final mix in
// the same audio block it arrives in, after the place the tape records and apart from what BUTCHER records: neither
// ever holds the monitor. It never starts or stops with a step.
#ifndef BUTCHER_MONITOR_H
#define BUTCHER_MONITOR_H

#include "butcher_voice.h"

enum { BC_MON_OFF = 0, BC_MON_AUTO = 1, BC_MON_ON = 2 };
enum { BC_MON_SILENT = 0, BC_MON_HEARD = 1, BC_MON_KEY = 2, BC_MON_OWN = 3, BC_MON_SPEAKER = 4 };   // and why not

// Whether the input is added now. `open`: the unit's own input key already has it in the mix. `source` 4 is the mix
// itself, which is heard and must not be added to itself. `speaker`: the built-in speaker sounds; with the built-in
// microphone that howls.
static inline u32 bc_mon(u32 mode, u32 state, u32 page, u32 source, u32 open, u32 speaker) {
    u32 wants = state == (u32)BC_ARMED || state == (u32)BC_RECORDING ? mode != (u32)BC_MON_OFF : mode == (u32)BC_MON_ON && page;
    if (!wants) return BC_MON_SILENT;
    if (source > 3u) return BC_MON_OWN;
    if (open) return BC_MON_KEY;
    if (source == 0u && speaker) return BC_MON_SPEAKER;
    return BC_MON_HEARD;
}

// `gain`: a 16th of the linear gain with 31 bits behind the point, so that -24 to +24 dB share one scale.
static inline int bc_mon_gain(int db) {
    u32 w = BC_LEVELS[bc_held(db, -24, 24) - BC_LEVEL_LOW];
    return (int)((w >> 4) << ((w & 15u) + 12u));
}

static inline void bc_mon_add(int* left, int* right, const int* in, int* gain, int want) {
    int g = *gain, step = (want - g) >> 6;                // there in one block, about 1.5 ms
    for (u32 k = 0; k < (u32)BC_FRAMES; ++k) {
        g += step;
        int l = bc_held(bc_mul(in[0], g), -0x08000000, 0x07ffffff), r = bc_held(bc_mul(in[1], g), -0x08000000, 0x07ffffff);
        in += 2;
        left[k] = bc_add(left[k], (int)((u32)l << 4));
        right[k] = bc_add(right[k], (int)((u32)r << 4));
    }
    *gain = want;
}

#endif
