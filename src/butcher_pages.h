// BUTCHER: the pages, painted from the pack's state. Part of butcher.cpp, for the display thread; changes nothing but
// what it keeps for painting.
//
// Every page has the same frame. On top the four T keys, each a key with its name, and beside it the pages it turns
// between. Then the sound. Then one line: what can be done next or what just happened, and at its end how the disk
// stands. At the bottom the four knobs from left to right, always the same three rows: what a turn changes, its value,
// what a click does. Shift shows what it makes of them in the same places.
//
// A control always looks the same, in the strip, in a sentence, in a question and in the guide: a key of the unit is a
// rectangle with its name; a knob is round, with an arrow around it for a turn and an arrow down on it for a click.
// What cannot be done now is dark. The letters are BUTCHER's own (butcher_type.h): 16 pixels and more, and 13 for names
// beside a larger one.
//
// Colours: charcoal grounds, warm white for the sound, amber for what plays, the four knobs' colours for the knobs.

#include "butcher_draw.h"

static const unsigned WHITE = OP1F_COLOUR(0xee, 0xe6, 0xd6), GREY = OP1F_COLOUR(0x9a, 0x94, 0x88), DIM = OP1F_COLOUR(0x66, 0x61, 0x58),
                      BLUE = OP1F_COLOUR(0x6a, 0x94, 0xc4), TAN = OP1F_COLOUR(0xcf, 0xa4, 0x70), ORANGE = OP1F_COLOUR(0xee, 0x5e, 0x2c),
                      AMBER = OP1F_COLOUR(0xff, 0xb0, 0x30), GROUND = OP1F_COLOUR(0x14, 0x13, 0x12), FIELD = OP1F_COLOUR(0x0a, 0x09, 0x08),
                      PANEL = OP1F_COLOUR(0x26, 0x24, 0x22), EDGE = OP1F_COLOUR(0x3c, 0x39, 0x35), CHOSEN = OP1F_COLOUR(0x40, 0x34, 0x24), BLACK = OP1F_COLOUR(0x0c, 0x0b, 0x0a);
static const unsigned GONE = OP1F_COLOUR(0x2d, 0x2b, 0x28), DEEP = OP1F_COLOUR(0x24, 0x3c, 0x64);   // the dark blue knob is almost black: this is as dark as can be told from the ground
static const unsigned KNOBS[4] = {BLUE, TAN, WHITE, ORANGE}, FACES[4] = {DEEP, TAN, WHITE, ORANGE}, INKS[4] = {WHITE, BLACK, BLACK, BLACK};   // a knob's value; its disc or button; what stands on that
enum { WAVE_X = 12, WAVE_Y = 26, WAVE_TALL = 109, PLACE_Y = 138, LINE_Y = 144, STRIP_Y = 163, STRIP_WIDE = 119 };
enum { SMALL = 0, MIDDLE = 1, LARGE = 2, TINY = 3 };

static u32 put(char* out, u32 at, u32 n, u32 least) {     // a number with at least so many digits
    static const u32 TENS[5] = {1, 10, 100, 1000, 10000};
    for (u32 digits = 5; digits--;) {
        u32 d = 0;
        while (n >= TENS[digits] && d < 9u) { n -= TENS[digits]; ++d; }
        if (d || digits < least) { out[at++] = (char)('0' + d); if (least < digits) least = digits; }
    }
    return at;
}
static u32 add(char* out, u32 at, const char* text) {
    while (*text) out[at++] = *text++;
    out[at] = 0;
    return at;
}
static const char* put_number(char* out, u32 n, const char* unit) { add(out, put(out, 0, n, 1), unit); return out; }
static const char* put_signed(char* out, int n, const char* unit) {
    u32 at = 0;
    if (n) out[at++] = n < 0 ? '-' : '+';
    add(out, put(out, at, (u32)(n < 0 ? -n : n), 1), unit);
    return out;
}
static const char* put_time(char* out, u32 frames, u32 digits, const char* unit = "S") {   // seconds with 1, 2 or 3 places
    u32 ms = bc_div(frames * 10u, 441), s = bc_div(ms, 1000), at = put(out, 0, s, 1);
    out[at++] = '.';
    ms -= s * 1000u;
    add(out, put(out, at, digits == 1u ? bc_div(ms, 100) : digits == 2u ? bc_div(ms, 10) : ms, digits), unit);
    return out;
}
static int db_of(u32 peak) {                              // 0 to -60, or lower as -61
    int d = 0;
    while (d <= 60 && peak < BC_DB[d]) ++d;
    return -d;
}
static int meter_at(int db) { return ((60 + db) * 1946) >> 8; }   // -60 to 0 dB over the waveform's width; a pack links no division

// ---------------------------------------------------------------- letters and boxes

static unsigned char letter[4][96];                       // where a letter stands in its face, and 1; made at the first frame

static void type_ready() {
    if (letter[0]['A' - 32]) return;
    for (u32 f = 0; f < 4u; ++f) for (int k = 0; k < TYPE[f].count; ++k) letter[f][TYPE[f].glyphs[k].letter - 32] = (unsigned char)(k + 1);
}
static const TypeGlyph* glyph(int face, char c) {
    u32 k = (unsigned char)c - 32u < 96u ? letter[face][(unsigned char)c - 32u] : 0u;
    return k ? &TYPE[face].glyphs[k - 1u] : 0;
}
static void box(int x, int y, int w, int h, unsigned colour) { note(x, y, w, h, colour, 0); }
static void plate(int x, int y, int w, int h, unsigned colour) { box(x + 2, y, w - 4, h, colour); box(x, y + 2, w, h - 4, colour); box(x + 1, y + 1, w - 2, h - 2, colour); }   // its corners cut
static void mask(int x, int y, int w, int h, const unsigned char* m, unsigned colour) { note(x, y, w, h, colour, m); }

// The controls' signs inside a sentence: the bytes 1 to 4 a click on a knob, 5 to 8 a turn (butcher.cpp has their
// names), 9 the change to a key's other page; what stands in [ ] is a key of the unit.
static void click_sign(int x, int y, u32 n) {
    mask(x, y, SIGN, SIGN, SIGN_DISC, KNOBS[n]);
    if (!n) mask(x, y, SIGN, SIGN, SIGN_CORE, DEEP);
    mask(x, y, SIGN, SIGN, SIGN_PRESS, INKS[n]);
}
static int letters(const char* t, const char* end, int face) {
    int w = 0;
    for (; *t && t != end; ++t) { const TypeGlyph* g = glyph(face, *t); w += (g ? g->wide : TYPE[face].space) + TYPE[face].gap; }
    return w - TYPE[face].gap;
}
static const char* key_end(const char* t) { while (*t && *t != ']') ++t; return t; }
static int key_wide(const char* t, int face = SMALL) { return letters(t, key_end(t), face) + (face == TINY ? 8 : 10); }   // of the key whose name begins at `t`
// Painted around letters at `y`, 20 high, 18 in the small letters; answers where it ends.
static int key_sign(int x, int y, const char* t, int face = SMALL, unsigned edge = GREY) {
    const TypeFace* f = &TYPE[face];
    int w = key_wide(t, face);
    const char* end = key_end(t);
    box(x, y - 2, w, f->tall + (face == TINY ? 5 : 4), edge);   // a thicker foot: a key, seen from the front
    box(x + 1, y - 1, w - 2, f->tall + (face == TINY ? 2 : 1), PANEL);
    x += face == TINY ? 4 : 5;
    for (; t != end; ++t) {
        const TypeGlyph* g = glyph(face, *t);
        if (g) mask(x, y, g->wide, f->tall, f->cover + g->at, edge == GREY ? WHITE : edge);
        x += (g ? g->wide : f->space) + f->gap;
    }
    return x - f->gap + (face == TINY ? 4 : 5);
}
static int width(const char* t, int face = SMALL) {
    int w = 0;
    for (; *t; ++t) {
        u32 c = (unsigned char)*t;
        if (c == '[') { w += key_wide(t + 1) + TYPE[face].gap; t = key_end(t); if (!*t) break; }
        else if (c < 9u) w += SIGN + TYPE[face].gap;
        else if (c == 9u) w += SIGN_SWAP_WIDE + TYPE[face].gap;
        else { const TypeGlyph* g = glyph(face, *t); w += (g ? g->wide : TYPE[face].space) + TYPE[face].gap; }
    }
    return w - TYPE[face].gap;
}
static int text(int x, int y, const char* t, unsigned colour, int face = SMALL) {   // answers where it ended
    const TypeFace* f = &TYPE[face];
    int mid = y + ((f->tall - SIGN + 1) >> 1);
    for (; *t; ++t) {
        u32 c = (unsigned char)*t;
        if (c == '[') { x = key_sign(x, y, t + 1) + f->gap; t = key_end(t); if (!*t) break; continue; }
        if (c < 5u) { click_sign(x, mid, c - 1u); x += SIGN + f->gap; continue; }
        if (c < 9u) { mask(x, mid, SIGN, SIGN, SIGN_TURN, KNOBS[c - 5u]); x += SIGN + f->gap; continue; }
        if (c == 9u) { mask(x, y + 3, SIGN_SWAP_WIDE, SIGN_SWAP_TALL, SIGN_SWAP, AMBER); x += SIGN_SWAP_WIDE + f->gap; continue; }
        const TypeGlyph* g = glyph(face, *t);
        if (g) mask(x, y, g->wide, f->tall, f->cover + g->at, colour);
        x += (g ? g->wide : f->space) + f->gap;
    }
    return x;
}
static void text_right(int right, int y, const char* t, unsigned colour, int face = SMALL) { text(right - width(t, face), y, t, colour, face); }
static void text_middle(int middle, int y, const char* t, unsigned colour, int face = SMALL) { text(middle - (width(t, face) >> 1), y, t, colour, face); }
#ifdef OP1F_HOST
static long spills;                                       // the host test counts what would not fit its place
#define SPILL(over) ((over) ? (void)(++spills < 9 ? printf("too long, line %d\n", __LINE__) : 0) : (void)0)
#else
#define SPILL(over) ((void)0)
#endif
static void fitted(int x, int y, int room, const char* t, unsigned colour) {   // in the smaller letters when the place asks for it
    if (width(t) <= room) { text(x, y, t, colour); return; }
    SPILL(width(t, TINY) > room);
    text(x, y + 2, t, colour, TINY);
}

// ---------------------------------------------------------------- the frame

// The four T keys. The page that is up stands on white; a key's other page stays beside it, smaller, with the sign that
// the same key turns to it. EDIT has three rows of knobs: which one is up. With shift the keys open the unit's lists.
static void header(u32 shifted) {
    static const struct { const char* t; u32 view; } PAGES[4][2] = {{{"REC", VIEW_RECORD}, {"TRIM", VIEW_TRIM}}, {{"CHOP", VIEW_CHOP}, {"COLOR", VIEW_COLOR}}, {{"EDIT", VIEW_EDIT}, {0, 0}}, {{"PLAY", VIEW_PLAY}, {"PROJ", VIEW_PROJECTS}}};
    static const char NAMES[4][4] = {"T1]", "T2]", "T3]", "T4]"}, ROWS[3][4] = {"1/3", "2/3", "3/3"};
    static const char* const LISTS[4] = {"ENGINES", 0, "EFFECTS", "LFOS"};
    static const int AT[4] = {2, 114, 252, 358};
    u32 v = view, stays = rec.state != (u32)BC_IDLE || working() || lift.job >= (u32)BC_DROP_WAITS;   // the keys turn no page now
    for (u32 k = 0; k < 4u; ++k) {
        int x = key_sign(AT[k], 5, NAMES[k], TINY, stays && !shifted ? DIM : GREY) + 2;
        if (shifted) { if (LISTS[k]) text(x + 2, 4, LISTS[k], WHITE); continue; }
        for (u32 n = 0; n < 2u && PAGES[k][n].t; ++n) {
            const char* t = PAGES[k][n].t;
            u32 on = PAGES[k][n].view == v, can = !stays && (sample() || PAGES[k][n].view == (u32)VIEW_RECORD || PAGES[k][n].view == (u32)VIEW_PROJECTS);
            if (n) { mask(x, 7, SIGN_SWAP_WIDE, SIGN_SWAP_TALL, SIGN_SWAP, can && (on || PAGES[k][0].view == v) ? AMBER : DIM); x += SIGN_SWAP_WIDE + 1; }
            int w = width(t, on ? SMALL : TINY);
            if (on) { plate(x, 1, w + 6, 21, WHITE); text(x + 3, 4, t, BLACK); x += w + 7; }
            else { text(x + 1, 6, t, can ? GREY : DIM, TINY); x += w + 3; }
        }
        if (k == 2u) { mask(x, 7, SIGN_SWAP_WIDE, SIGN_SWAP_TALL, SIGN_SWAP, v == (u32)VIEW_EDIT && !stays ? AMBER : DIM); x = text(x + SIGN_SWAP_WIDE + 1, 6, ROWS[ui.row], v == (u32)VIEW_EDIT ? WHITE : DIM, TINY); }
        SPILL(x > (k < 3u ? AT[k + 1u] : 479));
    }
}

// How the disk stands, right-bound at `right`: a lamp and a word, or where `room` is short the lamp alone. What is in
// memory is kept, is being kept, or waits for a quiet moment.
static void disk_word(int right, int y, int room) {
    u32 part = 0;                                         // of what is being written, in 32nds
    u32 busy = store.boot != (u32)BC_READY || (rec.loading && !lift.job);
    if (rec.state != (u32)BC_IDLE || (!busy && !sample() && lift.job < (u32)BC_DROP_WAITS)) return;
    const char* word = "SAVED";
    unsigned colour = GREY;
    if (working() || lift.job >= (u32)BC_DROP_WAITS) { word = "WORKING"; colour = AMBER; }
    else if (busy) { word = tape_runs ? "STOP TAPE" : "LOADING"; colour = AMBER; }
    else if (store.stuck && (rec.s[0].number == store.stuck || rec.s[1].number == store.stuck)) { word = "DISK FULL"; colour = ORANGE; }
    else if (ui.dirty) {
        u32 sound = bc_unsaved(&store, &rec, rec.current), waits = tape_runs || rec.state != (u32)BC_IDLE || (!ui.quiet && (int)(ui.ms - store.paced_ms) < 0);
        word = "UNSAVED";
        colour = sound ? ORANGE : TAN;                    // a recording that is not kept yet is worth a look, a setting is not
        if (!waits && store.job >= (u32)BC_JOB_WRITE && store.job <= (u32)BC_JOB_INDEX) {   // files are being written
            word = "SAVING";
            part = bc_div(store.piece * 32u, store.index.pieces) + 1u;
            colour = AMBER;
        }
    }
    int w = width(word, TINY), x = right - w;
    if (w + 14 <= room) {
        text(x, y + 2, word, colour, TINY);
        if (part) { box(x, y + 16, w, 2, PANEL); box(x, y + 16, (w * (int)(part > 32u ? 32u : part)) >> 5, 2, AMBER); }
    } else x = right;
    if (colour == GREY) { box(x - 12, y + 4, 8, 8, DIM); box(x - 10, y + 6, 4, 4, GROUND); } else box(x - 12, y + 4, 8, 8, colour);
}

static void line(const char* t, unsigned colour = GREY) {
    if (ui.notice) t = ui.notice, colour = ui.notice_bad ? ORANGE : WHITE;
    int end = WAVE_X;
    if (t) { SPILL(width(t) > 440); end = text(WAVE_X, LINE_Y, t, colour); }
    disk_word(472, LINE_Y, 472 - end - 8);
}

// What a page has to say while nothing happens: up to three short things, each for five seconds, from the first one on
// when the page comes up.
static void hints(const char* a, const char* b = 0, const char* c = 0) {
    static u32 of, since, at;
    const char* t[3] = {a, b ? b : c, b ? c : 0};
    u32 many = t[2] ? 3u : t[1] ? 2u : 1u;
    if (of != view || ui.notice) { of = view; at = 0; since = ui.ticks; }
    if (ui.ticks - since > 300u) { since = ui.ticks; ++at; }
    if (at >= many) at = 0;
    line(t[at]);
}

// The strip: in every cell the turn's sign and what it changes, the value, and as a round-ended button what a click does.
// `off`: 1 the turn, 2 the click cannot be used now. A cell without a turn or a click shows the sign alone, dark.
// Its constructor fills it word by word: an array of plain ones that is mostly zeros makes the compiler call a memset,
// which no base offers.
struct Knob {
    const char *name, *value, *click;
    u32 off;
    Knob(const char* n = 0, const char* v = 0, const char* c = 0, u32 o = 0) : name(n), value(v), click(c), off(o) {}
};
static void button(int x, int y, u32 n, const char* t, u32 off) {
    int small = width(t) > 92, w = width(t, small ? TINY : SMALL) + 25;
    unsigned face = off ? GONE : FACES[n], ink = off ? DIM : INKS[n];
    SPILL(w > STRIP_WIDE - 2);
    mask(x, y, SIGN_CAP_WIDE, SIGN_CAP_WIDE, SIGN_CAP, face);
    mask(x + w - SIGN_CAP_WIDE, y, SIGN_CAP_WIDE, SIGN_CAP_WIDE, SIGN_CAP, face);
    box(x + 9, y, w - 18, 19, face);
    mask(x + 1, y + 1, SIGN, SIGN, SIGN_DISC, off ? EDGE : INKS[n]);
    mask(x + 1, y + 1, SIGN, SIGN, SIGN_PRESS, face);
    text(x + 20, y + (small ? 3 : 2), t, ink, small ? TINY : SMALL);
}
static void knobs(const Knob* k) {
    for (u32 n = 0; n < 4u; ++n) {
        int x = 3 + (int)n * STRIP_WIDE;
        u32 turns = k[n].name && !(k[n].off & 1u), clicks = k[n].click && !(k[n].off & 2u);
        box(x, STRIP_Y, STRIP_WIDE - 2, 61, PANEL);
        box(x, STRIP_Y, STRIP_WIDE - 2, 3, turns || clicks ? KNOBS[n] : EDGE);
        mask(x + 4, STRIP_Y + 4, SIGN, SIGN, SIGN_TURN, turns ? KNOBS[n] : EDGE);
        if (k[n].name) fitted(x + 25, STRIP_Y + 4, 92, k[n].name, turns ? WHITE : DIM);
        if (k[n].value) fitted(x + 25, STRIP_Y + 23, 92, k[n].value, turns ? KNOBS[n] : DIM);
        if (k[n].click) button(x, STRIP_Y + 41, n, k[n].click, k[n].off & 2u);
        else { mask(x + 4, STRIP_Y + 42, SIGN, SIGN, SIGN_DISC, EDGE); mask(x + 4, STRIP_Y + 42, SIGN, SIGN, SIGN_PRESS, PANEL); }
    }
}

// A question in place of the sound. Its two answers are two knobs, named, marked and where they are on the unit.
static void question(const char* what, const char* more, const char* yes, const char* also = 0) {
    plate(6, 26, 468, 134, ORANGE);
    plate(8, 28, 464, 130, GROUND);
    for (int k = 0; k < 11; ++k) box(22 + k * 40, 38, 24, 4, EDGE);
    for (int k = 0; k < 11; ++k) box(22 + k * 40, 144, 24, 4, EDGE);
    SPILL(width(what, MIDDLE) > 448 || width(more) > 448 || (also && width(also) > 448));
    text_middle(240, 56, what, WHITE, MIDDLE);
    text_middle(240, also ? 86 : 96, more, GREY);
    if (also) text_middle(240, 110, also, ORANGE);
    for (u32 n = 0; n < 4u; ++n) {
        int x = 3 + (int)n * STRIP_WIDE;
        u32 ends = n == 0 || n == 3u;
        box(x, STRIP_Y, STRIP_WIDE - 2, 61, PANEL);
        box(x, STRIP_Y, STRIP_WIDE - 2, 3, ends ? KNOBS[n] : EDGE);
        if (!ends) continue;
        fitted(x + 5, STRIP_Y + 5, 110, n ? "ORANGE" : "DARK BLUE", KNOBS[n]);
        text(x + 5, STRIP_Y + 22, n ? "CLICK: NO" : "CLICK: YES", WHITE);
        button(x, STRIP_Y + 41, n, n ? "BACK" : yes, 0);
    }
}
static const char SHIFT_HELD[] = "[SHIFT] THE KNOBS DO THIS WHILE YOU HOLD IT", SHIFT_EMPTY[] = "[SHIFT] NOTHING MORE FOR THE KNOBS HERE";

static void wordmark(int y) { mask((480 - WORDMARK_WIDE) >> 1, y, WORDMARK_WIDE, WORDMARK_TALL, WORDMARK, WHITE); }

// ---------------------------------------------------------------- the sound

static unsigned char part[BC_COLUMNS];                    // of each column: outside, inside, a chop that is chosen, one that plays
enum { PART_OUT = 0, PART_IN = 1, PART_CHOSEN = 2, PART_PLAYS = 3, PART_REC = 4 };

static void paint_wave(const BcSample* s, u32 frames, u32 from, u32 span, int middle, int half) {
    static const unsigned COLOURS[5] = {DIM, GREY, WHITE, AMBER, ORANGE};
    const BcSummary* sums = &ui.sums[s == &rec.s[1] ? 1 : 0];
    u32 key[5] = {s->number, frames, from, span, sums->done}, same = 1;
    for (u32 k = 0; k < 5u; ++k) same &= key[k] == wave_key[k];
    if (!same && (s->frames || key[0] != wave_key[0] || !(ui.ticks & 7u))) {   // while it is recorded, at every eighth frame
        for (u32 k = 0; k < 5u; ++k) wave_key[k] = key[k];
        bc_columns(s, sums, frames, from, span, wave);
    }
    u32 peak = s->peak < 64u ? 64u : s->peak, scale = bc_div((u32)half << 16, peak);
    for (u32 c = 0; c < (u32)BC_COLUMNS; ++c) {
        u32 p = wave[c] > peak ? peak : wave[c];
        int h = (int)(p * scale >> 16);
        box(WAVE_X + (int)c, middle - h, 1, 2 * h + 1, COLOURS[part[c]]);
    }
}

static void parts(u32 what) { for (u32 c = 0; c < (u32)BC_COLUMNS; ++c) part[c] = (unsigned char)what; }

static void mark_part(const BcSample* s, const BcView* v, u32 start, u32 end, u32 what) {   // the columns of a stretch of the sample
    u32 from = v->view, to = from + bc_span(s->frames, v->zoom);
    if (end <= from || start >= to) return;
    int a = bc_column(v, s->frames, start < from ? from : start), b = end >= to ? BC_COLUMNS : bc_column(v, s->frames, end);
    for (; a < b; ++a) part[a] = (unsigned char)what;
}

static u32 playing(const BcSample* s) {                   // the chops that sound, a bit each; with no cuts the first
    u32 bits = 0;
    for (u32 k = 0; k < (u32)BC_VOICES; ++k) { const BcVoice* v = &engine.v[k]; if (v->sounding && !v->plain && !v->trial && v->number == s->number) bits |= 1u << v->chop; }
    return bits;
}

static void paint_playheads(const BcSample* s, const BcView* v, int top, int tall) {
    for (u32 k = 0; k < (u32)BC_VOICES; ++k) {
        const BcVoice* o = &engine.v[k];
        if (!o->sounding || o->number != s->number) continue;
        int x = bc_column(v, s->frames, (u32)o->at);
        if (x >= 0) { box(WAVE_X + x, top, 2, tall, AMBER); box(WAVE_X + x - 2, top, 6, 3, AMBER); box(WAVE_X + x - 2, top + tall - 3, 6, 3, AMBER); }
    }
}

static void ground(int y, int tall) { box(WAVE_X, y, BC_COLUMNS, tall, FIELD); box(WAVE_X, y - 1, BC_COLUMNS, 1, EDGE); box(WAVE_X, y + tall, BC_COLUMNS, 1, EDGE); }

static void marker(const BcSample* s, const BcView* v, u32 at, int top, int tall, unsigned colour, int left, const char* flag) {   // a line with a flag
    int x = bc_column(v, s->frames, at), w = width(flag) + 8;
    if (x < 0) return;
    box(WAVE_X + x - (left ? 0 : 1), top, 2, tall, colour);
    int f = left ? (x + w > BC_COLUMNS ? BC_COLUMNS - w : x) : (x - w < 0 ? 0 : x - w + 1);
    int y = left ? top : top + tall - 19;
    box(WAVE_X + f, y, w, 19, colour);
    text(WAVE_X + f + 4, y + 2, flag, BLACK);
}

static void paint_place(const BcSample* s, const BcView* v, u32 start, u32 end) {   // where the view is in the whole sample
    if (!v->zoom) return;
    BcView all = {0, 0, 0, 0};
    u32 f = s->frames;
    int a = bc_column(&all, f, start), b = bc_column(&all, f, end), d = bc_column(&all, f, v->view), e = bc_column(&all, f, v->view + bc_span(f, v->zoom));
    box(WAVE_X, PLACE_Y, BC_COLUMNS, 4, PANEL);
    box(WAVE_X + a, PLACE_Y + 1, b - a + 1, 2, TAN);
    box(WAVE_X + d, PLACE_Y, e - d + 3, 4, BLUE);
}

// The chops over the sound: the chosen one on a lit ground, those that play in amber, each start with its number.
static void paint_chops(const BcSample* s, const BcView* v, int top, int tall, int numbers) {
    const BcSheet* h = &s->sheet;
    u32 count = h->count, now = playing(s), start, end;
    bc_region(s, h->selected, &start, &end);
    parts(PART_OUT);
    if (count) for (u32 k = 0; k < count; ++k) mark_part(s, v, h->c[k].start, h->c[k].end, PART_IN);
    mark_part(s, v, start, end, PART_CHOSEN);
    for (u32 k = 0; k < (count ? count : 1u); ++k) if (now >> k & 1u) { u32 a, b; bc_region(s, k, &a, &b); mark_part(s, v, a, b, PART_PLAYS); }
    ground(top, tall);
    if (count) {
        int a = -1, b = -1;
        u32 from = v->view, to = from + bc_span(s->frames, v->zoom);
        if (end > from && start < to) { a = bc_column(v, s->frames, start < from ? from : start); b = end >= to ? BC_COLUMNS - 1 : bc_column(v, s->frames, end); }
        if (a >= 0 && b >= a) box(WAVE_X + a, top, b - a + 1, tall, CHOSEN);
    }
    int room = numbers ? 19 : 0;
    paint_wave(s, s->frames, v->view, bc_span(s->frames, v->zoom), top + room + ((tall - room) >> 1), ((tall - room) >> 1) - 2);
    int after = 0;
    char t[24];
    for (u32 k = 0; k < count; ++k) {
        int x = bc_column(v, s->frames, h->c[k].start);
        if (x < 0 || k == h->selected) continue;
        u32 on = now >> k & 1u;
        box(WAVE_X + x, top, 1, tall, on ? AMBER : GREY);
        put_number(t, k + 1u, "");
        if (!numbers || x < after || x > BC_COLUMNS - 24) continue;
        text(WAVE_X + x + 4, top + 2, t, on ? AMBER : GREY);
        after = x + width(t) + 7;
    }
    if (count && numbers) {                               // the chosen one's number always, on its flag
        int x = bc_column(v, s->frames, start), y = bc_column(v, s->frames, end);
        if (y >= 0) { box(WAVE_X + y - 1, top, 2, tall, ORANGE); box(WAVE_X + y - 8, top + tall - 10, 8, 10, ORANGE); }
        if (x >= 0) marker(s, v, start, top, tall, TAN, 1, put_number(t, h->selected + 1u, ""));
    }
}

static const char* put_place(char* t, const BcSheet* h) { // CHOP 3/16  KEY G2, or that there are none
    if (!h->count) { add(t, 0, "WHOLE SAMPLE"); return t; }
    u32 n = add(t, 0, "CHOP ");
    n = put(t, n, h->selected + 1u, 1);
    t[n++] = '/';
    n = put(t, n, h->count, 1);
    n = add(t, n, "   KEY ");
    key_name(t + n, h->selected);
    return t;
}

static const char* source_name(u32 source) {
    return source == 0u ? "MIC" : source == 1u ? (LINE_STEREO ? "LINE STEREO" : "LINE MONO") : source == 2u ? "RADIO" : source == 3u ? "USB" : "THIS UNIT";
}

// ---------------------------------------------------------------- the pages

static const char* undo_word(const BcSample* s) {         // with nothing to undo it is dark
    if (ui.undo.number == s->number) return ui.redo ? "REDO" : "UNDO";
    return paired(s) == 2u ? "REDO" : "UNDO";
}
static u32 undo_off(const BcSample* s) { return working() || (ui.undo.number != s->number && !paired(s)) ? 2u : 0u; }
static const char* lost_word() {                          // what a new recording takes the place of
    u32 c = rec.current;
    if (c > 1u || !rec.s[c ^ 1u].frames) return 0;
    return paired(&rec.s[c]) == 2u ? "YOUR LAST TRY IS REPLACED" : "THE TAKE BEFORE IT IS LOST";
}
static int near_db(u32 peak) {                            // to the nearest
    int d = -db_of(peak);
    return -(d > 0 && d <= 60 && BC_DB[d - 1] - peak < peak - BC_DB[d] ? d - 1 : d);
}
static const char* percent(char* t, const char* what) {   // of the job that runs
    add(t, put(t, add(t, 0, what), bc_div(work.at * 99u, work.blocks ? work.blocks : 1u), 1), "%");
    return t;
}

static void paint_meter(int y) {                          // the input in decibels, 57 lamps; the loudest of the last second stays; the threshold's line
    u32 meter = rec.meter;
    rec.meter = 0;
    ui.held_meter -= ui.held_meter >> 4;
    if (meter > ui.held_meter) ui.held_meter = meter;
    if (meter >= ui.top_meter || ui.ticks - ui.top_tick > 60u) { ui.top_meter = meter; ui.top_tick = ui.ticks; }
    int level = meter_at(bc_high(db_of(ui.held_meter), -60)), top = meter_at(bc_high(db_of(ui.top_meter), -60));
    if (db_of(ui.held_meter) < -60) level = 0;
    if (db_of(ui.top_meter) < -60) top = 0;
    for (int x = 0; x < BC_COLUMNS; x += 8) {
        unsigned lamp = x < 320 ? WHITE : x < 416 ? AMBER : ORANGE;
        u32 on = x < level || (top && x <= top && top < x + 8);
        box(WAVE_X + x, y, 6, 10, on ? lamp : PANEL);
    }
    if (set.threshold_mode) { int x = WAVE_X + meter_at(set.threshold); box(x - 1, y - 4, 3, 18, WHITE); box(x - 4, y - 4, 9, 3, WHITE); }
}

static const char* monitor_word(unsigned* colour) {       // how the input is heard, and why not
    u32 m = monitoring();
    *colour = m == (u32)BC_MON_SILENT ? GREY : m == (u32)BC_MON_SPEAKER ? ORANGE : AMBER;
    if (m != (u32)BC_MON_SILENT && m != (u32)BC_MON_OWN && !op1f_stage(&op1f_card_butcher, ASK_MONITOR)) { *colour = ORANGE; return "MONITOR: NO ROOM"; }
    if (m == (u32)BC_MON_HEARD) return "MONITOR LIVE";
    if (m == (u32)BC_MON_KEY) return "LIVE BY INPUT KEY";
    if (m == (u32)BC_MON_OWN) return "YOU HEAR IT ALREADY";
    if (m == (u32)BC_MON_SPEAKER) return "PLUG IN HEADPHONES";
    return mon_mode == (u32)BC_MON_OFF ? "MONITOR OFF" : mon_mode == (u32)BC_MON_ON ? "MONITOR ON" : "MONITOR AUTO";
}

static void paint_record(const char* trouble, u32 ms, u32 shifted) {
    static const char* const PRE_NAMES[4] = {"OFF", "100 MS", "250 MS", "500 MS"};
    static const char* const MONITORS[3] = {"OFF", "AUTO", "ON"};
    char t[24], d[24], l[24];
    u32 state = rec.state, busy = state != (u32)BC_IDLE, armed = state == (u32)BC_ARMED, recording = state == (u32)BC_RECORDING || state == (u32)BC_SETTLING;
    const BcSample* s = busy ? &rec.s[rec.target] : sample();
    // the state, the length, the source and what is heard, readable from a step away
    if (recording) plate(6, 25, 468, 42, ORANGE);
    else if (armed) plate(6, 25, 468, 42, ms >> 8 & 1u ? CHOSEN : PANEL);
    unsigned ink = recording ? BLACK : armed ? ORANGE : s ? WHITE : DIM, heard;
    put_time(t, s && !armed ? s->blocks * (u32)BC_FRAMES : 0u, 2, "");
    text(14, 29, armed ? "ARMED" : t, ink, LARGE);
    const char* word = recording ? "RECORDING" : armed ? "WAITING FOR SOUND" : s ? (s->full ? "SECONDS, FULL" : "SECONDS") : rec.loading && !lift.job ? "LOADING" : "EMPTY";
    const char* monitor = monitor_word(&heard);
    text(150, 28, word, recording ? BLACK : armed ? ORANGE : GREY);
    text(150, 48, monitor, recording ? BLACK : heard);
    text_right(466, 28, source_name(INPUT_SOURCE), recording ? BLACK : WHITE);
    if (recording) text_right(466, 48, put_time(l, ((u32)BC_BLOCKS - s->blocks) * (u32)BC_FRAMES, 1, " LEFT"), BLACK);
    paint_meter(72);
    if (!s && !busy) {
        wordmark(87);
        if (rec.loading && !lift.job) line("READING YOUR LAST SAMPLE");
        else if (trouble) line(trouble, ORANGE);
        else if (shifted) line(SHIFT_HELD, WHITE);
        else hints(CLICK_BLUE " RECORD, OR [DROP] WHAT YOU LIFTED", "PICK THE SOURCE ON THE [INPUT] SCREEN", "HOLD [HELP] FOR A GUIDE TO ANY PAGE");
    } else {
        ground(88, 51);
        if (!armed) {
            u32 frames = ready_blocks(s) * (u32)BC_FRAMES;
            BcView all = {0, 0, 0, 0};
            if (frames) {
                parts(recording ? PART_REC : PART_OUT);
                if (!recording) mark_part(s, &all, s->start, s->end, PART_CHOSEN);
                paint_wave(s, frames, 0, frames, 113, 23);
            }
            if (!busy && frames) paint_playheads(s, &all, 88, 51);
            if (recording) box(WAVE_X, 136, (int)bc_div(s->blocks * (u32)BC_COLUMNS, BC_BLOCKS), 3, WHITE);   // of the 60 seconds
        }
    }
    if (asked == (u32)ASKED_RECORD) {
        question("RECORD A NEW TAKE?", rec.s[1].pcm ? "THIS TAKE STAYS AS YOUR LAST TAKE" : "THIS TAKE IS LOST", set.threshold_mode ? "ARM" : "RECORD");
        return;
    }
    if (s || busy) {
        if (trouble || busy) ui.notice = 0;
        if (trouble) line(trouble, ORANGE);
        else if (recording) line(s->blocks > 37000u ? "ENDS BY ITSELF AT 60 SECONDS" : sample() ? "YOUR LAST TAKE IS SAFE" : "UP TO 60 SECONDS", WHITE);
        else if (armed) line("STARTS WHEN THE SOUND PASSES THE LINE", WHITE);
        else if (shifted) line(SHIFT_HELD, WHITE);
        else hints("KEYS PLAY IT.  NEXT: [T1] TRIM", rec.s[rec.current ^ 1u].frames ? CLICK_WHITE " SWAP: BACK TO YOUR LAST TAKE" : CLICK_BLUE " RECORD KEEPS THIS AS LAST TAKE", "[DROP] BRINGS IN WHAT YOU LIFTED");
    }
    u32 by_sound = set.threshold_mode, swap = !busy && !rec.loading && rec.current < 2u && rec.s[rec.current ^ 1u].frames, none = busy ? 1u : 0u;
    const Knob k[4] = {{"MONITOR", MONITORS[mon_mode], recording ? "STOP" : armed ? "START NOW" : by_sound ? "ARM" : "RECORD", rec.loading ? 2u : 0u},
                       {"START", by_sound ? "BY SOUND" : "BY HAND", 0, none},
                       {"START AT", by_sound ? put_signed(d, set.threshold, " DB") : "-", busy ? 0 : "SWAP", (by_sound && !recording ? 0u : 1u) | (swap ? 0u : 2u)},
                       {"PRE-ROLL", by_sound ? PRE_NAMES[set.pre] : "-", "CANCEL", (by_sound && !busy ? 0u : 1u) | (busy ? 0u : 2u)}};
    const Knob f[4] = {{"MONITOR", put_signed(t, mon_level, " DB")}, {}, {}, {}};
    knobs(shifted && !busy ? f : k);
}

static const char* put_zoom(char* t) { t[0] = 'X'; add(t, put(t, 1, 1u << ui.look.zoom, 1), ""); return t; }

static void paint_trim(const BcSample* s, u32 shifted) {
    char a[24], b[24], c[24], d[24], l[64];
    u32 start = s->start, end = s->end, whole = bc_is_whole(s);
    const BcView* v = &ui.look;
    if (asked == (u32)ASKED_TRUNCATE) {
        add(l, add(l, add(l, 0, "TRUNCATE TO "), put_time(a, end - start, 3)), "?");
        question(l, "THE FULL TAKE STAYS AS YOUR LAST TAKE", "TRUNCATE", lost_word());
        return;
    }
    static u32 known[4];                                  // the region's peak, looked for again only when the region is another one
    if ((shifted || asked) && (known[0] != s->number || known[1] != start || known[2] != end)) { known[0] = s->number; known[1] = start; known[2] = end; known[3] = bc_region_peak(s); }
    if (asked == (u32)ASKED_NORMAL) {
        add(l, add(l, 0, put_signed(a, -1 - near_db(known[3]), " DB")), ".  THE ORIGINAL STAYS AS LAST TAKE");
        question("NORMALIZE TO -1 DB?", l, "NORMALIZE", lost_word());
        return;
    }
    enum { TALL = WAVE_TALL - 11 };                       // under it a ruler: where each key starts
    ground(WAVE_Y, TALL);
    parts(PART_OUT);
    mark_part(s, v, start, end, PART_CHOSEN);
    u32 sounds = engine.v[engine.struck & 7u].sounding && engine.v[engine.struck & 7u].trial && engine.v[engine.struck & 7u].number == s->number;
    if (sounds) mark_part(s, v, engine.trial_at, end, PART_PLAYS);
    paint_wave(s, s->frames, v->view, bc_span(s->frames, v->zoom), WAVE_Y + (TALL >> 1), (TALL >> 1) - 2);
    for (u32 k = 0; k < 24u; ++k) {                       // the last four keys longer
        int x = bc_column(v, s->frames, bc_trial_at(start, end, k));
        u32 last = k >= (u32)BC_TRIAL_STEPS, on = sounds && engine.trial_key == k;
        if (x >= 0) box(WAVE_X + x - (on ? 1 : 0), WAVE_Y + TALL + 2, on ? 4 : 2, on || last ? 9 : 4, on ? AMBER : last ? WHITE : TAN);
    }
    marker(s, v, start, WAVE_Y, TALL, TAN, 1, "START");
    marker(s, v, end, WAVE_Y, TALL, WHITE, 0, "END");
    paint_playheads(s, v, WAVE_Y, TALL);
    paint_place(s, v, start, end);
    if (working()) { ui.notice = 0; line(shorter.on ? "TRUNCATING" : work.on == (u32)BC_DO_LEVEL ? "BRINGING IT TO ITS LEVEL" : "NORMALIZING", AMBER); }
    else {
        static const char* const LAST[4] = {"LAST 4 SECONDS", "LAST 2 SECONDS", "LAST SECOND", "LAST HALF SECOND"};
        if (sounds) {
            u32 k = engine.trial_key, n = add(l, 0, "KEY ");
            key_name(l + n, k);
            while (l[n]) ++n;
            n = add(l, n, ":  ");
            if (engine.trial_at <= start) add(l, n, "ALL OF IT"); else if (k >= (u32)BC_TRIAL_STEPS) add(l, n, LAST[k - (u32)BC_TRIAL_STEPS]); else add(l, add(l, n, "FROM "), put_time(a, engine.trial_at, 3));
            text(WAVE_X, LINE_Y, l, AMBER);
        } else {
            if (shifted) { add(l, add(l, 0, "[SHIFT] HELD.  ITS PEAK IS "), known[3] < (u32)BC_PEAK_LEAST ? "SILENCE" : put_signed(a, near_db(known[3]), " DB")); line(l, WHITE); }
            else {
                add(l, add(l, 0, put_time(a, end - start, 3)), ": KEYS PLAY ITS START, LAST 4 ITS END");
                hints(l, whole ? "NEXT: [T2] CHOP IT" : CLICK_TAN " TRUNCATE KEEPS ONLY WHAT IS LIT", "HOLD [SHIFT]: FINE STEPS, NORMALIZE");
            }
        }
    }
    u32 busy = working() ? 3u : 0u;
    const Knob k[4] = {{"ZOOM", put_zoom(a), v->marker ? "SEE START" : "SEE END", busy}, {"START", put_time(b, start, 3), "TRUNCATE", whole ? 2u : busy}, {"END", put_time(c, end, 3), "UNTRIM", whole ? 2u : busy},
                       {"LEVEL", put_signed(d, play.master, " DB"), undo_word(s), undo_off(s) | busy}};
    const Knob f[4] = {{"SCROLL", v->zoom ? "<  >" : "ALL SEEN", 0, v->zoom ? 0u : 1u}, {"FINE", b, "NORMALIZE", busy}, {"FINE", c, 0, 0}, {"LEVEL", d, 0, 0}};
    knobs(shifted ? f : k);
}

static void paint_color(const BcSample* s, u32 shifted) {
    static const char* const NAMES[BC_COLORS + 1] = {"CLEAN", "SP1200", "MPC60", "S950", "DIRTY"};
    static const char* const WHAT[BC_COLORS + 1] = {"AS IT WAS RECORDED. NOTHING IS TOUCHED", "12 BIT, 26 KHZ, RAW STEPS: GRIT AND CRUNCH", "12 BIT, 40 KHZ, WARM LOW END: PUNCH",
                                                    "12 BIT, 20 KHZ, STEEP FILTER: DARK", "8 BIT, 13 KHZ, HARD DRIVE: RUINED"};
    char a[24], d[24], l[64];
    u32 which = tone.which, whole = bc_is_whole(s);
    if (asked == (u32)ASKED_COLOR) {
        add(l, add(l, add(l, 0, "WRITE "), NAMES[which]), " INTO IT?");
        question(l, "THE ORIGINAL STAYS AS YOUR LAST TAKE", "APPLY", lost_word());
        return;
    }
    BcView all = {0, 0, 0, 0};
    paint_chops(s, &all, WAVE_Y, 44, 0);
    paint_playheads(s, &all, WAVE_Y, 44);
    for (u32 k = 0; k <= (u32)BC_COLORS; ++k) {
        int x = 6 + (int)k * 94;
        plate(x, 75, 92, 24, k == which ? BLUE : PANEL);
        text_middle(x + 46, 79, NAMES[k], k == which ? BLACK : GREY);
    }
    text(WAVE_X, 104, WHAT[which], WHITE);
    for (u32 k = 0; k < (u32)BC_COLOR_STEPS; ++k) box(WAVE_X + (int)k * 23, 126, 19, 9, which && k < tone.amount ? (tone.dry ? DIM : TAN) : PANEL);
    const BcVoice* v = &engine.v[engine.struck & 7u];
    if (work.on) { ui.notice = 0; line(percent(l, work.again ? "TURNING IT DOWN TO FIT. " : "WRITING THE COLOR. "), AMBER); }
    else if (v->sounding && v->trial == 2u && !ui.notice) {
        u32 n = add(l, 0, "KEY ");
        key_name(l + n, engine.trial_key);
        while (l[n]) ++n;
        add(l, add(l, n, ":  "), which && !tone.dry ? NAMES[which] : "ORIGINAL");
        text(WAVE_X, LINE_Y, l, AMBER);
    } else if (shifted) line(SHIFT_EMPTY, WHITE);
    else if (!which) hints(TURN_BLUE " PICK A COLOR, THEN PLAY THE KEYS", "ONLY " CLICK_BLUE " APPLY WRITES IT IN. TRY ALL");
    else hints("PLAY KEYS TO HEAR IT. " CLICK_BLUE " WRITES IT IN", CLICK_WHITE " COMPARE WITH THE ORIGINAL", whole || s->sheet.count ? "HEARD AT THE RECORDED PITCH" : "KEYS PLAY THE TRIMMED PART");
    u32 busy = work.on ? 3u : 0u, off = which ? busy : 3u;
    const Knob k[4] = {{"COLOR", NAMES[which], "APPLY", which ? busy : 2u}, {"AMOUNT", which ? put_number(a, tone.amount * 5u, "%") : "-", 0, off}, {"LISTEN", which && !tone.dry ? "COLORED" : "ORIGINAL", "COMPARE", off},
                       {"LEVEL", put_signed(d, play.master, " DB"), undo_word(s), undo_off(s) | busy}};
    const Knob f[4] = {{}, {}, {}, {"LEVEL", d}};
    knobs(shifted ? f : k);
}

static void paint_chop(const BcSample* s, u32 shifted) {
    static const char* const WAYS[3] = {"EQUAL", "AT HITS", "BY EAR"};
    char a[24], b[24], c[24], d[24], l[64];
    const BcSheet* h = &s->sheet;
    const BcView* v = &ui.look;
    u32 count = h->count, start, end, lazy = engine.lazy;
    bc_region(s, h->selected, &start, &end);
    if (lazy == (u32)BC_LAZY_ARMED || lazy == (u32)BC_LAZY_RUNS) {   // nothing but the sound and the cuts that are tapped
        ground(WAVE_Y, WAVE_TALL);
        parts(PART_OUT);
        mark_part(s, v, s->start, s->end, PART_CHOSEN);
        paint_wave(s, s->frames, v->view, bc_span(s->frames, v->zoom), WAVE_Y + (WAVE_TALL >> 1), (WAVE_TALL >> 1) - 2);
        u32 cuts = lazy == (u32)BC_LAZY_RUNS ? engine.marks : 0u;
        for (u32 k = 0; k < cuts; ++k) { int x = bc_column(v, s->frames, engine.mark[k]); if (x >= 0) box(WAVE_X + x, WAVE_Y, 3, WAVE_TALL, TAN); }
        paint_playheads(s, v, WAVE_Y, WAVE_TALL);
        ui.notice = 0;
        line(lazy == (u32)BC_LAZY_ARMED ? "TAP ANY KEY: THE SAMPLE STARTS" : "TAP ANY KEY WHERE YOU WANT A CUT", WHITE);
        put_number(b, cuts, cuts == 1u ? " CUT" : " CUTS");
        const Knob k[4] = {{"ZOOM", put_zoom(a), "DONE", 0}, {"SLICE", WAYS[BY_EAR], 0, lazy == (u32)BC_LAZY_RUNS}, {"TAPPED", b, 0, 1}, {0, 0, "CANCEL", 0}};
        knobs(k);
        return;
    }
    paint_chops(s, v, WAVE_Y, WAVE_TALL, 1);
    paint_playheads(s, v, WAVE_Y, WAVE_TALL);
    paint_place(s, v, start, end);
    if (ui.slicing) {
        hints("KEYS PLAY THE SLICES.  " CLICK_BLUE " KEEPS THEM", TURN_TAN " BY EQUAL PARTS, AT HITS, OR BY EAR");
        const Knob k[4] = {{"ZOOM", put_zoom(a), "KEEP", 0}, {"SLICE", WAYS[ui.method], 0, 0}, {"INTO", put_number(c, ui.pieces, " CHOPS"), 0, 0}, {0, 0, "CANCEL", 0}};
        const Knob f[4] = {{"SCROLL", v->zoom ? "<  >" : "ALL SEEN", 0, v->zoom ? 0u : 1u}, {}, {}, {}};
        knobs(shifted ? f : k);
        return;
    }
    if (count) add(l, add(l, add(l, 0, put_place(b, h)), "   "), put_time(d, end - start, 3));
    if (shifted) line(SHIFT_HELD, WHITE);
    else if (count) hints(l, "KEYS CHOOSE AND PLAY.  [T3] EDIT THIS ONE", "HOLD [SHIFT]: FINE STEPS, SNAP");
    else hints(CLICK_TAN " SLICE IT, OR " CLICK_BLUE " CUT IT YOURSELF", "A CUT FALLS WHERE THE SAMPLE PLAYS", "NEXT: [T2] COLOR");
    u32 n = put(c, 0, h->selected + 1u, 1);
    c[n++] = '/';
    c[put(c, n, count, 1)] = 0;
    const Knob k[4] = {{"ZOOM", put_zoom(a), "CUT HERE", 0}, {"START", put_time(b, start, 3), "SLICE", 0}, {"CHOP", count ? c : "NONE", "JOIN PREV", count ? 0u : 3u}, {"END", put_time(d, end, 3), undo_word(s), undo_off(s)}};
    const Knob f[4] = {{"SCROLL", v->zoom ? "<  >" : "ALL SEEN", set.snap ? "SNAP IS ON" : "SNAP IS OFF", v->zoom ? 0u : 1u}, {"FINE", b}, {}, {"FINE", d}};
    knobs(shifted ? f : k);
}

// All twelve settings of the chosen chop: the knobs have one row, in the strip; the other two stand above it, dark, the
// one that T3 brings down next right over the strip.
static void paint_edit(const BcSample* s, u32 shifted) {
    static const char* const FILTERS[4] = {"OFF", "LOW", "HIGH", "BAND"};
    static const char* const NAMES[3][4] = {{"PITCH", "FINE", "VOLUME", "PAN"}, {"ATTACK", "START", "END", "RELEASE"}, {"FILTER", "CUTOFF", "RESO", "CHOKE"}};
    char t[3][4][24], l[48];
    const BcSheet* h = &s->sheet;
    const BcChop* c = &h->c[h->selected];
    u32 start, end, row = ui.row;
    bc_region(s, h->selected, &start, &end);
    // which chop, and its two switches in words
    int x = WAVE_X;
    if (ui.notice) x = text(x, 26, ui.notice, ui.notice_bad ? ORANGE : WHITE);
    else {
        x = text(x, 26, put_place(l, h), TAN) + 14;
        x = text(x, 26, c->mode ? "ONE SHOT" : "GATED", c->mode ? WHITE : ORANGE) + 12;
        if (c->reverse) x = text(x, 26, "REVERSED", ORANGE);
    }
    disk_word(472, 26, 472 - x - 8);
    ground(46, 36);
    parts(playing(s) >> h->selected & 1u ? PART_PLAYS : PART_CHOSEN);
    paint_wave(s, s->frames, start, end - start, 64, 16);
    u32 step = bc_div((end - start) << 8, BC_COLUMNS) + 1u;
    for (u32 k = 0; k < (u32)BC_VOICES; ++k) {
        const BcVoice* o = &engine.v[k];
        if (o->sounding && o->number == s->number && (u32)o->at >= start && (u32)o->at < end) box(WAVE_X + (int)bc_div(((u32)o->at - start) << 8, step), 46, 2, 36, AMBER);
    }
    put_signed(t[0][0], c->semis, " ST");
    put_signed(t[0][1], c->cents, " CT");
    put_signed(t[0][2], c->level, " DB");
    if (c->pan) put_number(t[0][3], (u32)(c->pan < 0 ? -c->pan : c->pan), c->pan < 0 ? " LEFT" : " RIGHT"); else add(t[0][3], 0, "CENTRE");
    put_number(t[1][0], BC_MS[c->attack], " MS");
    put_time(t[1][1], start, 3);
    put_time(t[1][2], end, 3);
    put_number(t[1][3], BC_MS[c->release], " MS");
    add(t[2][0], 0, FILTERS[c->filter & 3]);
    if (c->filter) { put_number(t[2][1], BC_HERTZ[c->cutoff], " HZ"); put_number(t[2][2], c->reso, ""); } else { add(t[2][1], 0, "-"); add(t[2][2], 0, "-"); }
    if (c->choke) add(t[2][3], put(t[2][3], add(t[2][3], 0, "GROUP "), c->choke, 1), ""); else add(t[2][3], 0, "NONE");
    for (u32 up = 2; up; --up) {                          // the row after the next one, then the next one
        u32 r = row + up > 2u ? row + up - 3u : row + up;
        int y = up == 2u ? 85 : 124;
        for (int n = 0; n < 4; ++n) {
            int x = 3 + n * STRIP_WIDE;
            box(x, y, STRIP_WIDE - 2, 37, GROUND);
            box(x, y, STRIP_WIDE - 2, 1, EDGE);
            text(x + 25, y + 4, NAMES[r][n], DIM, TINY);
            text(x + 25, y + 18, t[r][n], GREY);
        }
        if (up == 1u) key_sign(450, y + 3, "T3]", TINY);
    }
    u32 off = undo_off(s), only = h->count ? 0u : 2u;
    const char *from = shifted && row == 1u ? "FINE" : NAMES[row][1], *until = shifted && row == 1u ? "FINE" : NAMES[row][2];
    Knob k[4] = {{NAMES[row][0], t[row][0], "COPY ALL", only}, {from, t[row][1], c->reverse ? "FORWARD" : "REVERSE", 0}, {until, t[row][2], c->mode ? "TO GATED" : "TO 1-SHOT", 0}, {NAMES[row][3], t[row][3], undo_word(s), off}};
    if (row == 2u && !c->filter) k[2].off |= 1u;          // CUTOFF switches the filter on by itself, RESO waits for it
    if (row == 1u && c->mode) k[3].off |= 1u;             // a one shot is never let go
    if (shifted) for (u32 n = 0; n < 4u; ++n) k[n].click = 0;
    knobs(k);
}

static void paint_play(const BcSample* s, u32 shifted) {
    static const unsigned char PLACE[12] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12};   // twice the white key's place; odd: the black one after it
    char a[24], d[24], t[24];
    const BcSheet* h = &s->sheet;
    BcView all = {0, 0, 0, 0};
    u32 lit = 0, notes = play.chromatic, state = rec.inner ? rec.state : (u32)BC_IDLE, armed = state == (u32)BC_ARMED;
    if (asked == (u32)ASKED_RESAMPLE) { question("RECORD YOUR PLAYING?", "THE SOURCE STAYS AS YOUR LAST TAKE", "READY", lost_word()); return; }
    if (state != (u32)BC_IDLE) {                          // a performance is taken: the band says so, the keys stay
        const BcSample* o = &rec.s[rec.target];
        plate(6, 25, 468, 36, armed ? CHOSEN : ORANGE);
        text(16, 33, armed ? "READY: PLAY A KEY TO START" : "RESAMPLING", armed ? ORANGE : BLACK, MIDDLE);
        if (!armed) {
            text(232, 33, put_time(a, o->blocks * (u32)BC_FRAMES, 1), BLACK, MIDDLE);
            text_right(466, 35, put_time(a, ((u32)BC_BLOCKS - o->blocks) * (u32)BC_FRAMES, 1, " LEFT"), BLACK);
        }
    } else {
        paint_chops(s, &all, WAVE_Y, 34, 0);
        paint_playheads(s, &all, WAVE_Y, 34);
    }
    for (u32 k = 0; k < (u32)BC_VOICES; ++k) if (engine.v[k].sounding && engine.v[k].key < 24u) lit |= 1u << engine.v[k].key;
    for (u32 black = 0; black < 2u; ++black) for (u32 k = 0; k < 24u; ++k) {   // the keyboard: its white keys, then the black ones over them
        u32 in = k < 12u ? k : k - 12u, place = PLACE[in] + (k < 12u ? 0u : 14u);
        if ((place & 1u) != black) continue;
        int x = 16 + (int)(place >> 1) * 32 + (black ? 19 : 0), w = black ? 26 : 30, y = 64, tall = black ? 41 : 75;
        u32 has = notes || !h->count || k < h->count, on = lit >> k & 1u, chosen = notes ? k == (u32)BC_ROOT : h->count && k == h->selected;
        if (black) box(x - 2, y, w + 4, tall + 2, GROUND);
        box(x, y, w, tall, on ? AMBER : chosen ? TAN : has ? (black ? DIM : GREY) : PANEL);
        if (!has) continue;
        if (notes) { int by = (int)k - BC_ROOT; if (by < 0) put_signed(t, by, ""); else put_number(t, (u32)by, ""); } else if (h->count) put_number(t, k + 1u, ""); else t[0] = 0;
        if (t[0]) text_middle(x + (w >> 1), black ? y + 22 : y + 55, t, black && !on && !chosen ? WHITE : BLACK);
    }
    const char* how = !h->count ? "ALL KEYS PLAY THE WHOLE SAMPLE" : notes ? "THE CHOSEN CHOP ON EVERY KEY" : play.mono ? "A NEW CHOP CUTS OFF THE ONE BEFORE" : "CHOPS PLAY OVER EACH OTHER";
    if (armed) line("IT TAKES BUTCHER ALONE: NO TAPE, NO INPUT", WHITE);
    else if (state != (u32)BC_IDLE) line("PLAY ON. YOUR SOURCE IS SAFE", WHITE);
    else if (shifted) line(SHIFT_EMPTY, WHITE);
    else hints(how, CLICK_WHITE " RESAMPLE: YOUR PLAYING, A NEW TAKE", "[T4] PROJECTS: SAVE YOUR WORK");
    u32 busy = state != (u32)BC_IDLE;
    const Knob k[4] = {{"KEYS", notes ? "NOTES" : "CHOPS", busy ? (armed ? "START NOW" : "STOP") : "PROJECTS", 0}, {"VOICES", play.mono ? "MONO" : "POLY", play.velocity ? "VEL IS ON" : "VEL IS OFF", busy ? 2u : 0u},
                       {"OCTAVE", notes ? put_signed(a, play.octave, "") : "-", "RESAMPLE", (notes ? 0u : 1u) | (busy ? 2u : 0u)}, {"LEVEL", put_signed(d, play.master, " DB"), busy ? "CANCEL" : "STOP ALL", 0}};
    const Knob f[4] = {{}, {}, {}, {"LEVEL", d}};
    knobs(shifted && !busy ? f : k);
}

static void paint_projects(u32 shifted) {
    char t[48];
    if (asked == (u32)ASKED_LOAD) { question("LOAD THIS PROJECT?", ui.project_is && !ui.project_changed ? "WHAT YOU HAVE IS A SAVED PROJECT" : "WHAT YOU HAVE IS IN NO PROJECT YET", "LOAD"); return; }
    if (asked == (u32)ASKED_OVER) { question("REPLACE THIS PROJECT?", "ITS OLD CONTENT IS LOST", "REPLACE"); return; }
    if (asked == (u32)ASKED_DELETE) { question("DELETE THIS PROJECT?", "IT CANNOT BE UNDONE", "DELETE"); return; }
    u32 first = ui.project < 3u ? 0u : ui.project > (u32)BC_PROJECTS - 4u ? (u32)BC_PROJECTS - 6u : ui.project - 3u, there = store.projects[ui.project].audio;
    for (u32 n = 0; n < 6u; ++n) {
        u32 k = first + n, here = k == ui.project;
        int y = 26 + (int)n * 19;
        box(6, y - 1, 460, 18, here ? EDGE : n & 1u ? GROUND : PANEL);
        if (here) box(6, y - 1, 4, 18, BLUE);
        add(t, put(t, 0, k + 1u, 2), "");
        text(16, y, t, here ? BLUE : GREY);
        if (!store.projects[k].audio) { text(54, y, "EMPTY", here ? GREY : DIM); continue; }
        text(54, y, put_time(t, store.projects[k].frames, 1), here ? WHITE : GREY);
        text(130, y, store.projects[k].count ? put_number(t, store.projects[k].count, " CHOPS") : "NO CHOPS", here ? WHITE : GREY);
        if (ui.project_is == k + 1u) text_right(460, y, ui.project_changed ? "YOU ARE HERE, CHANGED" : "YOU ARE HERE", ui.project_changed ? ORANGE : AMBER);
    }
    box(470, 25, 4, 113, PANEL);                          // where the list stands
    box(470, 25 + (int)first * 5, 4, 29, GREY);
    u32 waits = project_busy() && (tape_runs || !ui.quiet);
    if (store.want_save) line(waits ? "WAITS UNTIL THE TAPE AND NOTES STOP" : "SAVING THE PROJECT");
    else if (store.want_load || (rec.loading && !lift.job)) line(waits ? "WAITS UNTIL THE TAPE AND NOTES STOP" : "LOADING THE PROJECT");
    else if (shifted) line(SHIFT_HELD, WHITE);
    else if (!sample()) hints("LOAD A PROJECT, OR [T1] TO RECORD");
    else hints(ui.project_is ? (ui.project_changed ? "CHANGED SINCE YOU SAVED IT" : "THIS PROJECT IS UP TO DATE") : "THIS SAMPLE IS IN NO PROJECT YET", TURN_BLUE " PICK A PLACE, " CLICK_WHITE " SAVE THERE");
    add(t, put(t, 0, ui.project + 1u, 2), "");
    u32 busy = project_busy();
    const Knob k[4] = {{"PROJECT", t, "LOAD", there && !busy ? 0u : 2u}, {0, 0, "DELETE", there && !busy ? 0u : 2u}, {0, 0, there ? "REPLACE" : "SAVE HERE", sample() && !busy ? 0u : 2u}, {0, 0, "BACK", 0}};
    const Knob f[4] = {{"BY EIGHT", t}, {}, {}, {}};
    knobs(shifted ? f : k);
}

#include "butcher_help.h"

static void paint_page(const char* trouble, u32 ms, u32 shifted) {
    drawn = 0;
    type_ready();
    const BcSample* s = sample();
    u32 v = view;
    box(0, 0, 480, 224, GROUND);
    if (help) { paint_help(); return; }
    header(shifted);
    if (asked == (u32)ASKED_DROP) question("DROP YOUR LIFT HERE?", s ? "THIS TAKE STAYS AS YOUR LAST TAKE" : "IT OPENS ON TRIM", "DROP", s ? lost_word() : 0);
    else if (v == (u32)VIEW_PROJECTS) paint_projects(shifted);
    else if (v == (u32)VIEW_RECORD || !s) paint_record(trouble, ms, shifted);
    else if (v == (u32)VIEW_TRIM) paint_trim(s, shifted);
    else if (v == (u32)VIEW_CHOP) paint_chop(s, shifted);
    else if (v == (u32)VIEW_COLOR) paint_color(s, shifted);
    else if (v == (u32)VIEW_EDIT) paint_edit(s, shifted);
    else paint_play(s, shifted);
}
