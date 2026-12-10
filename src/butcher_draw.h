// BUTCHER: what a frame paints, kept to what changed. The pages say all of their boxes and covers in every frame, as if
// the screen were empty; here they are only noted, and then painted in those areas of the screen whose content is not
// what stands there already. The base keeps the picture from frame to frame for this (op1f_page_hold, base 33). The
// display has two pictures in turn, so what stands in each is kept for each. A cover costs some 50 instructions a pixel
// and this thread shares the processor with the keys and the sound: a page that repaints itself 60 times a second
// takes from them what it costs. For the display thread. Part of butcher.cpp.
#ifndef BUTCHER_DRAW_H
#define BUTCHER_DRAW_H

enum { DRAWS_MOST = 1200,                                 // the fullest page has some 750
       AREAS = 14, WAVE_AREAS = 8 };                      // the T keys; the middle in strips 60 wide; the line; the four knobs

struct Draw { short x, y, w, h; unsigned short colour, stride; const unsigned char* cover; };   // `cover` 0: a box
struct Area { short x, y, w, h; };
static const Area AREA[AREAS] = {{0, 0, 480, 24}, {0, 24, 60, 116}, {60, 24, 60, 116}, {120, 24, 60, 116}, {180, 24, 60, 116}, {240, 24, 60, 116}, {300, 24, 60, 116}, {360, 24, 60, 116}, {420, 24, 60, 116},
                                 {0, 140, 480, 23}, {0, 163, 121, 61}, {121, 163, 119, 61}, {240, 163, 119, 61}, {359, 163, 121, 61}};
static Draw draws[DRAWS_MOST];
static u32 drawn, stands[2][AREAS], known_picture[2];     // noted in this frame; what stands in each picture's areas, as a sum; 0: nothing is known of it

#ifdef OP1F_HOST
static long cut_covers, most_drawn;                       // for the host test: letters and signs that leave the screen
#endif

static void note(int x, int y, int w, int h, unsigned colour, const unsigned char* cover) {
    const int stride = w;
#ifdef OP1F_HOST
    if (cover && (x < 0 || y < 0 || x + w > 480 || y + h > 224)) ++cut_covers;
    if ((long)drawn + 1 > most_drawn) most_drawn = (long)drawn + 1;
#endif
    if (x < 0) { if (cover) cover -= x; w += x; x = 0; }
    if (y < 0) { if (cover) cover -= y * stride; h += y; y = 0; }
    if (x + w > 480) w = 480 - x;
    if (y + h > 224) h = 224 - y;
    if (w <= 0 || h <= 0 || drawn == (u32)DRAWS_MOST) return;
    Draw* d = &draws[drawn++];
    d->x = (short)x; d->y = (short)y; d->w = (short)w; d->h = (short)h;
    d->colour = (unsigned short)colour;
    d->stride = (unsigned short)stride;
    d->cover = cover;
}

static inline u32 mixed(u32 sum, u32 word) { return (sum ^ word) * 0x01000193u + 0x9e3779b9u; }

// All that was noted, onto the screen. `held`: the canvas still has what was painted into this `picture` last.
static void paint_changes(void* canvas, u32 held, u32 picture) {
    u32 sums[AREAS], dirty = 0;
    for (u32 a = 0; a < (u32)AREAS; ++a) sums[a] = 1;
    for (u32 k = 0; k < drawn; ++k) {
        const Draw* d = &draws[k];
        u32 one = mixed(mixed(mixed(mixed((u32)d->x << 16 | (u32)d->y, (u32)d->w << 16 | (u32)d->h), (u32)d->colour), (u32)(unsigned long)d->cover), d->stride);
        for (u32 a = 0; a < (u32)AREAS; ++a) {
            const Area* z = &AREA[a];
            if (d->x < z->x + z->w && d->x + d->w > z->x && d->y < z->y + z->h && d->y + d->h > z->y) sums[a] = mixed(sums[a], one);
        }
    }
    u32* was = stands[picture & 1u];
    for (u32 a = 0; a < (u32)AREAS; ++a) {
        if (!held || !known_picture[picture & 1u] || was[a] != sums[a]) dirty |= 1u << a;
        was[a] = sums[a];
    }
    known_picture[picture & 1u] = 1;
    if (!dirty) return;
    for (u32 k = 0; k < drawn; ++k) {
        const Draw* d = &draws[k];
        for (u32 a = 0; a < (u32)AREAS; ++a) {
            if (!(dirty >> a & 1u)) continue;
            const Area* z = &AREA[a];
            int x = d->x > z->x ? d->x : z->x, y = d->y > z->y ? d->y : z->y;
            int w = (d->x + d->w < z->x + z->w ? d->x + d->w : z->x + z->w) - x, h = (d->y + d->h < z->y + z->h ? d->y + d->h : z->y + z->h) - y;
            if (w <= 0 || h <= 0) continue;
            if (d->cover) op1f_paint_mask(canvas, x, y, w, h, d->cover + (y - d->y) * d->stride + (x - d->x), d->stride, d->colour);
            else op1f_paint_box(canvas, x, y, w, h, d->colour);
        }
    }
}

#endif
