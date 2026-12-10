// BUTCHER: a sampler that records the unit's live input straight into memory of its own, with no tape and no lift or
// drop, cuts it into up to 24 chops on the keys, plays them, and keeps it all on the unit's disk. What it is made of and
// its controls: README.md. What it rests on: NOTES.md.
//
// It changes no place of the firmware. The input arrives as one block of 64 frames, 32-bit words, left and right in
// turn, which the firmware fills at the start of every audio block for the source chosen on its own input screen,
// whether or not the input key is open. This pack's sound stage only listens: it runs at the end of the same audio
// block and copies that input. The drum engine `butcher` plays the sample.
//
// The seven addresses below are only ever read. They belong to OS 1.7.3. INPUT_BLOCK, INPUT_SOURCE, INPUT_ROUTE and
// SPEAKER_ON are
// also read by the published pack `loopback` (seajaysec/loopback-op1f, MIT); all were checked again here in an owner's
// own firmware file (NOTES.md).

#include "build_r6e_card.h"
#include "butcher_tables.h"
#include "butcher_drop.h"
#include "butcher_process.h"
#include "butcher_monitor.h"
#include "butcher_type.h"

#ifndef OP1F_HOST                                         // the host test puts its own variables here
#define INPUT_BLOCK ((const int*)0x119025a0u)             // 128 words: 64 frames, left and right in turn
#define INPUT_ROUTE (*(volatile const u32*)0x11902e44u)   // 0 while the unit's input key has the input in the mix
#define SPEAKER_ON (*(volatile const unsigned char*)0x8400dec9u)   // 0 while a cable in the output silences the speaker
#define INPUT_SOURCE (*(volatile const u32*)0x11902e48u)  // 0 microphone, 1 line, 2 radio, 3 USB, 4 what you hear
#define LINE_STEREO (*(volatile const unsigned char*)0x11902e4cu)
#define INPUT_SAFETY (*(volatile const u32*)0x84c9b16cu)  // the setting SYSTEM, INPUT: 1 instant, else delayed
#define INPUT_ARMED (*(volatile const unsigned char*)0x84c9b170u)  // delayed: not 0 once the input was turned on this session
#endif

enum { ASK_ONE = 0, ASK_TWO = 1, ASK_WORK = 2, ASK_STAGE = 3, ASK_MONITOR = 4, ASK_ENGINE = 5 };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_4 = 40, BLOCK_LEVEL_6 = 36 };
enum { KEY_HELP = 0, KEY_T1 = 6, KEY_T4 = 9, KEY_DROP = 11, KEY_BLUE = 54, KEY_TAN = 55, KEY_WHITE = 56, KEY_ORANGE = 57, SHIFTED = 128 };
// The controls in a sentence, as the pages paint them (butcher_pages.h): a click on a knob, a turn; [T1] is a key.
#define CLICK_BLUE "\001"
#define CLICK_TAN "\002"
#define CLICK_WHITE "\003"
#define CLICK_ORANGE "\004"
#define TURN_BLUE "\005"
#define TURN_TAN "\006"
#define TURN_WHITE "\007"
enum { BLUE_KNOB = 0, TAN_KNOB = 1, WHITE_KNOB = 2, ORANGE_KNOB = 3, FINE = 4 };
enum { VIEW_RECORD = 0, VIEW_TRIM = 1, VIEW_CHOP = 2, VIEW_EDIT = 3, VIEW_PLAY = 4, VIEW_PROJECTS = 5, VIEW_COLOR = 6 };
enum { ASKED_NOTHING = 0, ASKED_RECORD = 1, ASKED_LOAD = 2, ASKED_OVER = 3, ASKED_DELETE = 4, ASKED_TRUNCATE = 5, ASKED_DROP = 6, ASKED_COLOR = 7, ASKED_NORMAL = 8, ASKED_RESAMPLE = 9 };
enum { BY_EQUAL = 0, BY_HITS = 1, BY_EAR = 2 };
enum { THRESHOLD_HIGH = -3 };

extern "C" const Op1fCard op1f_card_butcher OP1F_NAMED("op1f_card_butcher");
static const char LOG_FILE[] = "../src/main/butcher.cpp";

static BcRecorder rec;
static BcEngine engine;
static BcPlay play;
static BcStore store;
static BcSettings set = {0, 2, 1, -36};
static BcTruncate shorter;
static BcDrop lift;
static BcProcess work;
static struct { u32 was, is, kind; } pair;                // the last recording made from another one: their numbers, BC_DO_*, or PAIR_*
static struct { u32 which, amount, dry, applied; } tone = {0, BC_COLOR_STEPS, 0, 0};   // the COLOR page: 0 clean or a colour, 1 to 20; the original is heard; the colour last written
enum { PAIR_TRUNCATED = 8, PAIR_PERFORMED = 9 };
static volatile u32 stage_blocks, tape_runs;
static volatile u32 mon_mode = BC_MON_AUTO, mon_page;     // the display's: how the input is heard; the RECORD page is up
static volatile int mon_level;

// ---------------------------------------------------------------- the audio thread

extern "C" void butcher_tap(const Op1fBlock* now) OP1F_NAMED("butcher_tap");
extern "C" void butcher_tap(const Op1fBlock* now) {
    tape_runs = now->playing;
    if (now->bytes < (u32)BLOCK_LEVEL_6 || now->frames != (u32)BC_FRAMES || rec.s[0].pcm == 0) return;
    stage_blocks = stage_blocks + 1u;
    bc_commands(&rec);
    if (rec.inner && rec.state != (u32)BC_IDLE) {         // a performance: what the voices played in this block, and nothing else of the unit
        bc_tap(&rec, engine.bus, engine.bus + 1, 2);
        for (u32 k = 0; k < 2u * BC_FRAMES; ++k) engine.bus[k] = 0;
    } else if (INPUT_SOURCE < 4u) bc_tap(&rec, INPUT_BLOCK, INPUT_BLOCK + 1, 2);
    else bc_tap(&rec, now->left, now->right, 1);          // what you hear: the unit's own mix, resampled
    engine.taps = rec.inner && rec.state != (u32)BC_IDLE;
}

static u32 monitoring() { return bc_mon(mon_mode, rec.inner ? (u32)BC_IDLE : rec.state, mon_page, INPUT_SOURCE, INPUT_ROUTE == 0u, SPEAKER_ON != 0); }

// The second stage, the only one that changes the sound: it adds the input to the final mix, or does nothing.
extern "C" void butcher_hear(const Op1fBlock* now) OP1F_NAMED("butcher_hear");
extern "C" void butcher_hear(const Op1fBlock* now) {
    static int gain;
    if (now->bytes < (u32)BLOCK_LEVEL_6 || now->frames != (u32)BC_FRAMES) return;
    int want = monitoring() == (u32)BC_MON_HEARD ? bc_mon_gain(mon_level) : 0;
    if (want == 0 && gain == 0) return;
    if (INPUT_SOURCE > 3u) { gain = 0; return; }          // the source was changed to the mix itself: at once
    bc_mon_add(now->left, now->right, INPUT_BLOCK, &gain, want);
}

extern "C" unsigned butcher_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("butcher_render");
extern "C" unsigned butcher_render(const Op1fDrumVoiceBlock* now) {
    u32 e = now->events;
    return bc_voice(&engine, &rec, &play, now->voice, now->key, now->velocity, e & (u32)OP1F_VOICE_BEGINS, e & (u32)OP1F_VOICE_ENDS,
                    e & (u32)OP1F_VOICE_CUT, e & (u32)OP1F_VOICE_FRESH, now->out);
}

// ---------------------------------------------------------------- the key thread

static volatile u32 view, asked, asks;                    // the display's: the page's view and its open question; asks made of the recorder
static volatile u32 clicks, click[16];                    // clicks for the display, in turn
static volatile int turned[8];                            // the knobs' turns in all, then those with shift

static void ask(u32 kind) {
    u32 n = asks + 1u;
    asks = n;
    rec.ask = n << 3 | kind;
}

// The drop, asked of the base from the event that says so: the only place it may be asked from.
static void drop_now() {
    engine.hush = engine.hush + 1u;
    bc_drop_asked(&lift, op1f_sample_drop(&op1f_card_butcher, ASK_ENGINE, lift.place));
}

// The recorder's own clicks act here at once; every other click is the display's.
static int record_click(u32 key) {
    u32 state = rec.state;
    if (state == (u32)BC_IDLE) {
        if (key != (u32)KEY_BLUE || rec.loading || (rec.current != (u32)BC_NONE && asked != (u32)ASKED_RECORD)) return 0;
        asked = ASKED_NOTHING;
        ask(set.threshold_mode ? BC_ASK_ARM : BC_ASK_RECORD);
        return 1;
    }
    if (key == (u32)KEY_ORANGE) ask(BC_ASK_CANCEL);
    else if (key == (u32)KEY_BLUE) ask(state == (u32)BC_RECORDING ? BC_ASK_STOP : BC_ASK_RECORD);   // armed: start now
    return 1;
}

static volatile u32 help, help_page;                      // HELP is held; its page

extern "C" int butcher_input(const Op1fInput* e) OP1F_NAMED("butcher_input");
extern "C" int butcher_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_4) return 0;
    if (e->key == (u32)KEY_HELP && e->what == (u32)OP1F_UP) { help = 0; return 0; }
    if (!e->mine) return 0;
    if (e->what == (u32)OP1F_TURN) {                      // every turn is kept from the kit under the page
        if (help) help_page = e->turn > 0 ? 1u : 0u;
        else if (e->key < 4u) { u32 k = e->key + (e->shift ? 4u : 0u); turned[k] = turned[k] + e->turn; }
        return 1;
    }
    u32 key = e->key, shifted = e->what == (u32)OP1F_DOWN_SHIFT;
    if (lift.mark && lift.job == (u32)BC_DROP_NONE && e->thread == (u32)OP1F_KEY_THREAD && op1f_sample_changed(&op1f_card_butcher, ASK_ENGINE, lift.place) != OP1F_BUSY) lift.mark = 0;
    if (key == (u32)KEY_HELP) {                           // held, as in the owner's other packs; with shift it is another pack's
        if (shifted) return 0;
        help_page = 0;
        help = 1;
        return 1;
    }
    if (key == (u32)KEY_DROP) {                           // down: room is made. Up: the unit drops; over a take, or with no room yet, it asks first
        if (shifted) return 0;
        if (e->what == (u32)OP1F_DOWN && !help && !lift.job) {
            if (bc_drop_ready(&lift, &rec)) { lift.held = 1; bc_drop_begin(&lift, &rec); }
            else if (rec.state == (u32)BC_IDLE) lift.error = lift.kit ? (int)OP1F_BUSY : (int)OP1F_FAILED;
        } else if (e->what == (u32)OP1F_UP && lift.held) {
            if (rec.current == (u32)BC_NONE && lift.job == (u32)BC_DROP_READY) drop_now(); else asked = ASKED_DROP;
            lift.held = 0;
        }
        return 1;
    }
    if (key >= (u32)KEY_T1 && key <= (u32)KEY_T4) {
        if (shifted) return 0;                            // the unit's own lists: engines, effects, LFOs
    } else if (key < (u32)KEY_BLUE || key > (u32)KEY_ORANGE) return 0;   // the notes go on to the drum, which plays us
    if ((e->what != (u32)OP1F_DOWN && !shifted) || help) return 1;       // nothing under the sheet changes
    if (asked == (u32)ASKED_DROP && key == (u32)KEY_BLUE) { if (lift.job == (u32)BC_DROP_READY) { asked = ASKED_NOTHING; drop_now(); } return 1; }
    if ((view == (u32)VIEW_RECORD || (rec.inner && rec.state != (u32)BC_IDLE)) && key >= (u32)KEY_BLUE && !shifted && record_click(key)) return 1;
    u32 n = clicks;
    click[n & 15u] = key | (shifted ? (u32)SHIFTED : 0u);
    clicks = n + 1u;
    return 1;
}

// ---------------------------------------------------------------- the display thread: what the clicks and knobs do
//
// One rule on every page: dark blue does the page's main thing and says yes; orange takes back: cancel, no, undo,
// stop, close. What can be undone is done at once; what cannot is asked first.

static volatile u32 shown_how, shown_where;

extern "C" void butcher_shown(unsigned where, unsigned how) OP1F_NAMED("butcher_shown");
extern "C" void butcher_shown(unsigned where, unsigned how) {
    if (how & (u32)OP1F_SHOWN_UP) shown_where = where;
    shown_how = how;
    rec.page_up = how & (u32)OP1F_SHOWN_UP;
    if (!(how & (u32)OP1F_SHOWN_UP)) { lift.held = 0; asked = ASKED_NOTHING; engine.lazy = BC_LAZY_OFF; help = 0; }
}

static const unsigned char PRE_BLOCKS[4] = {0, 69, 172, 0};   // the last is 345, over a byte

struct Undo { u32 number, start, end; BcSheet sheet; };
static struct {
    int seen[8];
    u32 clicks_seen, hits_seen, misses_seen, said_seen, ends_seen, number_seen, began_ms, began_blocks, notice_ms, ms, notice_bad, held_meter, top_meter, top_tick, ticks;
    const char* notice;
    BcView look;                                          // TRIM and CHOP share it: of which sample, zoom, place, marker
    BcSummary sums[2];
    BcNovelty novelty;
    u32 row, project;                                     // EDIT's row; the project's place
    u32 slicing, method, pieces;                          // CHOP's slicer is open; how it cuts; into how many
    u32 undo_kind, undo_tick, redo;                       // what the last change was and when; the kept state is an undone one
    u32 sounded, quiet, hit_tick;
    int level;                                            // LEVEL when a performance began
    u32 loud;                                             // it passed full scale
    u32 dirty, project_is, project_changed;   // the disk against what is in memory; the project this is, and 1
    char missed[24];
    Undo undo;
} ui;

static unsigned short wave[BC_COLUMNS];
static u32 wave_key[5];

static BcSample* sample() { u32 c = rec.current; return c < 2u && rec.s[c].frames ? &rec.s[c] : 0; }

static void say(const char* t, u32 ms, u32 bad = 0) { ui.notice = t; ui.notice_ms = ms; ui.notice_bad = bad; }

// Before a change: what it changes is kept, once for a run of changes of one kind.
static void remember(BcSample* s, u32 kind) {
    u32 rest = ui.ticks - ui.undo_tick;
    ui.undo_tick = ui.ticks;
    if (ui.undo_kind == kind && ui.undo.number == s->number && rest < 90u) return;   // a second and a half without one ends the run
    ui.undo_kind = kind;
    ui.redo = 0;
    ui.undo.number = s->number;
    ui.undo.start = s->start;
    ui.undo.end = s->end;
    bc_copy(&ui.undo.sheet, &s->sheet, sizeof(BcSheet));
}

static u32 working() { return shorter.on | work.on; }     // a new recording is being made out of the one that is there

// A recording and the one it was made from: undo and redo turn from one to the other. 1: `s` is the new one, 2: its source.
static u32 paired(const BcSample* s) {
    u32 other = rec.s[(s == &rec.s[1]) ^ 1u].frames ? rec.s[(s == &rec.s[1]) ^ 1u].number : 0u;
    if (!pair.is || working()) return 0;
    return s->number == pair.is && other == pair.was ? 1u : s->number == pair.was && other == pair.is ? 2u : 0u;
}
static void pair_up(u32 kind) {                           // the new one is in the other buffer, and begun
    pair.kind = kind;
    pair.was = rec.s[rec.current & 1u].number;
    pair.is = rec.s[(rec.current ^ 1u) & 1u].number;
    ui.undo.number = 0;
}

static void undo(BcSample* s, u32 ms) {                   // and the undone again
    if (ui.undo.number != s->number && paired(s)) {
        u32 back = paired(s) == 1u, full = pair.kind == (u32)PAIR_TRUNCATED;
        say(back ? (full ? "THE FULL TAKE IS BACK" : "THE ORIGINAL IS BACK") : full ? "TRUNCATED AGAIN" : "DONE AGAIN", ms);
        if (pair.kind == (u32)BC_DO_COLOR) tone.which = back ? tone.applied : 0u;   // to try another amount, or to hear what was written as it is
        ask(BC_ASK_SWAP);
        return;
    }
    if (ui.undo.number != s->number) { say("NOTHING TO UNDO", ms); return; }
    u32 start = s->start, end = s->end;
    static BcSheet other;
    bc_copy(&other, &s->sheet, sizeof other);
    if (ui.undo.start >= end) { s->end = ui.undo.end; s->start = ui.undo.start; } else { s->start = ui.undo.start; s->end = ui.undo.end; }
    s->sheet.count = 0;
    for (u32 k = 0; k < (u32)BC_CHOPS; ++k) s->sheet.c[k] = ui.undo.sheet.c[k];
    s->sheet.selected = ui.undo.sheet.selected;
    s->sheet.count = ui.undo.sheet.count;
    ui.undo.start = start;
    ui.undo.end = end;
    bc_copy(&ui.undo.sheet, &other, sizeof other);
    ui.undo_kind = 0;
    ui.redo ^= 1u;
    say(ui.redo ? "UNDONE" : "DONE AGAIN", ms);
}

static u32 held(int v, int low, int high) { return (u32)bc_held(v, low, high); }

static void show_chop(const BcSample* s) {                // the chosen chop's start in the view
    u32 start, end;
    bc_region(s, s->sheet.selected, &start, &end);
    if (start < ui.look.view || start > ui.look.view + bc_span(s->frames, ui.look.zoom)) bc_look(&ui.look, s->frames, start);
}

// The slicer: its cuts are seen and heard at once; KEEP closes it, CANCEL brings back what was there.
static void slice(BcSample* s, u32 ms) {
    if (ui.method == (u32)BY_EAR) { engine.lazy = BC_LAZY_ARMED; return; }
    engine.lazy = BC_LAZY_OFF;
    if (ui.method == (u32)BY_EQUAL) bc_equal(s, ui.pieces, (int)set.snap);
    else if (ui.novelty.number != s->number || ui.novelty.done < s->blocks) { say("STILL LISTENING. TURN AGAIN SOON", ms); return; }
    else bc_hits(s, &ui.novelty, ui.pieces, (int)set.snap);
    show_chop(s);
}

static void slicer_click(BcSample* s, u32 key, u32 ms) {
    if (key == (u32)KEY_BLUE) {
        if (engine.lazy == (u32)BC_LAZY_RUNS) engine.lazy = BC_LAZY_DONE;   // the cuts made so far
        else { engine.lazy = BC_LAZY_OFF; ui.slicing = 0; }
    } else if (key == (u32)KEY_ORANGE) {
        engine.lazy = BC_LAZY_OFF;
        ui.slicing = 0;
        ui.redo = 0;
        undo(s, ms);
        ui.undo.number = 0;
        ui.redo = 0;
        show_chop(s);
        say("AS IT WAS BEFORE", ms);
    }
}

static void chop_click(BcSample* s, u32 key, u32 ms) {
    if (key == ((u32)KEY_BLUE | (u32)SHIFTED)) set.snap ^= 1u;
    else if (key == (u32)KEY_TAN) {
        ui.undo_kind = 0;
        remember(s, 0x100);
        ui.slicing = 1;
        slice(s, ms);
    } else if (key == (u32)KEY_BLUE) {
        const BcVoice* v = &engine.v[engine.struck & 7u]; // where it plays now, else the middle of the chop
        u32 start, end;
        bc_region(s, s->sheet.selected, &start, &end);
        u32 at = v->sounding && v->number == s->number ? (u32)v->at : start + ((end - start) >> 1);
        if (set.snap) at = bc_snap(s->pcm, at, 1, s->frames - 1u);
        ui.undo_kind = 0;
        remember(s, 0x110);
        if (!bc_split(s, at)) say(s->sheet.count == (u32)BC_CHOPS ? "ALL 24 KEYS HAVE A CHOP" : "TOO SHORT TO CUT THERE", ms, 1);
        show_chop(s);
    } else if (key == (u32)KEY_WHITE && s->sheet.count) {
        ui.undo_kind = 0;
        remember(s, 0x111);
        bc_unsplit(s, s->sheet.selected);
        show_chop(s);
    }
}

static void edit_click(BcSample* s, u32 key, u32 ms) {
    BcChop* c = &s->sheet.c[s->sheet.selected];
    ui.undo_kind = 0;
    if (key == (u32)KEY_BLUE && s->sheet.count) {
        remember(s, 0x131);
        for (u32 k = 0; k < (u32)BC_CHOPS; ++k) if (k != s->sheet.selected) bc_sound_of(&s->sheet.c[k], c);
        say("ALL CHOPS NOW SOUND LIKE THIS ONE", ms);
    } else if (key == (u32)KEY_TAN) { remember(s, 0x120); c->reverse ^= 1u; }
    else if (key == (u32)KEY_WHITE) { remember(s, 0x121); c->mode ^= 1u; }
}

static u32 project_busy() { return store.want_save | store.want_load | store.want_delete | rec.loading; }

static void project_click(u32 key) {
    u32 there = store.projects[ui.project].audio, n = ui.project + 1u;
    if (key == (u32)KEY_ORANGE) { view = sample() ? VIEW_PLAY : VIEW_RECORD; return; }
    if (project_busy()) return;
    if (key == (u32)KEY_BLUE && there) { if (sample()) asked = ASKED_LOAD; else store.want_load = n; }
    else if (key == (u32)KEY_WHITE && sample()) { if (there) asked = ASKED_OVER; else store.want_save = n; }
    else if (key == (u32)KEY_TAN && there) asked = ASKED_DELETE;
}

static const BcColorSet* tone_set() { return tone.which ? &BC_COLOR_SETS[(tone.which - 1u) & 3u][tone.amount - 1u] : 0; }

static void answer(u32 key) {                             // dark blue is yes, orange is no
    u32 q = asked;
    if (key != (u32)KEY_BLUE && key != (u32)KEY_ORANGE) return;
    asked = ASKED_NOTHING;
    if (key != (u32)KEY_BLUE) return;
    if (q == (u32)ASKED_TRUNCATE) { if (bc_truncate_begin(&shorter, &rec)) pair_up(PAIR_TRUNCATED); }
    else if (q == (u32)ASKED_COLOR) { if (bc_process_begin(&work, &rec, BC_DO_COLOR, tone_set())) { pair_up(BC_DO_COLOR); tone.applied = tone.which; } }
    else if (q == (u32)ASKED_NORMAL) { if (bc_process_begin(&work, &rec, BC_DO_NORMAL, 0)) pair_up(BC_DO_NORMAL); }
    else if (q == (u32)ASKED_RESAMPLE) { engine.hush = engine.hush + 1u; ui.level = play.master; ask(BC_ASK_PERFORM); }
    else if (q == (u32)ASKED_LOAD) store.want_load = ui.project + 1u;
    else if (q == (u32)ASKED_OVER) store.want_save = ui.project + 1u;
    else if (q == (u32)ASKED_DELETE) store.want_delete = ui.project + 1u;
}

static void on_click(u32 key, u32 ms) {
    BcSample* s = sample();
    if (rec.state != (u32)BC_IDLE || working() || (lift.job && asked != (u32)ASKED_DROP)) return;   // recording: its page stays, and the recorder has its clicks
    if (key <= (u32)KEY_T4) {                             // T1 record and trim, T2 chop and color, T3 edit and its rows, T4 play and projects
        u32 v = view, t = key - (u32)KEY_T1;
        asked = ASKED_NOTHING;
        engine.lazy = BC_LAZY_OFF;
        ui.slicing = 0;
        if (t == 0) v = v == (u32)VIEW_RECORD && s ? VIEW_TRIM : VIEW_RECORD;
        else if (t == 3u) v = v == (u32)VIEW_PLAY || !s ? VIEW_PROJECTS : VIEW_PLAY;
        else if (!s) say("NOTHING HERE YET. [T1] TO RECORD", ms, 1);
        else if (t == 1u) v = v == (u32)VIEW_CHOP ? VIEW_COLOR : VIEW_CHOP;
        else if (v == (u32)VIEW_EDIT) ui.row = ui.row == 2u ? 0u : ui.row + 1u;
        else { v = VIEW_EDIT; say("[T3] AGAIN: THE NEXT ROW OF KNOBS", ms); }
        view = v;
        return;
    }
    u32 v = view;
    if (asked) { if (v != (u32)VIEW_RECORD || key != (u32)KEY_BLUE || asked != (u32)ASKED_RECORD) answer(key); return; }
    if (v == (u32)VIEW_RECORD) {
        if (key == (u32)KEY_BLUE && s && !rec.loading) asked = ASKED_RECORD;
        else if (key == (u32)KEY_WHITE) ask(BC_ASK_SWAP);
    } else if (v == (u32)VIEW_PROJECTS) project_click(key);
    else if (!s) return;
    else if (v == (u32)VIEW_CHOP && ui.slicing) slicer_click(s, key, ms);
    else if (v == (u32)VIEW_PLAY) {
        if (key == (u32)KEY_ORANGE) engine.hush = engine.hush + 1u;
        else if (key == (u32)KEY_TAN) play.velocity ^= 1u;
        else if (key == (u32)KEY_BLUE) view = VIEW_PROJECTS;
        else if (key == (u32)KEY_WHITE) { if (rec.s[1].pcm) asked = ASKED_RESAMPLE; else say("NO MEMORY FOR ANOTHER TAKE", ms, 1); }
    } else if (key == (u32)KEY_ORANGE) { undo(s, ms); if (v == (u32)VIEW_CHOP) show_chop(s); }
    else if (v == (u32)VIEW_TRIM) {
        if (key == (u32)KEY_WHITE) { if (!bc_is_whole(s)) { ui.undo_kind = 0; remember(s, 0x130); bc_whole(s); } }
        else if (key == (u32)KEY_BLUE) { ui.look.marker ^= 1u; bc_look(&ui.look, s->frames, ui.look.marker ? s->end : s->start); }
        else if (key == (u32)KEY_TAN && !bc_is_whole(s)) { if (rec.s[1].pcm) asked = ASKED_TRUNCATE; else say("NO MEMORY FOR ANOTHER TAKE", ms, 1); }
        else if (key == ((u32)KEY_TAN | (u32)SHIFTED)) {
            u32 peak = bc_region_peak(s);
            if (peak < (u32)BC_PEAK_LEAST) say("TOO QUIET: THERE IS NOTHING TO RAISE", ms, 1);
            else if (bc_peak_there(peak)) say("ITS PEAK IS AT -1 DB ALREADY", ms);
            else if (!rec.s[1].pcm) say("NO MEMORY FOR ANOTHER TAKE", ms, 1);
            else asked = ASKED_NORMAL;
        }
    } else if (v == (u32)VIEW_COLOR) {
        if (key == (u32)KEY_WHITE) tone.dry ^= 1u;
        else if (key == (u32)KEY_BLUE && tone.which) { if (rec.s[1].pcm) asked = ASKED_COLOR; else say("NO MEMORY FOR ANOTHER TAKE", ms, 1); }
    } else if (v == (u32)VIEW_CHOP) chop_click(s, key, ms);
    else if (v == (u32)VIEW_EDIT) edit_click(s, key, ms);
}

static void slicer_turns(BcSample* s, const int* t, u32 ms) {
    if (engine.lazy == (u32)BC_LAZY_RUNS) return;
    u32 method = held((int)ui.method + t[TAN_KNOB], BY_EQUAL, BY_EAR), pieces = held((int)ui.pieces + t[WHITE_KNOB], 2, BC_CHOPS);
    if (method == ui.method && pieces == ui.pieces) return;
    ui.method = method;
    ui.pieces = pieces;
    slice(s, ms);
}

// A knob on a chop's start or end, by `by` frames a step. With no cuts it is the sample's own.
static void move_edge(BcSample* s, u32 which, int n, u32 by, int joined) {
    BcSheet* h = &s->sheet;
    if (h->count) bc_edge(s, h->selected, which, bc_moved(which ? h->c[h->selected].end : h->c[h->selected].start, n, by, 0, s->frames), joined, set.snap && by > 2u * BC_SNAP_MOST);
    else if (which) s->end = bc_moved(s->end, n, by, s->start + (u32)BC_LEAST_FRAMES, s->frames);
    else s->start = bc_moved(s->start, n, by, 0, s->end - (u32)BC_LEAST_FRAMES);
}

static void chop_turns(BcSample* s, const int* t) {
    BcSheet* h = &s->sheet;
    if (t[WHITE_KNOB] && h->count) { h->selected = held((int)h->selected + t[WHITE_KNOB], 0, (int)h->count - 1); show_chop(s); }
    for (u32 fine = 0; fine < 2u; ++fine) for (u32 which = 0; which < 2u; ++which) {
        int n = t[(which ? (u32)ORANGE_KNOB : (u32)TAN_KNOB) + fine * FINE];
        if (!n) continue;
        remember(s, 0x200u + (which << 5) + h->selected);
        move_edge(s, which, n, bc_by(&ui.look, s->frames, (int)fine), 1);
        if (!which) show_chop(s);
    }
}

static void edit_turns(BcSample* s, const int* t) {
    BcSheet* h = &s->sheet;
    BcChop* c = &h->c[h->selected];
    u32 any = 0;
    int b = t[BLUE_KNOB] + t[BLUE_KNOB + FINE], n = t[TAN_KNOB] + t[TAN_KNOB + FINE], w = t[WHITE_KNOB] + t[WHITE_KNOB + FINE], o = t[ORANGE_KNOB] + t[ORANGE_KNOB + FINE];
    for (u32 k = 0; k < 8u; ++k) any |= (u32)t[k];
    if (!any) return;
    remember(s, 0x300u + (ui.row << 5) + h->selected);
    if (ui.row == 0) {
        c->semis = (signed char)held(c->semis + b, -24, 24);
        c->cents = (signed char)held(c->cents + n, -50, 50);
        c->level = (signed char)held(c->level + w, -48, 12);
        c->pan = (signed char)held(c->pan + 2 * t[ORANGE_KNOB] + t[ORANGE_KNOB + FINE], -50, 50);
    } else if (ui.row == 1u) {
        u32 start, end;
        bc_region(s, h->selected, &start, &end);
        u32 by = bc_div(end - start, 100) + 1u;           // a hundredth of the chop, with shift a 32nd of that
        for (u32 which = 0; which < 2u; ++which) for (u32 fine = 0; fine < 2u; ++fine)
            if (t[TAN_KNOB + which + fine * FINE]) move_edge(s, which, t[TAN_KNOB + which + fine * FINE], fine ? (by >> 5) + 1u : by, 0);
        c->attack = (unsigned char)held(c->attack + b, 0, BC_TIMES - 1);
        c->release = (unsigned char)held(c->release + o, 0, BC_TIMES - 1);
    } else {
        c->filter = (unsigned char)held(c->filter + b, 0, 3);
        if (n && !c->filter) c->filter = BC_FILTER_LOW;
        c->cutoff = (unsigned char)held(c->cutoff + n, 0, BC_CUTS - 1);
        c->reso = (unsigned char)held(c->reso + w, 0, BC_RESOS - 1);
        c->choke = (unsigned char)held(c->choke + o, 0, 4);
    }
}

static void turns(u32 ms) {
    int t[8];
    for (u32 k = 0; k < 8u; ++k) {
        int at = turned[k] >> 10;
        t[k] = at - ui.seen[k];
        ui.seen[k] = at;
    }
    BcSample* s = sample();
    u32 v = view;
    if (asked || working() || lift.job) return;
    if (v == (u32)VIEW_RECORD) {
        if (t[BLUE_KNOB]) mon_mode = held((int)mon_mode + (t[BLUE_KNOB] > 0 ? 1 : -1), BC_MON_OFF, BC_MON_ON);
        mon_level = bc_held(mon_level + t[BLUE_KNOB + FINE], -24, 24);
        if (t[WHITE_KNOB] && set.threshold_mode) set.threshold = bc_held(set.threshold + t[WHITE_KNOB], BC_DB_LOW, THRESHOLD_HIGH);
        if (rec.state == (u32)BC_IDLE) {
            if (t[TAN_KNOB]) set.threshold_mode = t[TAN_KNOB] > 0;
            if (t[ORANGE_KNOB] && set.threshold_mode) set.pre = held((int)set.pre + (t[ORANGE_KNOB] > 0 ? 1 : -1), 0, 3);
        }
    } else if (v == (u32)VIEW_PROJECTS) ui.project = held((int)ui.project + t[BLUE_KNOB] + 8 * t[BLUE_KNOB + FINE], 0, BC_PROJECTS - 1);
    else if (s) {
        if (v == (u32)VIEW_TRIM || v == (u32)VIEW_CHOP) {
            u32 start, end;
            bc_region(s, s->sheet.selected, &start, &end);
            if (t[BLUE_KNOB]) bc_zoom(&ui.look, s->frames, t[BLUE_KNOB], v == (u32)VIEW_CHOP ? start : ui.look.marker ? s->end : s->start);
            if (t[BLUE_KNOB + FINE]) bc_scroll(&ui.look, s->frames, t[BLUE_KNOB + FINE]);
        }
        if (v == (u32)VIEW_TRIM) {
            for (u32 m = 0; m < 2u; ++m) for (u32 fine = 0; fine < 2u; ++fine) {
                int n = t[TAN_KNOB + m + fine * FINE];
                if (n) { remember(s, 0x400u + m); bc_marker(&ui.look, s, m, n, (int)fine); }
            }
            play.master = bc_held(play.master + t[ORANGE_KNOB] + t[ORANGE_KNOB + FINE], -24, 24);
        } else if (v == (u32)VIEW_COLOR) {
            if (t[BLUE_KNOB]) { tone.which = held((int)tone.which + (t[BLUE_KNOB] > 0 ? 1 : -1), 0, BC_COLORS); tone.dry = 0; }
            if (tone.which) tone.amount = held((int)tone.amount + t[TAN_KNOB], 1, BC_COLOR_STEPS);
            if (t[WHITE_KNOB]) tone.dry = t[WHITE_KNOB] < 0;
            play.master = bc_held(play.master + t[ORANGE_KNOB] + t[ORANGE_KNOB + FINE], -24, 24);
        } else if (v == (u32)VIEW_CHOP) { if (ui.slicing) slicer_turns(s, t, ms); else chop_turns(s, t); }
        else if (v == (u32)VIEW_EDIT) edit_turns(s, t);
        else {
            if (t[BLUE_KNOB]) play.chromatic = t[BLUE_KNOB] > 0;
            if (t[TAN_KNOB]) { play.mono = t[TAN_KNOB] < 0; play.chosen = 1; }
            if (play.chromatic) play.octave = bc_held(play.octave + t[WHITE_KNOB], -2, 2);
            play.master = bc_held(play.master + t[ORANGE_KNOB] + t[ORANGE_KNOB + FINE], -24, 24);
        }
    }
    rec.threshold = BC_DB[-set.threshold];
    rec.pre = set.pre == 3u ? (u32)BC_PRE_MOST : PRE_BLOCKS[set.pre];
    if (ui.notice && ms - ui.notice_ms > 3000u) ui.notice = 0;
}

static u32 ready_blocks(const BcSample* s) {              // what of a recording stands in its place: all, once the pre-roll was moved
    if (s->frames) return s->blocks;
    if (s != &rec.s[rec.target] || rec.copied != rec.have) return 0;
    u32 state = rec.state;
    return state == (u32)BC_RECORDING || state == (u32)BC_SETTLING ? s->blocks : 0u;
}

// Whether the disk has what is in memory, and whether that is one of the projects: looked at four times a second.
static void compare() {
    static BcKept now;
    u32 c = rec.current;
    ui.dirty = store.pending || bc_unsaved(&store, &rec, c) || (c < 2u && bc_unsaved(&store, &rec, c ^ 1u));
    ui.project_is = ui.project_changed = 0;
    bc_fill(&now, &store, &rec, c);
    if (!now.audio) return;
    u32 sum = bc_state_sum(&now, &play);
    for (u32 k = 0; k < (u32)BC_PROJECTS; ++k) {
        if (store.projects[k].audio != now.audio) continue;
        u32 same = store.projects[k].sum == sum;
        if (same || !ui.project_is) { ui.project_is = k + 1u; ui.project_changed = !same; }
        if (same) return;
    }
}

static const char* key_name(char* t, u32 key) {           // the key of the keyboard: F2 is the first
    static const char NAMES[12][3] = {"F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"};
    const char* n = NAMES[key < 12u ? key : key - 12u];
    u32 at = 0;
    while (*n) t[at++] = *n++;
    t[at++] = (char)('2' + (key >= 7u) + (key >= 19u));
    t[at] = 0;
    return t;
}

// The drop's way on the display thread: where the drum sound's buffer is, the copying, and what came of it.
static void drop_frame(u32 ms) {
    Op1fSample got;
    if (lift.job == (u32)BC_DROP_NONE && !lift.mark) lift.place = shown_where;
    int known = shown_where >= (u32)OP1F_PLACE_DRUM && op1f_sample_get(&op1f_card_butcher, lift.place, &got) == 0;
    if (lift.job == (u32)BC_DROP_NONE) {
        lift.kit = known && got.data && got.room >= (got.stereo ? (u32)BC_KIT_WORDS : 2u * (u32)BC_KIT_WORDS) ? (bc_word*)got.data : 0;
        if (known) { lift.stereo = got.stereo; lift.capacity = got.capacity; }
    }
    if (lift.job >= (u32)BC_DROP_WAITS && lift.job <= (u32)BC_DROP_RETURNS) say("BRINGING IN YOUR LIFT", ms);
    int came = bc_drop_step(&lift, &rec, rec.page_up && lift.place == shown_where && (lift.held || asked == (u32)ASKED_DROP), known ? got.done : 0u, known ? got.answer : 0, known ? got.dropped : lift.put);
    if (came > 0) {
        if (!play.chosen) play.mono = 1;
        view = VIEW_TRIM;
        say(lift.cut ? "CUT OFF: IT WAS LONGER THAN FITS HERE" : "YOUR LIFT IS HERE. TRIM IT", ms, lift.cut);
        op1f_log(3, LOG_FILE, 4, "butcher: a lift imported: %u frames, stereo %u, room for %u", lift.frames, lift.stereo, lift.capacity);
    }
    int why = lift.job ? 0 : lift.error;
    if (why) {
        lift.error = 0;
        say(why == OP1F_EMPTY ? "NOTHING LIFTED. [LIFT] ON THE TAPE FIRST" : why == OP1F_TOO_LARGE ? "TOO LONG: 20 SECONDS FIT. NOTHING CHANGED"
            : why == OP1F_BUSY || why == OP1F_NOT_NOW ? "BUSY. PRESS [DROP] AGAIN" : "THE UNIT COULD NOT DROP THIS", ms, 1);
        op1f_log(2, LOG_FILE, 5, "butcher: no lift imported: answer %d", why);
    }
}

static void follow(u32 ms) {                              // what the audio thread and the store did since the last frame
    u32 state = rec.state, number = rec.numbers, ends = rec.ends;
    if (state != (u32)BC_IDLE) { asked = ASKED_NOTHING; view = rec.inner ? VIEW_PLAY : VIEW_RECORD; }
    drop_frame(ms);
    if (bc_truncate_step(&shorter, &rec)) say("TRUNCATED.  " CLICK_ORANGE " UNDO BRINGS IT BACK", ms);
    u32 turned_down = work.on == (u32)BC_DO_LEVEL && work.again, done = bc_process_step(&work, &rec);
    if (done == (u32)BC_DO_COLOR) { tone.which = tone.dry = 0; say("WRITTEN IN.  " CLICK_ORANGE " UNDO BRINGS IT BACK", ms); }
    else if (done == (u32)BC_DO_NORMAL) say("NORMALIZED.  " CLICK_ORANGE " UNDO BRINGS IT BACK", ms);
    else if (done == (u32)BC_DO_LEVEL) {
        if (ui.loud) say("DISTORTED: LOWER THE LEVEL, PLAY AGAIN", ms, 1);
        else say(turned_down ? "YOUR PLAYING, TURNED DOWN TO FIT" : "YOUR PLAYING IS HERE. TRIM IT", ms);
    }
    if (number != ui.number_seen) {
        ui.number_seen = number;
        ui.began_ms = ms;
        ui.began_blocks = stage_blocks;
        ui.notice = 0;
        if (state != (u32)BC_IDLE) op1f_log(3, LOG_FILE, 1, "butcher: take %u begins in buffer %u: %s, threshold %d db, pre-roll %u blocks, source %u, input setting %u/%u", number, rec.target,
                 state == (u32)BC_ARMED ? "armed" : "by hand", set.threshold, rec.pre, INPUT_SOURCE, INPUT_SAFETY, (u32)INPUT_ARMED);
    }
    if (ends != ui.ends_seen) {
        const BcSample* s = &rec.s[rec.target];
        u32 how = rec.outcome;
        ui.ends_seen = ends;
        if (rec.inner && how == (u32)BC_KEPT) {           // a performance: brought to its level, and on to TRIM
            view = VIEW_TRIM;
            ui.loud = s->peak >= 32767u;
            pair.was = rec.s[rec.target ^ 1u].number;
            bc_level_begin(&work, &rec, ui.level);
            pair.is = s->number;
            pair.kind = PAIR_PERFORMED;
            ui.undo.number = 0;
        }
        if (how != (u32)BC_KEPT) say(how == (u32)BC_SHORT ? "TOO SHORT: NOTHING WAS KEPT" : how == (u32)BC_DISARMED ? "NO LONGER ARMED"
                                   : rec.current < 2u ? "CANCELLED. YOUR LAST TAKE IS STILL HERE" : "CANCELLED", ms);
        else if (!play.chosen) play.mono = 1;             // chops of a new take cut each other off, unless the owner chose otherwise
        op1f_log(3, LOG_FILE, 2, "butcher: take %u %s: %u blocks of 64 frames, %u of them pre-roll, %u heard in %u ms, peak %u of 32767, full %u", s->number,
                 how == (u32)BC_KEPT ? "kept" : how == (u32)BC_SHORT ? "too short" : how == (u32)BC_DISARMED ? "disarmed" : "cancelled",
                 s->blocks, s->pre, stage_blocks - ui.began_blocks, ms - ui.began_ms, s->peak, s->full);
    }
    if (store.said_count != ui.said_seen) {
        static const char* const WORDS[7] = {"", "PROJECT SAVED", "PROJECT LOADED", "PROJECT DELETED", "DISK FULL OR FAILING: NOT SAVED", "FILE DAMAGED: NOT LOADED", "FILE MISSING: NOT LOADED"};
        ui.said_seen = store.said_count;
        say(WORDS[store.said], ms, store.said >= (u32)BC_SAID_FULL);
        op1f_log(store.said >= (u32)BC_SAID_FULL ? 2 : 3, LOG_FILE, 3, "butcher: %s (project %u, recording %u)", WORDS[store.said], store.said_project, store.load.audio);
    }
    BcSample* s = sample();
    if (!s) { if (view != (u32)VIEW_PROJECTS) view = VIEW_RECORD; }
    else {
        if (ui.look.number != s->number) {                // another sample: all of it is shown
            BcView v = {s->number, 0, 0, 0};
            ui.look = v;
            ui.slicing = 0;
        }
        if (engine.lazy == (u32)BC_LAZY_DONE) {           // cut by ear: the marks become the chops
            u32 n = engine.marks, cut[BC_MARKS];
            for (u32 k = 0; k < n; ++k) { cut[k] = engine.mark[k]; if (set.snap) cut[k] = bc_snap(s->pcm, cut[k], s->start + 1u, s->end - 1u); }
            engine.lazy = BC_LAZY_OFF;
            ui.slicing = 0;
            if (n) bc_from(s, cut, n);
            say(n ? "CUT WHERE YOU TAPPED" : "NO CUTS WERE TAPPED", ms);
        }
        if (engine.hits != ui.hits_seen) {                // the key struck last is the chop that is edited
            ui.hits_seen = engine.hits;
            u32 k = engine.hit_key;
            if (!play.chromatic && k < s->sheet.count && k != s->sheet.selected) {
                s->sheet.selected = k;
                if (view == (u32)VIEW_CHOP) show_chop(s);
            }
        }
        if (engine.misses != ui.misses_seen) {
            ui.misses_seen = engine.misses;
            const char* a = "NO CHOP ON KEY ";
            u32 at = 0;
            while (*a) ui.missed[at++] = *a++;
            key_name(ui.missed + at, engine.miss_key);
            say(ui.missed, ms);
        }
        bc_novel(&ui.novelty, s);
    }
    for (u32 k = 0; k < 2u; ++k) if (rec.s[k].pcm) bc_sum(&ui.sums[k], &rec.s[k], ready_blocks(&rec.s[k]));
    if (!(ui.ticks & 15u)) compare();
}

#include "butcher_pages.h"

static int disk_read(const char* name, void* to, u32 room) { return op1f_read(&op1f_card_butcher, 0, name, to, room); }
static int disk_write(const char* name, const void* from, u32 bytes) { return op1f_write(&op1f_card_butcher, 0, name, from, bytes); }
static int disk_remove(const char* name) { return op1f_remove(&op1f_card_butcher, 0, name); }
static int disk_list(char* names, u32 room) { return op1f_list(&op1f_card_butcher, 0, names, room); }
static const BcDisk DISK = {disk_read, disk_write, disk_remove, disk_list};

extern "C" void butcher_frame(const Op1fFrame* now) OP1F_NAMED("butcher_frame");
extern "C" void butcher_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!ui.ticks) { play.since = BC_SINCE; play.mono = 1; rec.current = BC_NONE; rec.loading = 1; ui.pieces = 8; }
    ui.ticks += 1u;
    ui.ms = now->ms;
    for (u32 k = 0; k < 2u; ++k)                          // the second buffer first: the recorder starts with the first
        if (!rec.s[k ^ 1u].pcm) rec.s[k ^ 1u].pcm = (short*)op1f_memory(&op1f_card_butcher, k ? ASK_ONE : ASK_TWO);
    if (!store.scratch) {
        u32* w = (u32*)op1f_memory(&op1f_card_butcher, ASK_WORK);
        if (w) { ui.novelty.of = (unsigned short*)(w + BC_PIECE_BYTES / 4); store.scratch = w; }
    }
    follow(now->ms);
    for (; ui.clicks_seen != clicks; ++ui.clicks_seen) on_click(click[ui.clicks_seen & 15u], now->ms);
    turns(now->ms);
    if (store.boot != (u32)BC_READY) {                    // read from the session; sessions before pack 7 have none
        u32 x = store.extra;
        if (x) { mon_mode = held((int)(x >> 8 & 255u), 0, 2); mon_level = bc_held((int)(x & 255u) - 24, -24, 24); }
    } else store.extra = 1u << 16 | mon_mode << 8 | (u32)(mon_level + 24);
    mon_page = rec.page_up && view == (u32)VIEW_RECORD;
    rec.heeds = rec.page_up && view == (u32)VIEW_RECORD;
    engine.trying = !rec.page_up ? 0u : view == (u32)VIEW_TRIM ? 1u : view == (u32)VIEW_COLOR ? 2u : 0u;
    engine.set = tone.dry ? 0 : tone_set();
    // a file operation at every second frame, so that the page between two keeps up, and none while a note sounds or
    // sounded a moment ago: playing comes first
    for (u32 k = 0; k < (u32)BC_VOICES; ++k) if (engine.v[k].sounding) ui.sounded = ui.ticks;
    ui.quiet = ui.ticks - ui.sounded > 30u;
    if (ui.ticks & 1u) bc_store_step(&store, &rec, &play, &set, &DISK, now->ms, rec.state != (u32)BC_IDLE || working() || lift.job || now->disk ? BC_MAY_NOT
                                     : tape_runs ? BC_MAY_TAPE : ui.quiet ? BC_MAY : BC_MAY_NOTES);
    if (now->page != &op1f_card_butcher || now->canvas == 0 || !(shown_how & (u32)OP1F_SHOWN_UP)) return;
    const char* trouble = 0;
    if (!op1f_stage(&op1f_card_butcher, ASK_STAGE)) trouble = rec.s[0].pcm ? "RECORDER SWITCHED OFF: RESTART" : "NO RECORDER MEMORY: WAIT, OR SEE LOG";
    else if (INPUT_SOURCE < 4u && INPUT_SAFETY != 1u && INPUT_ARMED == 0) trouble = "INPUT IS OFF: [INPUT], THEN " CLICK_ORANGE " ORANGE";
    paint_page(trouble, now->ms, now->shift);
    paint_changes(now->canvas, op1f_frame_held(now), op1f_frame_picture(now));
    op1f_page_hold(&op1f_card_butcher, 0);                // the next frame keeps this picture, unless the base has to draw it whole
}
