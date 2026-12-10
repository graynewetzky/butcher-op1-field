// BUTCHER, on a computer: the whole pack source (butcher.cpp, OP1F_HOST) against stand-ins for the base, with
// the base's own painting helpers. It proves the arithmetic and the states; it proves nothing about the OP-1 Field.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// ---- the part of module/build_r6e_card.h the pack uses, for a computer's addresses
#define OP1F_BUILD_R1_CARD_H
#define OP1F_NAMED(x)
#define OP1F_COLOUR(r, g, b) ((((unsigned)(r) & 0xf8u) << 8) | (((unsigned)(g) & 0xfcu) << 3) | (((unsigned)(b) & 0xffu) >> 3))
struct Op1fCard { int none; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
struct Op1fBlock { unsigned bytes, point, host, frames; int* left; int* right; unsigned period, playing, block; };
struct Op1fDrumVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values;
                            unsigned step; int velocity; unsigned events, period, playing; void* state; unsigned key; };
enum { OP1F_DOWN = 1, OP1F_DOWN_SHIFT = 2, OP1F_UP = 3, OP1F_TURN = 4 };
enum { OP1F_SHOWN_UP = 1 };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4, OP1F_VOICE_CUT = 8 };
extern "C" {
extern const Op1fCard op1f_card_butcher;
const Op1fCard op1f_card_butcher = {0};
}
extern "C" void base_paint_box(void*, int, int, int, int, unsigned);
extern "C" void base_paint_mask(void*, int, int, int, int, const unsigned char*, int, unsigned);
static long filled, blended;                              // pixels a frame writes, and reads, mixes and writes
static unsigned held_now, picture_now, asked_hold;
static unsigned op1f_frame_held(const Op1fFrame*) { return held_now; }
static unsigned op1f_frame_picture(const Op1fFrame*) { return picture_now; }
static int op1f_page_hold(const Op1fCard*, unsigned) { asked_hold = 1; return 1; }
static void op1f_paint_box(void* c, int x, int y, int w, int h, unsigned k) { filled += w * h; base_paint_box(c, x, y, w, h, k); }
static long cut_letters;
static void op1f_paint_mask(void* c, int x, int y, int w, int h, const unsigned char* m, int n, unsigned k) { if (x < 0 || y < 0 || x + w > 480 || y + h > 224) ++cut_letters; for (int r = 0; r < h; ++r) for (int q = 0; q < w; ++q) blended += m[r * n + q] != 0; base_paint_mask(c, x, y, w, h, m, n, k); }
static void* the_memory[3];
static int the_stage = 1, log_lines;
static void* op1f_memory(const Op1fCard*, unsigned ask) { return ask < 3 ? the_memory[ask] : 0; }
typedef std::vector<unsigned char> File;
static std::map<std::string, File> disk;                  // what stands on it
static long disk_ops, written_files, written_sound, written_bytes, power_at = -1, refused;             // file operations; the one the power fails at; writes to refuse
static int disk_busy;
static int dead() { ++disk_ops; return power_at >= 0 && disk_ops > power_at; }
static int op1f_read(const Op1fCard*, unsigned, const char* n, void* to, unsigned room) {
    if (disk_busy) return -3;
    if (dead()) return -7;
    auto f = disk.find(n); if (f == disk.end()) return -1; if (f->second.size() > room) return -2;
    memcpy(to, f->second.data(), f->second.size()); return (int)f->second.size();
}
static int op1f_write(const Op1fCard*, unsigned, const char* n, const void* from, unsigned bytes) {
    if (disk_busy) return -3;
    if (dead()) return -7;
    if (refused) { --refused; return -7; }
    ++written_files; written_bytes += bytes; written_sound += n[0] == 'a';
    disk[n] = File((const unsigned char*)from, (const unsigned char*)from + bytes); return (int)bytes;
}
static int op1f_remove(const Op1fCard*, unsigned, const char* n) { if (disk_busy) return -3; if (dead()) return -7; return disk.erase(n) ? 0 : -1; }
static int op1f_list(const Op1fCard*, unsigned, char* to, unsigned room) {
    if (dead()) return -7;
    int k = 0; unsigned at = 0;
    for (auto& f : disk) { if (at + f.first.size() + 1 > room) break; memcpy(to + at, f.first.c_str(), f.first.size() + 1); at += f.first.size() + 1; ++k; }
    return k;
}
static int op1f_stage(const Op1fCard*, unsigned) { return the_stage; }
static std::string last_line;
static void op1f_log(int, const char*, int, const char* f, ...) {
    char b[300]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); last_line = b; ++log_lines;
}
// what is lifted from the tape, and the drum sound the card rides: its buffer is the kit's
struct Op1fSample { unsigned bytes; const short* data; unsigned stereo, room, capacity, dropped, ticket, done; int answer; };
enum { OP1F_KEY_THREAD = 1, OP1F_PLACE_DRUM = 8, OP1F_TOO_LARGE = -2, OP1F_NOT_NOW = -3, OP1F_FAILED = -6, OP1F_NOT_HERE = -8, OP1F_BUSY = -9, OP1F_EMPTY = -10 };
static short* kit;
static unsigned kit_stereo = 1, kit_capacity = 882000, kit_dropped, kit_ticket, kit_done, kit_marks, tickets, drops;
static int kit_answer, kit_wait, kit_refuses, kit_fails, kit_never;
static std::vector<short> lifted;                         // left, right
static int in_input;
static int op1f_sample_get(const Op1fCard*, unsigned place, Op1fSample* o) { if (place != 8) return -5; *o = {36, kit, kit_stereo, kit_stereo ? 882000u : 1764000u, kit_capacity, kit_dropped, kit_ticket, kit_done, kit_answer}; return 0; }
static int op1f_sample_drop(const Op1fCard*, unsigned ask, unsigned place) {
    if (ask != 5 || place != 8 || !in_input) return -5;
    if (kit_refuses) return kit_refuses;
    if (kit_ticket) return OP1F_BUSY;
    if (lifted.empty()) return OP1F_EMPTY;
    if (lifted.size() / 2 > (kit_stereo ? 882000u : 1764000u)) return OP1F_TOO_LARGE;
    ++drops; kit_wait = 4; return (int)(kit_ticket = ++tickets);
}
static int op1f_sample_changed(const Op1fCard*, unsigned ask, unsigned place) { if (ask != 5 || place != 8 || !in_input) return -5; ++kit_marks; return (int)++tickets; }
static void unit_turn() {                                 // the unit's own, between frames
    if (!kit_ticket || kit_never || --kit_wait) return;
    unsigned n = (unsigned)lifted.size() / 2; if (n > kit_capacity) n = kit_capacity;
    if (kit_fails) kit_answer = kit_fails; else { kit_answer = (int)(kit_dropped = n); for (unsigned k = 0; k < n; ++k) if (kit_stereo) { kit[2 * k] = lifted[2 * k]; kit[2 * k + 1] = lifted[2 * k + 1]; } else kit[k] = lifted[2 * k]; }
    kit_done = kit_ticket; kit_ticket = 0;
}
static int host_in[128];
static unsigned host_source, host_route = 2, host_safety = 1;
static unsigned char host_stereo = 1, host_armed, host_speaker = 1;
#define INPUT_BLOCK host_in
#define INPUT_SOURCE host_source
#define INPUT_ROUTE host_route
#define SPEAKER_ON host_speaker
#define LINE_STEREO host_stereo
#define INPUT_SAFETY host_safety
#define INPUT_ARMED host_armed
static unsigned long reads;
#define BC_READ(n) (reads += (n))
#define OP1F_HOST
#define OP1F_BUILD_R6D_CARD_H
#include "../butcher.cpp"

static unsigned short canvas[480 * 256];
static void* painted_on = canvas;                         // the one canvas the base's painters take
extern "C" void* op1f_cards_canvas() { return painted_on; }
extern "C" unsigned op1f_cards_calling() { return 1; }
static long outside;
extern "C" void host_put(unsigned short* at, unsigned short value) {
    long i = (long)(at - (unsigned short*)painted_on);
    if (i < 0 || i >= 480 * 256 || (i & 255) > 223) { ++outside; return; }
    *at = value;
}

static long checks, failures;
#define CHECK(x, name) do { ++checks; if (!(x)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, name); if (failures > 15) { printf("too many failures\n"); exit(1); } } } while (0)

static unsigned random_word() { static unsigned s = 1; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static unsigned below(unsigned n) { return (random_word() >> 4) % n; }
static int mix_l[64], mix_r[64];
static unsigned tape;
static void stage() { Op1fBlock b = {36, 3, 2, 64, mix_l, mix_r, 0, tape, 0}; butcher_tap(&b); }
static unsigned ms_now;
static unsigned long most_reads;
static void frame(const char* picture = 0, unsigned shift = 0, int seen = 1) {
    static unsigned short two[2][480 * 256], whole[480 * 256];   // the display's two pictures; what a page painted whole would be
    static unsigned since = 9; picture_now ^= 1u; held_now = seen && asked_hold && since > 2 && random_word() % 23;   // now and then the base draws whole, two frames long at the least
    if (seen && !held_now) { since = since > 2 ? 1 : since + 1; memset(two[picture_now], 0, sizeof two[0]); }
    asked_hold = 0; filled = blended = 0; painted_on = two[picture_now];
    Op1fFrame f = {40, 0, ms_now += 17, 1, 0, shift, 0, &op1f_card_butcher, 0, seen ? two[picture_now] : 0};
    reads = 0;
    unit_turn();
    butcher_frame(&f);
    if (reads > most_reads) most_reads = reads;
    if (seen) {
        long a = filled, b = blended; memset(whole, 0, sizeof whole); painted_on = whole;
        for (unsigned k = 0; k < drawn; ++k) { const Draw& d = draws[k]; if (d.cover) op1f_paint_mask(whole, d.x, d.y, d.w, d.h, d.cover, d.stride, d.colour); else op1f_paint_box(whole, d.x, d.y, d.w, d.h, d.colour); }
        filled = a; blended = b; CHECK(!memcmp(whole, two[picture_now], sizeof whole), "what stands on the screen is the whole page"); long lit = 0; for (int k = 0; k < 480 * 256; ++k) lit += whole[k] != 0; CHECK(lit > 100000, "and there is a page"); memcpy(canvas, whole, sizeof canvas);
    }
    const char* folder = getenv("BUTCHER_PICTURES");
    if (!picture || !folder) return;
    FILE* o = fopen((std::string(folder) + "/" + picture + ".ppm").c_str(), "wb");
    if (!o) return;
    fprintf(o, "P6\n480 224\n255\n");
    for (int y = 0; y < 224; ++y) for (int x = 0; x < 480; ++x) {
        unsigned p = canvas[(479 - x) * 256 + y];
        fputc((p >> 8) & 0xf8, o); fputc((p >> 3) & 0xfc, o); fputc((p << 3) & 0xf8, o);
    }
    fclose(o);
}
static long dirty_frames;
static void frames(int n) { while (n--) { frame(0, 0, 0); dirty_frames += ui.dirty; } }
static int key(unsigned what, unsigned k) { Op1fInput e = {40, what, k, 0, 1, 0, 0, 1, 0, 1}; in_input = 1; int taken = butcher_input(&e); in_input = 0; return taken; }
static void press(unsigned k, int shifted = 0) { CHECK(key(shifted ? OP1F_DOWN_SHIFT : OP1F_DOWN, k) == 1, "taken"); frames(1); }
static void turn(unsigned knob, int steps, unsigned shift = 0) { Op1fInput e = {40, OP1F_TURN, knob, steps * 1024, 1, 0, shift, 1, 0, 1}; CHECK(butcher_input(&e) == 1, "taken"); frames(1); }
static void page(unsigned v) { static const unsigned K[7] = {6, 6, 7, 8, 9, 9, 7}; for (int n = 0; view != v && n < 4; ++n) press(K[v]); CHECK(view == v, "the page"); }
static int out[258];
static unsigned render(unsigned voice, unsigned events, unsigned k = 5, int velocity = 0x7f000000) {
    out[256] = out[257] = 0x5a5a5a5a;
    Op1fDrumVoiceBlock b = {56, 0, voice, 128, 88200, out, 0, 1u << 27, velocity, events, 0, 0, 0, k};
    unsigned a = butcher_render(&b);
    CHECK(out[256] == 0x5a5a5a5a && out[257] == 0x5a5a5a5a, "a render writes its 256 words and no more");
    return a;
}
static void quiet() { for (unsigned v = 0; v < 8; ++v) render(v, OP1F_VOICE_FRESH), render(v, 0); }
static std::vector<double> play_out(unsigned k, unsigned let_go = 99999, unsigned most = 60000) {   // left, right at 88,200, full scale 1
    std::vector<double> y; unsigned on = 1;
    for (unsigned b = 0; on && b < most; ++b) {
        on = render(0, (b ? 0 : OP1F_VOICE_BEGINS) | (b == let_go ? OP1F_VOICE_ENDS : 0), k);
        for (int n = 0; n < 256; ++n) y.push_back(out[n] / 2147483648.0);
    }
    render(0, 0);
    return y;
}
static double rms(const std::vector<double>& y, size_t from, size_t to, int c) { double s = 0; size_t n = 0; for (size_t k = from; k < to && 2 * k + c < y.size(); ++k, ++n) s += y[2 * k + c] * y[2 * k + c]; return n ? sqrt(s / n) : 0; }
static double pitch_of(const std::vector<double>& y, size_t from, size_t to) {   // of a sine, by its crossings
    long first = -1, last = -1; int n = 0;
    for (size_t k = from + 1; k < to && 2 * k < y.size(); ++k) if (y[2 * k - 2] < 0 && y[2 * k] >= 0) { if (first < 0) first = (long)k; else ++n; last = (long)k; }
    return n ? 88200.0 * n / (last - first) : 0;
}
static BcSample& now() { return rec.s[rec.current & 1u]; }
static unsigned clock_block;
static void numbered(int loud) {
    for (int k = 0; k < 64; ++k) {
        unsigned n = clock_block * 64 + k;
        host_in[2 * k] = (int)(((n & 0xfff) + (loud ? 8192 : 0)) << 16);
        host_in[2 * k + 1] = -(int)((((n >> 12) & 0xfff) + 1) << 16);
    }
    ++clock_block;
}
static unsigned number_at(const short* p) { return ((unsigned)p[0] & 0xfffu) | (unsigned)(-p[1] - 1) << 12; }
static double beat_at(double t) {                         // kick, hat, snare, hat: a hit every quarter of a second
    double at = fmod(t, 0.25); int which = (int)(t / 0.25) & 3;
    static unsigned s = 7; s = s * 1664525u + 1013904223u; double noise = (int)s / 2147483648.0;
    return which == 0 ? 0.9 * exp(-9 * at) * sin(2 * M_PI * (55 + 160 * exp(-30 * at)) * at) : which == 2 ? 0.6 * exp(-18 * at) * (0.6 * noise + 0.4 * sin(2 * M_PI * 190 * at)) : 0.15 * exp(-60 * at) * noise;
}
enum { NUMBERS, BEAT, SINE, NOISE };
static void record(unsigned blocks, int what) {           // by hand, from the RECORD page
    if (view != VIEW_RECORD) page(VIEW_RECORD);
    press(KEY_BLUE); if (asked) press(KEY_BLUE);
    for (unsigned b = 0; b < blocks; ++b) {
        if (what == NUMBERS) numbered(1);
        else for (int k = 0; k < 64; ++k) {
            double t = (b * 64.0 + k) / 44100, v = what == BEAT ? beat_at(t) * 0.1 : what == SINE ? 0.5 * sin(2 * M_PI * 441 * t) : (int)random_word() / 2147483648.0 * 0.5;
            host_in[2 * k] = (int)(v * 2147483647.0); host_in[2 * k + 1] = what == SINE ? host_in[2 * k] : host_in[2 * k] / 2;
        }
        stage();
    }
    press(KEY_BLUE); for (int k = 0; k < 200 && rec.state != BC_IDLE; ++k) stage();
    frames(1);
    CHECK(rec.state == BC_IDLE && rec.current < 2 && now().frames == blocks * 64, "recorded");
}
static void good(const char* where) {                     // what must hold at any moment
    CHECK(rec.current <= 2 && rec.state <= 3, where);
    for (int b = 0; b < 2; ++b) {
        const BcSample& s = rec.s[b];
        if (!s.frames) continue;
        BcKept k; bc_clear(&k, sizeof k); k.audio = 1; k.frames = s.frames; k.start = s.start; k.end = s.end; k.sheet = s.sheet;
        CHECK(bc_kept_good(&k), where);
    }
}
static unsigned char *memory[3];
static void power_on() {                                  // the unit started again: the disk alone is left
    memset(&rec, 0, sizeof rec); memset(&engine, 0, sizeof engine); memset(&play, 0, sizeof play); memset(&store, 0, sizeof store); memset(&ui, 0, sizeof ui); memset(&shorter, 0, sizeof shorter); memset(&lift, 0, sizeof lift); memset(&work, 0, sizeof work); memset(&pair, 0, sizeof pair); tone.which = tone.dry = tone.applied = 0; tone.amount = 20; kit_ticket = kit_wait = 0; mon_mode = BC_MON_AUTO; mon_level = 0; mon_page = 0;
    BcSettings first = {0, 2, 1, -36}; set = first;
    view = asked = asks = clicks = 0; for (int k = 0; k < 8; ++k) turned[k] = 0;
    memset(memory[0], 0x55, BC_MEMORY); memset(memory[1], 0x55, BC_MEMORY);
    butcher_shown(8, OP1F_SHOWN_UP);
    for (int k = 0; k < 3000 && store.boot != BC_READY; ++k) { frames(1); if (power_at >= 0 && disk_ops > power_at + 400) break; }
}
static void rest(int n = 1200) { for (int k = 0; k < n; ++k) { frames(1); if (power_at >= 0 && disk_ops > power_at + 200) break; } }   // twenty seconds
static unsigned long long hash(const void* p, size_t n) { const unsigned char* b = (const unsigned char*)p; unsigned long long h = 1469598103934665603ull; for (size_t k = 0; k < n; ++k) h = (h ^ b[k]) * 1099511628211ull; return h; }
static unsigned long long sound() { return rec.current < 2 && now().frames ? hash(now().pcm, now().frames * 4) : 0; }

static void test_recorder() {                             // phase 1's behaviour, once each
    press(KEY_BLUE); stage(); CHECK(rec.state == BC_RECORDING, "records"); numbered(1); stage(); press(KEY_ORANGE); stage(); frames(1); CHECK(rec.state == BC_IDLE && rec.current == BC_NONE, "cancelled: no sample");
    record(300, NUMBERS); unsigned long long first = sound(); bool right = true;
    for (unsigned n = 1; n < now().frames; ++n) right &= number_at(now().pcm + 2 * n) == ((number_at(now().pcm) + n) & 0xffffff);
    CHECK(right, "every frame in order");
    press(KEY_BLUE); CHECK(asked == ASKED_RECORD && rec.state == BC_IDLE, "it asks"); frame("05-record-question"); press(KEY_ORANGE); CHECK(!asked, "no");
    press(KEY_BLUE); press(KEY_BLUE); for (int k = 0; k < 400; ++k) { numbered(1); stage(); if (k == 200) frame("03-recording"); } press(KEY_T1); CHECK(view == VIEW_RECORD, "no other page while recording"); press(KEY_ORANGE); stage(); frames(1);
    CHECK(sound() == first, "cancelled: the sample before is whole");
    record(120, NUMBERS); press(KEY_WHITE); stage(); frames(1); CHECK(sound() == first, "the sample before comes back");
    turn(TAN_KNOB, 1); turn(WHITE_KNOB, 24); CHECK(set.threshold == -12, "threshold");
    for (int p = 0; p < 4; ++p) for (unsigned waits : {173u, 345u, 346u, 900u}) for (unsigned goes : {20u, 400u}) {
        while ((int)set.pre != p) turn(ORANGE_KNOB, p < (int)set.pre ? -1 : 1);
        press(KEY_BLUE); if (asked) press(KEY_BLUE);
        for (unsigned k = 0; k < waits; ++k) { numbered(0); stage(); }
        CHECK(rec.state == BC_ARMED, "it waits"); if (p == 2 && waits == 900) { ms_now |= 256; frame("04-armed"); }
        unsigned starts = clock_block; for (unsigned k = 0; k <= goes; ++k) { numbered(1); stage(); }
        press(KEY_BLUE); for (int k = 0; k < 200 && rec.state != BC_IDLE; ++k) stage(); frames(1);
        static const unsigned PRE[4] = {0, 69, 172, 345}; unsigned pre = PRE[p] < waits ? PRE[p] : waits; right = now().frames == (pre + 1 + goes) * 64;
        for (unsigned n = 0; right && n < now().frames; ++n) right = number_at(now().pcm + 2 * n) == (((starts - pre) * 64 + n) & 0xffffff);
        CHECK(right, "pre-roll in order");
    }
    press(KEY_BLUE); press(KEY_BLUE); stage(); CHECK(rec.state == BC_ARMED, "armed"); butcher_shown(8, 0); stage(); frames(1); CHECK(rec.state == BC_IDLE, "disarmed with the page"); butcher_shown(8, OP1F_SHOWN_UP);
    turn(TAN_KNOB, -1);
}

static void test_voices() {
    record(3000, SINE); page(VIEW_PLAY); good("new"); quiet();
    BcSheet& h = now().sheet; BcChop& c = h.c[0];
    std::vector<double> y = play_out(0);
    CHECK(y.size() / 256 == 3000 && fabs(pitch_of(y, 2000, 300000) - 441) < 0.5, "whole, at its own pitch");
    CHECK(fabs(rms(y, 1000, 300000, 0) - 0.25 * sqrt(0.5)) < 0.001, "6 dB down, as before");
    bool bits = true; { render(0, OP1F_VOICE_BEGINS); for (int b = 1; b < 50; ++b) { render(0, 0); if (b > 1) for (int k = 0; k < 64; ++k) bits &= out[4 * k + 2] == now().pcm[2 * (b * 64 + k)] * 32768; } quiet(); }
    CHECK(bits, "the middle to the bit");
    for (int st : {-24, -12, -5, 7, 12, 24}) { c.semis = (signed char)st; y = play_out(0); CHECK(fabs(pitch_of(y, 3000, 80000) / (441 * pow(2, st / 12.0)) - 1) < 0.002, "pitch"); CHECK(fabs(y.size() / 256.0 - 3000 / pow(2, st / 12.0)) < 2, "and length"); }
    c.semis = 0; c.cents = 50; CHECK(fabs(pitch_of(play_out(0), 3000, 300000) / 441 - pow(2, 50 / 1200.0)) < 0.001, "fine"); c.cents = 0;
    play.chromatic = 1; CHECK(fabs(pitch_of(play_out(BC_ROOT), 3000, 99999) - 441) < 0.5 && fabs(pitch_of(play_out(BC_ROOT + 12), 3000, 99999) - 882) < 1, "notes from the root"); play.octave = -1; CHECK(fabs(pitch_of(play_out(BC_ROOT), 3000, 99999) - 220.5) < 0.5, "octave"); play.octave = 0; play.chromatic = 0;
    c.level = -12; c.pan = 50; y = play_out(0); CHECK(rms(y, 1000, 90000, 0) < 1e-6 && fabs(rms(y, 1000, 90000, 1) / 0.17678 - pow(10, -0.6)) < 0.01, "volume and pan"); c.level = 0; c.pan = 0;
    c.attack = 13; y = play_out(0); CHECK(fabs(rms(y, 4300, 4500, 0) / 0.17678 - 0.5) < 0.05 && rms(y, 9000, 20000, 0) > 0.17, "100 ms of attack"); c.attack = 0;
    c.release = 13; y = play_out(0, 100); CHECK(fabs((double)y.size() / 256 - 100 - 4410 / 64.0) < 3, "100 ms of release"); c.release = 0;
    CHECK(play_out(0, 10).size() / 256 <= 12, "gated: let go, it ends"); c.mode = BC_ONE_SHOT; CHECK(play_out(0, 10).size() / 256 == 3000, "one shot: it plays on"); c.mode = 0;
    c.filter = BC_FILTER_LOW; c.cutoff = 63; CHECK(fabs(rms(play_out(0), 1000, 90000, 0) / 0.17678 - 1) < 0.02, "open"); c.cutoff = 10; CHECK(rms(play_out(0), 4000, 90000, 0) < 0.02, "low pass closes");
    c.filter = BC_FILTER_HIGH; CHECK(fabs(rms(play_out(0), 4000, 90000, 0) / 0.17678 - 1) < 0.1, "high pass lets it by"); c.cutoff = 50; CHECK(rms(play_out(0), 4000, 90000, 0) < 0.01, "or not"); c.filter = 0; c.cutoff = 63;
    record(900, NUMBERS); BcSheet& g = now().sheet; g.c[0].reverse = 1; render(0, OP1F_VOICE_BEGINS); render(0, 0); render(0, 0); bits = true;
    for (int k = 0; k < 64; ++k) bits &= out[4 * k + 2] == now().pcm[2 * (900 * 64 - 1 - 128 - k)] * 32768; CHECK(bits, "reverse, to the bit"); quiet(); g.c[0].reverse = 0;
    // every filter wide open to the resonance, every pitch, against the ends of the buffer: no wrap, no step outside (the sanitizer's)
    record(700, NOISE); bool tame = true;
    for (int n = 0; n < 4000; ++n) {
        BcChop& a = now().sheet.c[0]; a.semis = (signed char)((int)below(49) - 24); a.reverse = (unsigned char)below(2); a.filter = (unsigned char)below(4); a.cutoff = (unsigned char)below(64); a.reso = (unsigned char)below(16); a.level = (signed char)((int)below(61) - 48); a.attack = (unsigned char)below(24); a.release = (unsigned char)below(24);
        now().start = below(700 * 64 - 441); now().end = now().start + 441 + below(700 * 64 - 441 - now().start + 1); play.master = (int)below(49) - 24; play.chromatic = below(2);
        unsigned let = below(20); for (unsigned b = 0; b < 30; ++b) render(n & 7, (b ? 0 : OP1F_VOICE_BEGINS) | (b == let ? OP1F_VOICE_ENDS : 0), below(24));
        for (int k = 0; k < 4; ++k) tame &= now().pcm[k] <= 32767;
    }
    CHECK(tame, "anything goes"); play.chromatic = 0; play.master = 0; quiet();
    { int x[64], low[2] = {0, 0}, last = 0; double peak = 0; for (int b = 0; b < 300; ++b) { for (int k = 0; k < 64; ++k) x[k] = ((b * 64 + k) / 50) & 1 ? 32767 : -32768; bc_filter(x, low, BC_FILTER_LOW, &BC_FILTERS[3 * (16 * 38 + 15)], BC_DAMPING[15]); for (int k = 0; k < 64; ++k) { if (abs(x[k] - last) > 60000) peak = 1; last = x[k]; } } CHECK(peak == 0, "full scale into full resonance is held, never turned over"); }

    // chokes, mono, the same key again, a voice taken: the old note ends within a block, without a step
    record(2000, SINE); page(VIEW_PLAY); bc_equal(&now(), 4, 0); for (int k = 0; k < 4; ++k) now().sheet.c[k].mode = 1;
    now().sheet.c[0].choke = now().sheet.c[1].choke = 2; play.mono = 0;
    render(0, 1, 0); render(0, 0); render(1, 1, 1); render(0, 0); CHECK(render(0, 0) == 0 && render(1, 0) == 1, "a choke group"); render(2, 1, 2); CHECK(render(1, 0) == 1 && render(2, 0) == 1, "and no other chop");
    render(3, 1, 2); render(2, 0); CHECK(render(2, 0) == 0, "the same key again"); play.mono = 1; render(4, 1, 3); for (int v = 1; v < 4; ++v) { render(v, 0); CHECK(render(v, 0) == 0, "mono"); } play.mono = 0; quiet();
    CHECK(render(0, 1, 9) == 0, "a key without a chop is silent");
    for (int n = 0; n < 40; ++n) { render(0, 1, below(4)); for (unsigned k = below(30); k--;) render(0, 0); int before = out[254], steps = 0, at = before; render(0, 1, below(4)); for (int k = 0; k < 128; ++k) { steps = bc_high(steps, abs((out[2 * k] >> 8) - (at >> 8))); at = out[2 * k]; } CHECK(steps < (1 << 23) / 12, "a voice taken over does not click"); }
    quiet(); play.velocity = 1; render(0, 1, 0, 0x40000000); for (int b = 0; b < 40; ++b) render(0, 0); int soft = 0; for (int k = 0; k < 128; ++k) soft = bc_high(soft, out[2 * k]); CHECK(fabs(soft / 2147483648.0 / 0.25 - 64 / 127.0) < 0.05, "velocity"); play.velocity = 0; quiet();
}

static void test_chops() {
    record(5512, BEAT); rest(60); page(VIEW_CHOP); BcSample& s = now(); BcSheet& h = s.sheet;   // 8 s: 32 hits, 23 cuts at most
    unsigned long long before = sound(); frame("10-chop-none");
    press(KEY_BLUE); CHECK(h.count == 2 && h.c[0].end == h.c[1].start && h.selected == 1 && h.c[1].mode == BC_ONE_SHOT, "dark blue cuts the chop in the middle");
    unsigned at = h.c[1].start; turn(TAN_KNOB, 3); CHECK(h.c[1].start > at && h.c[0].end == h.c[1].start, "tan moves the cut"); at = h.c[1].start; turn(TAN_KNOB, -1, 1); CHECK(h.c[1].start < at, "finely with shift");
    at = h.c[1].end; turn(ORANGE_KNOB, -4); CHECK(h.c[1].end < at, "orange moves the end"); frame("11-chop-two"); press(KEY_ORANGE); CHECK(h.c[1].end == at && ui.redo, "orange click takes it back"); press(KEY_ORANGE); CHECK(h.c[1].end < at && !ui.redo, "and again: done again"); press(KEY_ORANGE);
    press(KEY_WHITE); CHECK(h.count == 0 && h.c[0].mode == BC_GATED, "joined"); press(KEY_ORANGE); CHECK(h.count == 2, "undone");
    unsigned kept = h.c[1].start; press(KEY_TAN); CHECK(ui.slicing && h.count == 8, "tan click slices at once"); bool right = true;
    turn(WHITE_KNOB, 8); CHECK(h.count == 16, "white: how many"); for (unsigned k = 0; k < 16; ++k) right &= abs((int)h.c[k].start - (int)(s.frames * (unsigned long long)k / 16)) <= BC_SNAP_MOST && h.c[k].end == (k < 15 ? h.c[k + 1].start : s.end); CHECK(right, "equal parts"); frame("12-slice-equal");
    press(KEY_ORANGE); CHECK(!ui.slicing && h.count == 2 && h.c[1].start == kept, "cancel brings back what was there");
    press(KEY_TAN); turn(TAN_KNOB, 1); CHECK(ui.method == BY_HITS && h.count == 16, "the strongest hits"); int found = 0; double strong = 0;
    for (unsigned k = 1; k < h.count; ++k) { double t = h.c[k].start / 44100.0, off = t - floor(t / 0.25 + 0.5) * 0.25; found += off > -0.006 && off < 0.002; int n = (int)floor(t / 0.25 + 0.5) & 3; strong += n == 0 || n == 2; }
    CHECK(found == 15 && strong == 15, "each cut just before its hit, kicks and snares first"); frame("13-slice-hits");
    press(KEY_BLUE); CHECK(!ui.slicing && h.count == 16, "kept"); h.c[3].semis = 5; press(KEY_TAN); turn(WHITE_KNOB, 99); CHECK(h.count > 16 && h.c[3].semis == 5, "a key keeps its settings"); press(KEY_BLUE); press(KEY_ORANGE); CHECK(h.count == 16, "and it can be undone");
    press(KEY_TAN); turn(TAN_KNOB, 9); CHECK(engine.lazy == BC_LAZY_ARMED, "by ear"); frame("14-slice-by-ear");
    unsigned cut_at[5]; render(0, 1, 3); render(0, OP1F_VOICE_ENDS); for (int k = 0; k < 5; ++k) { for (int b = 0; b < 300 + 90 * k; ++b) { render(0, 0); if (b == 5) render(1, 0); } cut_at[k] = (unsigned)engine.v[0].at; CHECK(render(1 + k % 2, 1, 7) == 0, "a cutting key is silent"); }
    frame("15-slice-tapping"); press(KEY_BLUE); frames(2); right = h.count == 6 && !ui.slicing; for (int k = 0; k < 5; ++k) right &= abs((int)h.c[k + 1].start - (int)cut_at[k]) <= BC_SNAP_MOST; CHECK(right && engine.lazy == BC_LAZY_OFF, "DONE: cut where the keys fell");
    press(KEY_TAN); CHECK(engine.lazy == BC_LAZY_ARMED, "by ear again"); press(KEY_ORANGE); CHECK(engine.lazy == BC_LAZY_OFF && h.count == 6, "cancelled"); quiet(); ui.notice = 0;
    render(2, 1, 4); for (int b = 0; b < 150; ++b) render(2, 0, 4); frames(1); CHECK(h.selected == 4, "a key chooses its chop"); frame("16-chop-playing"); frame("17-chop-shift", 1); quiet();
    render(0, 1, 20); frames(1); CHECK(ui.notice && !strcmp(ui.notice, "NO CHOP ON KEY C#4"), "a key without one says so"); quiet(); ui.notice = 0;
    turn(BLUE_KNOB, 2); frame("18-chop-zoomed"); turn(BLUE_KNOB, -2);
    page(VIEW_EDIT); ui.notice = 0; turn(BLUE_KNOB, -3); turn(WHITE_KNOB, -4); turn(ORANGE_KNOB, 10); CHECK(h.c[4].semis == -3 && h.c[4].level == -4 && h.c[4].pan == 20, "first row"); frame("20-edit-sound");
    press(KEY_T1 + 2); at = h.c[4].start; unsigned other = h.c[3].end; turn(TAN_KNOB, 5); turn(BLUE_KNOB, 4); CHECK(h.c[4].start > at && h.c[3].end == other && h.c[4].attack == 4, "second row: its own start, the neighbour stays"); press(KEY_TAN); press(KEY_WHITE); CHECK(h.c[4].reverse == 1 && h.c[4].mode == BC_GATED, "reversed, gated"); render(0, 1, 4); for (int b = 0; b < 60; ++b) render(0, 0, 4); frame("21-edit-shape"); quiet(); press(KEY_WHITE);
    press(KEY_T1 + 2); turn(TAN_KNOB, -20); turn(WHITE_KNOB, 6); turn(ORANGE_KNOB, 2); CHECK(h.c[4].filter == BC_FILTER_LOW && h.c[4].cutoff == 43 && h.c[4].reso == 6 && h.c[4].choke == 2, "third row"); frame("22-edit-filter");
    press(KEY_BLUE); CHECK(h.c[0].semis == -3 && h.c[23].cutoff == 43 && h.c[0].start == 0, "to all, not their places"); press(KEY_ORANGE); CHECK(h.c[0].semis == 0 && h.c[4].semis == -3, "undone"); ui.notice = 0;
    page(VIEW_PLAY); play.mono = 1; render(0, 1, 4); for (int b = 0; b < 100; ++b) render(0, 0, 4); frame("30-play-chops"); press(KEY_ORANGE); render(0, 0, 4); CHECK(render(0, 0, 4) == 0, "orange stops what sounds");
    turn(BLUE_KNOB, 1); turn(TAN_KNOB, 1); CHECK(play.chromatic && !play.mono && play.chosen, "notes, poly"); render(0, 1, 9); for (int b = 0; b < 30; ++b) render(0, 0, 9); frame("31-play-notes"); quiet(); turn(BLUE_KNOB, -1);
    page(VIEW_TRIM); turn(TAN_KNOB, 12); turn(WHITE_KNOB, -20); ui.notice = 0; frame("06-trim"); turn(BLUE_KNOB, 3); frame("07-trim-zoomed"); frame("08-trim-shift", 1); turn(BLUE_KNOB, -3); press(KEY_WHITE); CHECK(s.start == 0 && s.end == s.frames, "reset"); press(KEY_ORANGE); CHECK(s.start > 0, "undone"); press(KEY_ORANGE);
    CHECK(sound() == before, "the recording was never changed"); page(VIEW_RECORD); ui.notice = 0; frame("02-record-ready");
    static const char* const GUIDES[7] = {"50-help-record", "51-help-trim", "52-help-chop", "53-help-edit", "54-help-play", "55-help-projects", "58-help-color"};
    for (unsigned v = 0; v < 7; ++v) { page(v); CHECK(key(OP1F_DOWN, KEY_HELP) == 1 && help, "HELP held"); frame(GUIDES[v]); int master = play.master; press(KEY_WHITE); Op1fInput e = {40, OP1F_TURN, 3, 1024, 1, 0, 0, 1, 0, 1}; butcher_input(&e); frames(1); if (!v) frame("57-help-keys"); CHECK(play.master == master && s.sheet.count == 6 && view == v, "nothing changes under the guide"); CHECK(key(OP1F_UP, KEY_HELP) == 0 && !help, "let go"); }
    page(VIEW_CHOP); ui.method = BY_EQUAL; press(KEY_TAN); key(OP1F_DOWN, KEY_HELP); frame("56-help-slice"); key(OP1F_UP, KEY_HELP); press(KEY_ORANGE);
    for (int n = 0; n < 30000 && failures < 10; ++n) {    // anything on any page, notes in between
        unsigned w = below(40);
        if (w < 14) turn(below(4), (int)below(15) - 7, below(2)); else if (w < 22) press(KEY_BLUE + below(4), below(5) == 0); else if (w < 25) press(KEY_T1 + below(4));
        else if (w < 36) render(below(8), below(3) ? 0 : below(16), below(24)); else if (w < 39) { numbered(1); stage(); } else if (!below(60)) frame();
        store.want_delete = store.want_load = 0; if (below(40) == 0) help = 0;
        good("at random");
    }
    quiet();
}

// The unit's side of a note, as the firmware and base 63 have it: a key takes a free voice and marks it busy; only a
// busy voice is rendered; its render's 0 frees it; a key let go reaches its voice only while that is busy with that
// key; starts and releases are counted, and the next render is told what is new. Out comes the sound, voices summed.
struct Unit {
    struct { int busy, key; unsigned begins, ends, seen_b, seen_e, age; } v[8]; unsigned clock;
    std::vector<double> sound;
    Unit() { memset(v, 0, sizeof v); clock = 0; }
    void down(int k) { int n = -1; for (int j = 0; j < 8; ++j) if (!v[j].busy) { n = j; break; } if (n < 0) { n = 0; for (int j = 1; j < 8; ++j) if (v[j].age < v[n].age) n = j; } v[n].busy = 1; v[n].key = k; v[n].age = ++clock; ++v[n].begins; }
    void up(int k) { for (auto& o : v) if (o.busy && o.key == k) ++o.ends; }
    void run(unsigned blocks) {
        while (blocks--) {
            double mix[128] = {0};
            for (int j = 0; j < 8; ++j) if (v[j].busy) {
                unsigned e = (v[j].begins != v[j].seen_b ? OP1F_VOICE_BEGINS : 0) | (v[j].ends != v[j].seen_e ? OP1F_VOICE_ENDS : 0);
                v[j].seen_b = v[j].begins; v[j].seen_e = v[j].ends;
                v[j].busy = render(j, e, v[j].key) != 0;
                for (int k = 0; k < 64; ++k) { mix[2 * k] += out[4 * k + 2]; mix[2 * k + 1] += out[4 * k + 3]; }
            }
            sound.insert(sound.end(), mix, mix + 128);
        }
    }
    int sounding() const { int n = 0; for (auto& o : v) n += o.busy; return n; }
};
// How many frames from `at` on are the recording's own from `from` on, to the bit.
static unsigned same(const std::vector<double>& y, size_t at, unsigned from, unsigned most) {
    unsigned n = 0; while (n < most && 2 * (at + n) + 1 < y.size() && y[2 * (at + n)] == now().pcm[2 * (from + n)] * 32768.0 && y[2 * (at + n) + 1] == now().pcm[2 * (from + n) + 1] * 32768.0) ++n; return n;
}

static void test_playing() {                              // what is heard of chops, tapped and held, on a short and a 60 s recording
    for (unsigned blocks : {1800u, (unsigned)BC_BLOCKS - 3u}) {
        record(blocks, NUMBERS); page(VIEW_CHOP); set.snap = 1; ui.method = BY_EQUAL; ui.pieces = 8; press(KEY_TAN); press(KEY_BLUE); play.mono = 0; BcSheet& h = now().sheet;
        CHECK(h.count == 8 && h.c[7].end == now().frames, "eight chops, the last to the recording's end");
        for (int k : {0, 3, 7}) {                         // a tap of 60 ms: the whole chop, once
            unsigned size = h.c[k].end - h.c[k].start; Unit u; u.down(k); u.run(40); u.up(k); u.run(size / 64 + 40);
            unsigned heard = same(u.sound, 64, h.c[k].start + 64, size);
            CHECK(heard >= size - 64 - 128, "a tapped chop plays from its start to its end"); if (heard < size - 192) printf("  tapped key %d: %u of %u frames\n", k, heard, size);
            CHECK(!u.sounding() && same(u.sound, size, 0, 1) == 0, "and then no more");
        }
        unsigned half = (h.c[1].end - h.c[1].start) / 128; h.c[1].mode = BC_GATED; { Unit u; u.down(1); u.run(half); CHECK(same(u.sound, 64, h.c[1].start + 64, half * 64 - 64) == half * 64 - 64, "gated: it plays while held"); u.up(1); u.run(3); CHECK(!u.sounding(), "and ends with the key"); } h.c[1].mode = BC_ONE_SHOT;
        { Unit u; for (int n = 0; n < 12; ++n) { u.down(2); u.run(20); u.up(2); u.run(9); } CHECK(u.sounding() == 1, "the same key again: one voice"); bool each = true; for (int n = 0; n < 12; ++n) each &= same(u.sound, n * 29 * 64 + 128, h.c[2].start + 128, 27 * 64) == 27 * 64; CHECK(each, "each time from the start"); }
        play.mono = 1; { Unit u; int at = 0; for (int k : {5, 1, 6, 1}) { u.down(k); u.run(25); u.up(k); u.run(5); CHECK(u.sounding() == 1 && same(u.sound, at * 64 + 128, h.c[k].start + 128, 28 * 64) == 28 * 64, "mono: only the new one"); at += 30; } } play.mono = 0; quiet();
    }
}

static void test_monitor() {                              // what is heard, what is recorded, and that neither holds the other
    auto hear = [](std::vector<int>* l) { Op1fBlock b = {36, 3, 2, 64, mix_l, mix_r, 0, tape, 0}; for (int k = 0; k < 64; ++k) { mix_l[k] = 1000000 * k; mix_r[k] = -1000000 * k; } butcher_hear(&b); if (l) for (int k = 0; k < 64; ++k) { l->push_back(mix_l[k] - 1000000 * k); l->push_back(mix_r[k] + 1000000 * k); } };
    auto silent = [&] { std::vector<int> y; for (int n = 0; n < 3; ++n) hear(&y); for (int v : y) if (v) return false; return true; };
    page(VIEW_RECORD); mon_mode = BC_MON_AUTO; mon_level = 0; if (set.threshold_mode) turn(TAN_KNOB, -1); for (int k = 0; k < 64; ++k) { host_in[2 * k] = 0x04000000 + k * 0x10000; host_in[2 * k + 1] = -0x02000000; }
    host_source = 3; host_route = 2; frames(1);
    CHECK(mon_mode == BC_MON_AUTO && silent(), "AUTO: silent while nothing is recorded");
    press(KEY_BLUE); if (asked) press(KEY_BLUE); stage(); frames(1); CHECK(rec.state == BC_RECORDING && monitoring() == BC_MON_HEARD, "recording: heard");
    std::vector<int> y; hear(&y); int jump = 0; for (size_t k = 2; k < y.size(); k += 2) jump = bc_high(jump, abs(y[k] - y[k - 2])); CHECK(jump < 0x04400000 / 20, "it comes in without a step"); y.clear(); hear(&y);
    bool right = true; for (int k = 0; k < 64; ++k) right &= abs(y[2 * k] - host_in[2 * k]) <= 32 && abs(y[2 * k + 1] - host_in[2 * k + 1]) <= 32; CHECK(right, "at its own level, left and right, on top of the mix");
    turn(BLUE_KNOB, 6, 1); CHECK(mon_level == 6, "shift: the monitor's level"); hear(0); y.clear(); hear(&y); CHECK(fabs(y[0] / (double)host_in[0] - pow(10, 0.3)) < 0.001, "louder in the ear");
    frame("03-recording-live"); for (int n = 0; n < 40; ++n) { hear(0); stage(); } host_route = 0; hear(0); CHECK(silent() && monitoring() == BC_MON_KEY, "the unit's input key has it already: never twice"); host_route = 2; hear(0); hear(0);
    press(KEY_BLUE); for (int k = 0; k < 200 && rec.state != BC_IDLE; ++k) stage(); frames(1); hear(0); CHECK(silent(), "and stops with the recording");
    right = now().frames == 41 * 64; for (unsigned n = 0; right && n < now().frames; ++n) right = now().pcm[2 * n] == bc_16(host_in[2 * (n & 63)]) && now().pcm[2 * n + 1] == bc_16(host_in[2 * (n & 63) + 1]); CHECK(right, "the recording is the input, untouched by monitor and level");
    turn(BLUE_KNOB, 1); CHECK(mon_mode == BC_MON_ON, "ON"); frames(1); hear(0); CHECK(!silent(), "heard on the RECORD page"); host_source = 0; host_speaker = 1; hear(0); CHECK(silent() && monitoring() == BC_MON_SPEAKER, "the microphone never into the speaker"); ui.notice = 0; frame("02b-mic-speaker"); host_speaker = 0; hear(0); CHECK(!silent(), "with a cable in, it is heard");
    page(VIEW_TRIM); frames(1); hear(0); CHECK(silent(), "not on other pages"); page(VIEW_RECORD); host_source = 4; frames(1); CHECK(silent() && monitoring() == BC_MON_SILENT + BC_MON_OWN, "the unit's own mix is never added to itself"); frame("02c-own-mix");
    host_source = 3; turn(BLUE_KNOB, -1); turn(BLUE_KNOB, -1); frames(1); CHECK(mon_mode == BC_MON_OFF && silent(), "OFF"); press(KEY_BLUE); press(KEY_BLUE); stage(); hear(0); CHECK(rec.state == BC_RECORDING && silent(), "OFF stays off while recording"); press(KEY_ORANGE); stage(); frames(1);
    for (int k = 0; k < 64; ++k) host_in[2 * k] = host_in[2 * k + 1] = k & 1 ? 0x7fffffff : (int)0x80000000; { int l[64], q[64], g = bc_mon_gain(24); for (int k = 0; k < 64; ++k) l[k] = q[k] = k & 1 ? 0x7fffffff : (int)0x80000000; bc_mon_add(l, q, host_in, &g, g); bool held = true; for (int k = 0; k < 64; ++k) held &= (l[k] < 0) == !(k & 1); CHECK(held, "full scale and +24 dB: held at the rails, never turned over"); }
    turn(BLUE_KNOB, 1); turn(BLUE_KNOB, -6, 1); host_source = 0; host_speaker = 1; frames(1);
}

static void truncate_it() { press(KEY_TAN); CHECK(asked == ASKED_TRUNCATE, "it asks"); press(KEY_BLUE); for (int k = 0; k < 400 && (shorter.on || !k); ++k) frames(1); frames(1); }

static void test_truncate() {
    record(3000, NUMBERS); play.chromatic = play.velocity = 0; page(VIEW_CHOP); ui.method = BY_EQUAL; ui.pieces = 10; press(KEY_TAN); press(KEY_BLUE); BcSample& full = now(); BcSheet h = full.sheet; unsigned long long whole = sound();
    for (int k = 0; k < 10; ++k) { full.sheet.c[k].semis = (signed char)k; full.sheet.c[k].choke = (unsigned char)(k & 3); } full.sheet.selected = 5; h = full.sheet;
    page(VIEW_TRIM); press(KEY_TAN); CHECK(!asked, "nothing to truncate, nothing asked");
    // from the middle of chop 3 to shortly after the start of chop 8: 3 is cut, 4 to 7 stay, 8 has less than 10 ms left
    full.start = (h.c[2].start + h.c[2].end) / 2 + 7; full.end = h.c[7].start + 300; unsigned a = full.start, b = full.end, first = number_at(full.pcm + 2 * a); ui.notice = 0; frame("08b-trim-truncate");
    press(KEY_TAN); frame("09a-truncate-question"); press(KEY_ORANGE); frames(1); CHECK(!shorter.on && sound() == whole, "no: nothing happens");
    render(0, 1, 5); truncate_it(); BcSample& t = now(); CHECK(&t != &full && t.frames == ((b - a + 63) & ~63u) && t.start == 0 && t.end <= t.frames, "a recording of its own, from zero"); bool right = true;
    for (unsigned n = 0; n < t.frames; ++n) right &= n < b - a ? number_at(t.pcm + 2 * n) == ((first + n) & 0xffffff) : !t.pcm[2 * n] && !t.pcm[2 * n + 1]; CHECK(right, "every sample as it was, and nothing else");
    CHECK(t.sheet.count == 5 && t.sheet.selected == 3 && t.sheet.c[3].semis == 5, "the chops inside stay, the chosen one chosen"); for (unsigned k = 0; k < 5; ++k) { const BcChop &o = h.c[k + 2], &n = t.sheet.c[k]; right &= n.start == (k ? o.start - a : 0) && n.end == o.end - a && n.semis == o.semis && n.choke == o.choke && n.mode == o.mode; } CHECK(right, "each at its sound, with its settings");
    for (unsigned k = 0; k < t.blocks; ++k) { int m = 0; for (int j = 0; j < 128; ++j) { int x = t.pcm[128 * k + j]; m = bc_high(m, bc_high(x, ~x)); } right &= bc_peaks(&t)[k] == m; } CHECK(right && bc_is_whole(&t) == (t.end == b - a), "its waveform is its own");
    { page(VIEW_CHOP); Unit u; u.down(3); u.run(2); u.up(3); u.run(400); unsigned size = h.c[5].end - h.c[5].start; play.chromatic = 0; CHECK(size > 0 && u.sounding() == 0, "a chop plays and ends"); } quiet(); page(VIEW_TRIM); ui.notice = 0; frame("09b-truncated");
    press(KEY_ORANGE); stage(); frames(2); CHECK(sound() == whole && now().sheet.count == 10 && now().start == a, "undo: the full take, its chops and markers"); press(KEY_ORANGE); stage(); frames(2); CHECK(now().sheet.count == 5, "redo"); press(KEY_ORANGE); stage(); frames(2);
    // one chop left is the sample itself with its settings; none left, the first one's
    full.start = h.c[4].start + 100; full.end = h.c[4].end - 100; truncate_it(); CHECK(now().sheet.count == 0 && now().sheet.c[0].semis == 4 && now().end == h.c[4].end - h.c[4].start - 200, "one chop left"); good("truncated");
    page(VIEW_RECORD); press(KEY_WHITE); stage(); frames(2); CHECK(sound() == whole, "SWAP brings the full take too");
    // the store: the power fails at every file operation of a truncate; what comes back is whole, and the full take is never lost
    page(VIEW_TRIM); long n = 0;
    for (long at = 0;; ++at) {
        disk.clear(); power_at = -1; power_on(); record(1300, NUMBERS); rest(300); unsigned long long before = sound(); page(VIEW_TRIM); now().start = 20000; now().end = 61111; rest(120); disk_ops = 0; power_at = at;
        truncate_it(); unsigned long long cut = sound(); rest(300); long done = disk_ops; power_at = -1; power_on(); good("after a power cut");
        unsigned long long got = sound(); page(VIEW_RECORD); press(KEY_WHITE); stage(); frames(2); unsigned long long other = sound();
        CHECK(got == cut ? other == before && now().start == 20000 : got == before, "the new one with the full take behind it, or the full take"); ++n; if (done <= at || failures > 5) break;
    }
    printf("truncate: power cut at %ld places\n", n);
}

static void lift_tape(unsigned n, unsigned from) { lifted.resize(2 * n); for (unsigned k = 0; k < n; ++k) { unsigned x = from + k; lifted[2 * k] = (short)((x & 0xfff) + 8192); lifted[2 * k + 1] = (short)-(int)(((x >> 12) & 0xfff) + 1); } }
static void drop_key(int held = 8) { CHECK(key(OP1F_DOWN, KEY_DROP) == 1, "DROP is BUTCHER's"); frames(held); CHECK(key(OP1F_UP, KEY_DROP) == 1, "its way up too"); frames(1); }
static void drop_done() { for (int k = 0; k < 2000 && lift.job; ++k) frames(1); frames(2); }
static bool is_lift(const BcSample& s, unsigned n, unsigned from, bool stereo = true) { bool right = s.frames == ((n + 63) & ~63u) && s.start == 0 && s.end == n; for (unsigned k = 0; right && k < s.frames; ++k) { short l = k < n ? (short)(((from + k) & 0xfff) + 8192) : 0, r = k < n ? (short)-(int)((((from + k) >> 12) & 0xfff) + 1) : 0; right = s.pcm[2 * k] == l && s.pcm[2 * k + 1] == (stereo ? r : l); } return right; }
static void test_drop() {
    for (unsigned k = 0; k < 1764000; ++k) kit[k] = (short)(k * 7 + 3);
    const unsigned long long own = hash(kit, 3528000); disk.clear(); power_on(); frames(2);
    CHECK(key(OP1F_DOWN_SHIFT, KEY_DROP) == 0 && key(OP1F_DOWN, 10) == 0, "shift and DROP, and LIFT, stay the unit's"); lifted.clear(); drop_key(); drop_done(); CHECK(!lift.job && rec.current == BC_NONE && !rec.loading && hash(kit, 3528000) == own && !strncmp(ui.notice, "NOTHING LIFTED", 14), "nothing lifted: said"); frame("50-nothing-lifted");
    lift_tape(100000, 500); drop_key(); CHECK(lift.job && !asked, "an empty BUTCHER asks nothing"); frame("51-importing"); long w = written_files; while (lift.job && failures < 9) frames(1); CHECK(written_files == w, "nothing is written meanwhile");
    CHECK(view == VIEW_TRIM && is_lift(now(), 100000, 500) && !now().sheet.count && play.mono == 1 && !rec.loading, "every sample of it, on TRIM"); CHECK(hash(kit, 3528000) == own, "the kit's own sound is back"); unsigned m = kit_marks; frame("52-imported"); press(KEY_T1 + 1); frames(1); CHECK(kit_marks == m + 1, "and the unit keeps it, told once"); press(KEY_T1 + 1); CHECK(kit_marks == m + 1, "once");
    bool right = true; for (unsigned k = 0; k < now().blocks; ++k) { int h = 0; for (int j = 0; j < 128; ++j) { int x = now().pcm[128 * k + j]; h = bc_high(h, bc_high(x, ~x)); } right &= bc_peaks(&now())[k] == h; } CHECK(right, "its waveform");
    rest(400); unsigned long long first = sound(); power_on(); CHECK(sound() == first && now().end == 100000, "kept over a restart");
    // over a take: asks, no leaves all, yes keeps the take behind SWAP; a project of it stays
    record(3000, NUMBERS); unsigned long long take = sound(); rest(400); page(VIEW_PROJECTS); press(KEY_WHITE); rest(100); lift_tape(250001, 9000); drop_key(); CHECK(asked == ASKED_DROP && drops == 1, "asks first"); rest(60); frame("53-drop-question"); press(KEY_ORANGE); drop_done(); CHECK(!asked && !lift.job && !rec.loading && sound() == take && hash(kit, 3528000) == own && drops == 1, "no"); drop_key(); press(KEY_T1 + 1); drop_done(); CHECK(view == VIEW_CHOP && !asked && hash(kit, 3528000) == own, "another page: no"); drop_key(1); press(KEY_BLUE); CHECK(asked == ASKED_DROP && drops == 1, "a yes before there is room waits"); frames(8); butcher_shown(8, 0); frames(20); butcher_shown(8, OP1F_SHOWN_UP); CHECK(!asked && !lift.job && hash(kit, 3528000) == own, "the page gone: no"); drop_key(); press(KEY_BLUE); drop_done(); CHECK(view == VIEW_TRIM && is_lift(now(), 250001, 9000) && hash(kit, 3528000) == own, "yes"); rest(400);
    page(VIEW_RECORD); press(KEY_WHITE); stage(); frames(2); CHECK(sound() == take, "SWAP: the take"); press(KEY_WHITE); stage(); frames(2); CHECK(is_lift(now(), 250001, 9000), "and the lift"); page(VIEW_PROJECTS); press(KEY_BLUE); if (asked) press(KEY_BLUE); rest(200); CHECK(sound() == take, "the project is as it was");
    disk.clear(); power_on(); lift_tape(4000, 2); drop_key(1); CHECK(asked == ASKED_DROP, "a very short press asks too"); frame("53b-drop-question-empty"); frames(8); press(KEY_BLUE); drop_done(); CHECK(is_lift(now(), 4000, 2), "and drops");
    // refused at once, in the unit's turn, or never answered: both recordings and the kit as they were. The last take is a full one
    disk.clear(); power_on(); lift_tape(882000, 1); drop_key(); drop_done(); CHECK(is_lift(now(), 882000, 1) && lift.cut && strstr(ui.notice, "CUT OFF"), "twenty seconds; at the very end of the room it says so"); record(BC_BLOCKS, NUMBERS); record(700, NUMBERS); BcSample &last = rec.s[rec.current ^ 1]; unsigned long long a = sound(), b = hash(last.pcm, last.frames * 4); unsigned na = now().number, nb = last.number; CHECK(last.frames == (unsigned)BC_MOST_FRAMES, "a full one");
    auto same_as_before = [&](const char* what) { CHECK(sound() == a && hash(last.pcm, last.frames * 4) == b && now().number == na && last.number == nb && last.frames == (unsigned)BC_MOST_FRAMES && hash(kit, 3528000) == own && !rec.loading && !lift.job, what); };
    auto drop_yes = [&]() { drop_key(); CHECK(asked == ASKED_DROP, "asks"); press(KEY_BLUE); drop_done(); };
    lift_tape(882001, 1); drop_yes(); same_as_before("too long: refused, nothing changed"); CHECK(!strncmp(ui.notice, "TOO LONG", 8), "and said"); frame("54-too-long");
    lift_tape(5000, 1); kit_refuses = OP1F_BUSY; drop_yes(); kit_refuses = 0; same_as_before("busy"); kit_fails = OP1F_FAILED; drop_yes(); kit_fails = 0; same_as_before("failed in the unit's turn"); kit_never = 1; drop_yes(); kit_never = 0; kit_ticket = 0; same_as_before("never answered"); lift_tape(300, 1); drop_yes(); same_as_before("shorter than 10 ms");
    drop_key(); press(KEY_ORANGE); drop_done(); same_as_before("no");
    // a mono kit, and one with a small room
    kit_stereo = 0; kit_capacity = 529200; lift_tape(529300, 77); frames(1); drop_yes(); CHECK(is_lift(now(), 529200, 77, false) && lift.cut && strstr(ui.notice, "CUT OFF") && hash(kit, 3528000) == own, "one side, on both; what did not fit is said"); kit_stereo = 1; kit_capacity = 882000;
    // another sound loaded there while it is copied: that sound is left alone
    lift_tape(400000, 5); drop_yes(); lift_tape(400000, 6); drop_key(); press(KEY_BLUE); while (lift.job != BC_DROP_RETURNS) frames(1); memset(kit, 5, 3528000); kit_dropped = 0; unsigned long long other = hash(kit, 3528000); m = kit_marks; drop_done(); press(KEY_T1 + 1); CHECK(is_lift(now(), 400000, 6) && hash(kit, 3528000) == other && kit_marks == m, "another kit"); good("dropped");
    // the power fails at every file operation after a drop: the lift, or the take before it
    long n = 0;
    for (long at = 0;; ++at) {
        disk.clear(); power_at = -1; power_on(); record(1300, NUMBERS); rest(300); take = sound(); lift_tape(60000, 3); drop_key(); press(KEY_BLUE); disk_ops = 0; power_at = at; for (int k = 0; k < 400 && lift.job; ++k) frames(1); a = sound(); rest(300); long done = disk_ops; power_at = -1; power_on(); good("after a power cut"); CHECK(sound() == a || sound() == take, "a whole one"); ++n; if (done <= at || failures > 5) break;
    }
    printf("drop: power cut at %ld places\n", n);
}
static void test_trials() {                               // the trim page's keys
    disk.clear(); power_on(); record(6900, NUMBERS); page(VIEW_TRIM); play.chosen = 1; play.mono = 0; BcSample& s = now(); s.start = 12345; s.end = 400000; s.sheet.selected = 0; rest(400);
    BcSheet before = s.sheet; unsigned hits = engine.hits; long w = written_files, size = 400000 - 12345;
    for (unsigned k = 0; k < 24; ++k) {
        static const unsigned BACK[4] = {176400, 88200, 44100, 22050};
        unsigned from = k < 20 ? 12345 + (unsigned)(size * k / 20) : 400000 - BACK[k - 20];
        std::vector<double> y = play_out(k); unsigned at = engine.trial_at; size_t played = 0; for (size_t j = 0; 2 * j < y.size(); ++j) if (y[2 * j] != 0) played = j;
        CHECK(at <= from && from - at <= 1 && engine.trial_key == k, "it starts there"); CHECK(labs((long)(played / 2) - (long)(400000 - at)) < 4, "and stops at the end marker");
        if (k == 21) { bool right = true; for (unsigned j = 400; j < 5000; ++j) right &= fabs(y[4 * j + 2] * 65536 - s.pcm[2 * (at + j)]) < 2; CHECK(right, "at its own pitch, sample for sample"); CHECK(fabs(y[0]) < 0.01 && fabs(y[2]) < 0.02 && fabs(y[y.size() - 2]) < 0.01, "without a click"); }
    }
    rest(400); CHECK(engine.hits == hits && !memcmp(&before, &s.sheet, sizeof before) && written_files == w && !ui.dirty, "nothing changed, nothing written");
    s.start = 300000; frames(1); render(0, 1, 0); CHECK(engine.trial_at == 300000, "a moved marker counts at once"); frame("55-trim-hearing-start"); render(1, 1, 22); CHECK(engine.v[0].ending == 2 && engine.trial_at == 400000 - 44100, "one at a time"); frame("56-trim-hearing-end"); s.end = 400000 - 40000; unsigned b = 1; while (render(1, 0, 22)) ++b; CHECK(labs((long)b * 64 - 4100) < 200, "the end moved while it plays");
    s.start = 399000 - 40000; render(0, 1, 20); CHECK(engine.trial_at == s.start, "never before the start"); render(0, 0); render(0, 1, 19); CHECK(engine.trial_at >= s.start && engine.trial_at + BC_LEAST_FRAMES <= s.end, "nor past the end"); quiet();
    s.start = 12345; s.end = 400000; quiet(); ui.notice = 0; frames(1); frame("57-trim-idle"); page(VIEW_CHOP); unsigned t = engine.trials; render(0, 1, 5); CHECK(engine.trials == t && engine.hits + engine.misses > hits, "elsewhere the keys are the chops'"); quiet();
}
static void work_done() { for (int k = 0; k < 3000 && working(); ++k) frames(1); frames(1); }
static double loud(const short* p, unsigned n) {          // the ear of tools/butcher_color.py, both sides
    double t = 0;
    for (int c = 0; c < 2; ++c) { double h = 0, s = 0, a = 1 - exp(-2 * M_PI * 60 / 44100), b = 1 - exp(-2 * M_PI * 1500 / 44100); for (unsigned k = 0; k < n; ++k) { double v = p[2 * k + c]; h += a * (v - h); double u = v - h; s += b * (u - s); u += 0.58 * (u - s); t += u * u; } }
    return 10 * log10(t / n);
}
static void chop_up(unsigned n) { page(VIEW_CHOP); ui.method = BY_EQUAL; ui.pieces = n; press(KEY_TAN); press(KEY_BLUE); for (unsigned k = 0; k < n; ++k) now().sheet.c[k].semis = (signed char)k; now().sheet.selected = 2; }
static void test_color() {
    disk.clear(); power_on(); record(3000, BEAT); for (unsigned k = 0; k < now().frames * 2; ++k) now().pcm[k] = (short)(now().pcm[k] * 7); bc_peaks_of(&now(), 0, now().blocks); chop_up(8); now().start = 1000; now().end = 150000; rest(400);
    BcSample& was = now(); unsigned long long whole = sound(); BcSheet h = was.sheet; page(VIEW_COLOR); ui.notice = 0; frame("60-color-clean"); CHECK(!asked && !engine.set, "clean"); press(KEY_BLUE); CHECK(!asked, "nothing to write");
    std::vector<double> dry = play_out(1); CHECK(engine.trial_key == 1 && engine.trial_at == h.c[1].start && !engine.wet, "a chop, at its own pitch"); { bool right = true; for (unsigned j = 64; j < 9000; ++j) right &= fabs(dry[4 * j + 2] * 65536 - was.pcm[2 * (h.c[1].start + j)]) < 1.1; CHECK(right, "clean is the sample itself"); } CHECK(engine.hits == 0 || now().sheet.selected == 2, "the chosen chop stays");
    static const char* const NAME[4] = {"61-color-sp1200", "62-color-mpc60", "63-color-s950", "64-color-dirty"};
    for (unsigned c = 1; c <= 4; ++c) {
        turn(BLUE_KNOB, 1); CHECK(tone.which == c && engine.set, "a colour"); for (unsigned amount : {20u, 10u, 1u}) {
            tone.amount = amount; frames(1); long w = written_files; std::vector<double> first = play_out(0), y = play_out(1); CHECK(y.size() == dry.size() && sound() == whole && written_files == w, "heard, nothing written");
            render(0, 1, 1); ui.notice = 0; if (amount == 20) frame(NAME[c - 1]); quiet();
            static BcProcess p; static BcRecorder q; q = rec; q.ask = q.taken; CHECK(bc_process_begin(&p, &q, BC_DO_COLOR, tone_set()), "begins"); while (!bc_process_step(&p, &q)) {} BcSample& o = q.s[q.current]; CHECK(&q.s[q.current ^ 1].sheet != &o.sheet && o.frames == was.frames && o.start == 1000 && o.end == 150000 && !memcmp(&o.sheet, &h, sizeof h) && o.peak <= 32767, "the markers and the chops as they were");
            double d = loud(o.pcm, o.frames) - loud(was.pcm, o.frames); if (p.gain == 65536) CHECK(fabs(d) < 2.5, "as loud as it was"); if (failures) printf("colour %u at %u: %+.2f dB\n", c, amount, d);
            bool right = true; for (unsigned j = 64; p.gain == 65536 && j < 9000; ++j) right &= fabs(first[4 * j + 2] * 65536 - o.pcm[2 * j]) < 1.1; CHECK(right, "what was heard is what is written");
            CHECK(sound() == whole, "the source is not touched");
        }
    }
    tone.amount = 14; tone.which = 1; frames(1); render(0, 1, 2); CHECK(engine.wet == 64, "wet"); press(KEY_WHITE); double jump = 0; std::vector<double> z; for (int b = 0; b < 4; ++b) { render(0, 0, 2); for (int n = 0; n < 256; n += 2) z.push_back(out[n] / 2147483648.0); } for (size_t k = 1; k < z.size(); ++k) jump = fmax(jump, fabs(z[k] - z[k - 1])); CHECK(engine.wet == 0 && jump < 0.25, "compare, under the key"); ui.notice = 0; frame("65-color-compare"); press(KEY_WHITE); quiet();
    page(VIEW_PLAY); render(0, 1, 0); CHECK(!engine.v[0].trial, "elsewhere the keys are the chops'"); quiet(); page(VIEW_CHOP); page(VIEW_COLOR);
    press(KEY_BLUE); CHECK(asked == ASKED_COLOR, "asks"); frame("66-color-question"); press(KEY_ORANGE); frames(2); CHECK(!working() && sound() == whole, "no"); press(KEY_BLUE); press(KEY_BLUE); frame("67-color-writing"); CHECK(working() && rec.loading, "works"); render(0, 1, 1); CHECK(engine.v[0].sounding, "the source plays meanwhile"); long w = disk_ops; work_done(); CHECK(disk_ops == w || written_files, "written"); BcSample& now_ = now(); CHECK(&now_ != &was && now_.sheet.count == 8 && now_.sheet.c[7].semis == 7 && sound() != whole && tone.which == 0 && !rec.loading, "a recording of its own, clean again"); unsigned long long colored = sound(); ui.notice = 0; frame("68-color-written"); quiet();
    press(KEY_ORANGE); stage(); frames(2); CHECK(sound() == whole && tone.which == 1 && tone.amount == 14, "undo: the original, and the colour to change"); press(KEY_BLUE); frame("69-color-again-question"); press(KEY_ORANGE); press(KEY_ORANGE); stage(); frames(2); CHECK(sound() == colored && tone.which == 0, "redo"); rest(500); power_on(); CHECK(sound() == colored && now().sheet.count == 8, "kept"); page(VIEW_RECORD); press(KEY_WHITE); stage(); frames(2); CHECK(sound() == whole, "with the original behind it");
    for (long at_op = 0;; ++at_op) {                      // the power fails at every file operation after a colour was written: it, or the take before it
        disk.clear(); power_at = -1; power_on(); record(1300, BEAT); rest(300); unsigned long long before = sound(); page(VIEW_COLOR); turn(BLUE_KNOB, 2); press(KEY_BLUE); press(KEY_BLUE); disk_ops = 0; power_at = at_op; for (int k = 0; k < 400 && working(); ++k) frames(1); unsigned long long after = sound(); rest(300); long done = disk_ops; power_at = -1; power_on(); good("after a power cut"); CHECK(sound() == after || sound() == before, "a whole one"); if (done <= at_op || failures > 5) { printf("color: power cut at %ld places\n", at_op + 1); break; }
    }
    // loud, and over full scale: turned down as a whole, never cut off
    record(400, SINE); for (unsigned k = 0; k < now().frames * 2; ++k) now().pcm[k] = (short)((k / 100 & 1) ? 32767 : -32768); bc_peaks_of(&now(), 0, 400); page(VIEW_CHOP); page(VIEW_COLOR); tone.which = 3; tone.amount = 20; frames(1); press(KEY_BLUE); press(KEY_BLUE); work_done(); unsigned at_top = 0; for (unsigned k = 0; k < now().frames * 2; ++k) at_top += now().pcm[k] >= 32760 || now().pcm[k] <= -32760; CHECK(at_top < 20 && now().peak > 30000, "held under full scale by its level"); good("coloured");
}
static void test_normal() {
    disk.clear(); power_on(); record(2000, NOISE); page(VIEW_TRIM); CHECK(key(OP1F_DOWN_SHIFT, KEY_TAN) == 1, "taken"); frames(1); CHECK(asked == ASKED_NORMAL, "asks"); press(KEY_ORANGE); chop_up(6); page(VIEW_TRIM);
    BcSample& s = now(); s.start = 30011; s.end = 80007; for (unsigned k = s.start; k < s.end; ++k) { s.pcm[2 * k] = (short)(s.pcm[2 * k] / 5); s.pcm[2 * k + 1] = (short)(s.pcm[2 * k + 1] / 9); } bc_peaks_of(&s, 0, 2000); s.number = ++rec.numbers; rest(400); unsigned long long whole = sound(); BcSheet h = s.sheet; ui.notice = 0; frame("70-trim-shift", 1);
    unsigned peak = bc_region_peak(&s), true_peak = 0; for (unsigned k = 2 * s.start; k < 2 * s.end; ++k) { int x = s.pcm[k]; true_peak = bc_high(true_peak, bc_high(x, ~x)); } CHECK(peak == true_peak, "its peak, to the frame");
    key(OP1F_DOWN_SHIFT, KEY_TAN); frames(1); frame("71-normalize-question"); press(KEY_BLUE); work_done(); BcSample& n = now(); CHECK(&n != &s && n.start == 30011 && n.end == 80007 && n.frames == s.frames && !memcmp(&n.sheet, &h, sizeof h), "the same place, markers and chops"); unsigned got = bc_region_peak(&n); CHECK(abs((int)got - 29204) < 3, "its peak is -1 dB");
    bool right = true, rest_same = true; double g = 29204.0 / peak; for (unsigned k = 2 * n.start; k < 2 * n.end; ++k) right &= fabs(n.pcm[k] - s.pcm[k] * g) <= 1; for (unsigned k = 0; k < 2 * n.frames; ++k) if (k < 2 * (n.start - 64) || k >= 2 * (n.end + 64)) rest_same &= n.pcm[k] == s.pcm[k]; CHECK(right, "one gain, both sides"); CHECK(rest_same, "the rest of the take as it was"); CHECK(sound() != whole, "new"); ui.notice = 0; frame("72-normalized");
    key(OP1F_DOWN_SHIFT, KEY_TAN); frames(1); CHECK(!asked && strstr(ui.notice, "ALREADY"), "there already"); press(KEY_ORANGE); stage(); frames(2); CHECK(sound() == whole, "undo"); rest(500); power_on(); CHECK(sound() == whole, "kept");
    memset(now().pcm + 2 * 30011, 0, 4 * (80007 - 30011)); bc_peaks_of(&now(), 0, 2000); page(VIEW_TRIM); key(OP1F_DOWN_SHIFT, KEY_TAN); frames(1); CHECK(!asked && strstr(ui.notice, "QUIET"), "silence is left alone"); frame("73-normalize-silent"); now().pcm[2 * 30011] = -32768; now().start = 30011; bc_peaks_of(&now(), 0, 2000); frames(1); key(OP1F_DOWN_SHIFT, KEY_TAN); frames(1); CHECK(asked == ASKED_NORMAL, "over the peak"); press(KEY_BLUE); work_done(); CHECK(now().pcm[2 * 30011] < -29000 && now().pcm[2 * 30011] > -29300, "brought down"); good("normalized");
}
static void together(std::vector<double>* heard = 0) { if (heard) heard->resize(heard->size() + 128); for (unsigned v = 0; v < 8; ++v) { render(v, 0); if (heard) for (int n = 0; n < 64; ++n) { (*heard)[heard->size() - 128 + 2 * n] += out[4 * n + 2] / 2147483648.0; (*heard)[heard->size() - 128 + 2 * n + 1] += out[4 * n + 3] / 2147483648.0; } } stage(); }
static void test_resample() {
    disk.clear(); power_on(); record(2000, NUMBERS); page(VIEW_CHOP); ui.method = BY_EQUAL; ui.pieces = 4; press(KEY_TAN); press(KEY_BLUE); now().sheet.c[1].semis = 7; now().sheet.c[2].reverse = 1; now().sheet.c[3].filter = 1; now().sheet.c[3].cutoff = 30; rest(400); page(VIEW_PROJECTS); press(KEY_WHITE); rest(100); unsigned long long source = sound(); BcSheet h = now().sheet;
    page(VIEW_PLAY); ui.notice = 0; frame("80-play-resample"); for (int k = 0; k < 128; ++k) host_in[k] = 0x30000000; host_route = 1; mon_mode = BC_MON_AUTO;   // a loud input beside it
    press(KEY_WHITE); CHECK(asked == ASKED_RESAMPLE, "asks"); frame("81-resample-question"); press(KEY_ORANGE); for (int k = 0; k < 4; ++k) together(); CHECK(rec.state == BC_IDLE, "no"); press(KEY_WHITE); press(KEY_BLUE); for (int k = 0; k < 400; ++k) together(); frames(1); CHECK(rec.state == BC_ARMED && rec.inner && view == VIEW_PLAY, "waits for a key, not for the input"); CHECK(monitoring() == BC_MON_SILENT, "the input stays out of it"); frame("82-resample-ready");
    long w = written_files; std::vector<double> heard; render(0, 1, 0); for (int n = 0; n < 64; ++n) { heard.push_back(out[4 * n + 2] / 2147483648.0); heard.push_back(out[4 * n + 3] / 2147483648.0); } stage(); CHECK(rec.state == BC_RECORDING, "the key starts it"); for (int k = 0; k < 300; ++k) together(&heard);
    for (unsigned c = 1; c < 4; ++c) { std::vector<double> first; render(c, 1, c); for (int n = 0; n < 64; ++n) { first.push_back(out[4 * n + 2] / 2147483648.0); first.push_back(out[4 * n + 3] / 2147483648.0); } for (unsigned v = 0; v < 8; ++v) if (v != c) { render(v, 0); for (int n = 0; n < 64; ++n) { first[2 * n] += out[4 * n + 2] / 2147483648.0; first[2 * n + 1] += out[4 * n + 3] / 2147483648.0; } } heard.insert(heard.end(), first.begin(), first.end()); stage(); for (int k = 0; k < 250; ++k) together(&heard); if (c == 2) { frames(1); frame("83-resampling"); } }
    CHECK(written_files == w && sound() == source, "nothing written, the source whole"); press(KEY_T1); CHECK(view == VIEW_PLAY, "it stays on its page"); press(KEY_BLUE); for (int k = 0; k < 6; ++k) stage(); frames(1); work_done(); CHECK(rec.state == BC_IDLE && view == VIEW_TRIM && !engine.taps && now().frames * 2 >= heard.size() && sound() != source, "on TRIM"); frame("84-resampled");
    bool right = true; for (size_t k = 0; k < heard.size(); ++k) right &= fabs(now().pcm[k] - heard[k] * 65536) <= 2; CHECK(right, "what the voices played, sample for sample, at the level it had"); CHECK(now().sheet.count == 0 && now().start == 0, "one new take"); quiet(); rest(600); unsigned long long kept = sound(); power_on(); CHECK(sound() == kept, "kept");
    press(KEY_WHITE); stage(); frames(2); CHECK(sound() == source && !memcmp(&now().sheet.c[0], &h.c[0], sizeof h.c), "SWAP: the source with its chops"); CHECK(store.projects[0].audio, "its project is there"); page(VIEW_TRIM); CHECK(undo_off(&now()), "no pair after a start");
    // LEVEL is not written in; loud chords are turned down, not cut; cancel leaves all
    page(VIEW_PLAY); play.mono = 0; play.chosen = 1; play.master = -12; press(KEY_WHITE); press(KEY_BLUE); for (int k = 0; k < 20; ++k) together(); render(0, 1, 0); stage(); for (int k = 0; k < 200; ++k) together(); press(KEY_BLUE); for (int k = 0; k < 6; ++k) stage(); frames(1); work_done(); int most = 0; for (unsigned k = 400; k < 8000; ++k) most = bc_high(most, abs(now().pcm[2 * k] - rec.s[rec.current ^ 1].pcm[2 * k])); CHECK(most < 70, "as loud as with LEVEL at 0"); unsigned long long take = sound(); play.master = 0;
    page(VIEW_PLAY); frames(1); page(VIEW_PLAY); press(KEY_WHITE); press(KEY_BLUE); for (int k = 0; k < 20; ++k) together(); render(0, 1, 0); stage(); for (int k = 0; k < 50; ++k) together(); press(KEY_ORANGE); stage(); frames(2); CHECK(sound() == take && rec.state == BC_IDLE && view == VIEW_PLAY && !engine.taps, "cancelled"); bool clear = true; stage(); for (int k = 0; k < 128; ++k) clear &= engine.bus[k] == 0; CHECK(clear, "and nothing left over"); quiet(); host_route = 2; good("resampled");
}
static void hint(int n) { ui.notice = 0; frames(1); frame(); for (int k = 0; k < 302 * n; ++k) frame(); }   // the page's n-th hint
static void costs(const char* what, long blends, long fills) { long b = 0, f = 0; for (int k = 0; k < 24; ++k) { for (int n = 0; n < 12; ++n) for (unsigned v = 0; v < 8; ++v) render(v, 0, 0); frame(); if (held_now && k > 4) { if (blended > b) b = blended; if (filled > f) f = filled; } } printf("%-28s at most %5ld pixels mixed, %6ld filled a frame\n", what, b, f); CHECK(b <= blends && f <= fills, "a light frame"); }
static void test_costs() {                                // pack 10, which plays well on the unit, mixes 9,900 and fills 231,000 on every frame of TRIM
    disk.clear(); power_on(); record(6000, BEAT); page(VIEW_TRIM); quiet(); rest(300); ui.notice = 0; costs("TRIM, nothing sounds", 0, 0); render(0, 1, 0); costs("TRIM, a key sounds", 3000, 60000); quiet(); chop_up(12); rest(300); ui.notice = 0; page(VIEW_PLAY); costs("PLAY, nothing sounds", 0, 0); render(0, 1, 3); costs("PLAY, a chop sounds", 3000, 90000); quiet(); page(VIEW_CHOP); render(0, 1, 5); costs("CHOP, a chop sounds", 3000, 90000); quiet(); page(VIEW_COLOR); turn(BLUE_KNOB, 1); render(0, 1, 2); costs("COLOR, a chop sounds", 3000, 90000); quiet();
}
static void test_pages() {                                // what the pages promise, in each state and with shift; and their pictures
    disk.clear(); power_on(); hint(0); frame("90-empty"); hint(1); frame("90b-empty-hint"); frame("91-empty-shift", 1); page(VIEW_PROJECTS); hint(0); frame("92-projects-empty"); page(VIEW_RECORD); press(KEY_T1 + 1); CHECK(view == VIEW_RECORD, "no chops of nothing"); frame("93-nothing-here");
    record(3000, BEAT); hint(0); frame("94-record-take"); hint(1); frame("94b-record-hint"); frame("95-record-shift", 1); set.threshold_mode = 1; frame("95b-record-by-sound"); set.threshold_mode = 0;
    page(VIEW_TRIM); hint(0); frame("96-trim-whole"); frame("97-trim-shift-whole", 1); now().start = 20000; now().end = 120000; hint(1); frame("98-trim-hint"); hint(2); frame("98b-trim-hint"); frame("99-trim-shift", 1); now().start = 0; now().end = now().frames;
    chop_up(12); now().sheet.c[2].filter = 1; now().sheet.c[2].cutoff = 63; now().sheet.c[2].pan = 50; now().sheet.c[2].reverse = 1; now().sheet.c[2].mode = 0; now().sheet.c[2].release = 20; hint(0); frame("a0-chop"); hint(1); frame("a1-chop-hint"); frame("a2-chop-shift", 1);
    page(VIEW_COLOR); hint(0); frame("a3-color-clean"); turn(BLUE_KNOB, 2); hint(0); frame("a4-color"); hint(1); frame("a5-color-hint"); frame("a6-color-shift", 1);
    page(VIEW_EDIT); ui.row = 0; hint(0); frame("a7-edit-1"); press(KEY_T1 + 2); hint(0); frame("a8-edit-2"); frame("a9-edit-2-shift", 1); press(KEY_T1 + 2); CHECK(ui.row == 2, "T3 again"); hint(0); frame("b0-edit-3"); press(KEY_T1 + 2); CHECK(ui.row == 0, "and round"); frame("b1-edit-notice");
    page(VIEW_PLAY); hint(0); frame("b2-play"); hint(1); frame("b3-play-hint"); play.chromatic = 1; frame("b4-play-notes"); frame("b5-play-shift", 1); play.chromatic = 0; page(VIEW_PROJECTS); hint(0); frame("b6-projects"); hint(1); frame("b7-projects-hint"); frame("b8-projects-shift", 1);
    // T keys: each turns between its own pages, and back
    static const unsigned char GO[7][2] = {{6, VIEW_RECORD}, {6, VIEW_TRIM}, {7, VIEW_CHOP}, {7, VIEW_COLOR}, {8, VIEW_EDIT}, {9, VIEW_PLAY}, {9, VIEW_PROJECTS}};
    for (auto& g : GO) { press(g[0]); CHECK(view == g[1], "as the bar shows"); } for (unsigned k = 6; k < 10; ++k) CHECK(key(OP1F_DOWN_SHIFT, k) == 0, "with shift the unit's lists");
    // a dark click does nothing: the whole take cannot be truncated or untrimmed, clean has no APPLY
    page(VIEW_TRIM); unsigned n = now().number; press(KEY_TAN); press(KEY_WHITE); CHECK(!asked && now().number == n, "dark on TRIM"); page(VIEW_COLOR); tone.which = 0; press(KEY_BLUE); CHECK(!asked, "dark on COLOR"); page(VIEW_PROJECTS); ui.project = 5; press(KEY_BLUE); press(KEY_TAN); CHECK(!asked && !store.want_load && !store.want_delete, "dark on PROJECTS");
}
static long count(void (*act)(), int after) { long w = written_files; act(); rest(after); return written_files - w; }
static void act_transient() {                             // forty seconds of looking, choosing and playing: nothing that is kept
    for (int n = 0; n < 8; ++n) {
        page(VIEW_CHOP); turn(BLUE_KNOB, 2); turn(BLUE_KNOB, 3, 1); turn(WHITE_KNOB, 1); turn(WHITE_KNOB, -2); turn(BLUE_KNOB, -4); rest(40);
        render(0, 1, n % 4); for (int b = 0; b < 200; ++b) render(0, 0, n % 4); frames(40); quiet();
        page(VIEW_EDIT); press(KEY_T1 + 2); rest(40); page(VIEW_PLAY); rest(20); page(VIEW_PROJECTS); turn(BLUE_KNOB, 3); rest(20);
        key(OP1F_DOWN, KEY_HELP); frames(20); key(OP1F_UP, KEY_HELP); page(VIEW_TRIM); turn(BLUE_KNOB, 1); press(KEY_BLUE); turn(BLUE_KNOB, -1); rest(30); page(VIEW_RECORD); rest(20);
    }
}
static void act_idle_turns() { page(VIEW_EDIT); ui.row = 0; now().sheet.c[now().sheet.selected].semis = 24; rest(300); long w = written_files; for (int n = 0; n < 40; ++n) { turn(BLUE_KNOB, 3); rest(8); } rest(200); CHECK(written_files == w, "a knob at its end changes nothing"); now().sheet.c[now().sheet.selected].semis = 0; rest(300); }
static void act_sweep() { page(VIEW_EDIT); ui.row = 0; for (int n = 0; n < 60; ++n) { turn(WHITE_KNOB, n % 20 < 10 ? -1 : 1); rest(9); } turn(WHITE_KNOB, -3); }   // one knob, nine seconds without a rest
static void act_steps() { page(VIEW_EDIT); ui.row = 0; for (int n = 0; n < 50; ++n) { turn(TAN_KNOB, 1); rest(70); } }   // a change every 1.2 seconds for a minute

static void test_autosave() {
    disk.clear(); power_on(); record(1300, BEAT); rest(400); page(VIEW_CHOP); ui.method = BY_EQUAL; ui.pieces = 8; press(KEY_TAN); press(KEY_BLUE); rest(400);
    dirty_frames = 0; long sound_before = written_sound, t = count(act_transient, 300); CHECK(t == 0 && dirty_frames == 0, "looking, choosing, zooming, playing, help: nothing written, never UNSAVED"); long k = count(act_idle_turns, 0), w = count(act_sweep, 300), m = count(act_steps, 300);
    printf("autosave: files written by 40 s of looking and playing %ld, by a knob turned for 9 s %ld, by a change every 1.2 s for a minute %ld; a session file has %d bytes\n", t, w, m, (int)sizeof(BcSession)); (void)k;
    CHECK(w == 1 && m <= 3, "a run of changes is one file, and endless changes one in half a minute"); CHECK(written_sound == sound_before, "sound is never written again for a setting");
    // a change, a rest of two seconds, one file; and it is there after a start
    page(VIEW_EDIT); ui.row = 0; long at = written_files; int semis = now().sheet.c[now().sheet.selected].semis; turn(BLUE_KNOB, 5); rest(90); CHECK(written_files == at && ui.dirty, "not at once"); rest(60); CHECK(written_files == at + 1 && !ui.dirty, "two seconds later, once"); turn(BLUE_KNOB, 2); turn(BLUE_KNOB, -2); rest(300); CHECK(written_files == at + 1, "taken back: nothing to write"); unsigned chosen = now().sheet.selected; power_on(); CHECK(now().sheet.c[chosen].semis == semis + 5, "and it is kept");
    // notes without end: a setting goes after half a minute, and sound a piece at a time
    page(VIEW_EDIT); ui.row = 0; turn(BLUE_KNOB, -1); at = written_files; auto loop = [](int seconds) { for (int n = 0; n < seconds * 59; ++n) { if (n % 30 == 0) { render(1, 1, n / 30 % 4); } else render(1, 0, n / 30 % 4); frames(1); } };
    loop(27); CHECK(written_files == at && ui.dirty, "while notes sound it waits"); loop(6); CHECK(written_files == at + 1 && !ui.dirty, "but not for ever"); quiet(); rest(60);
    record(1300, NOISE); unsigned long long fresh = sound(); at = written_sound; loop(25); CHECK(written_sound == at, "a recording waits for a quiet moment"); loop(20); CHECK(written_sound >= at + 4, "and goes on behind the notes"); loop(5); CHECK(!ui.dirty, "until it is kept"); quiet(); power_on(); CHECK(sound() == fresh, "whole");
    // the tape: a setting goes after half a minute, a recording never before it stops; nothing that waits is lost
    tape = 1; stage(); page(VIEW_EDIT); ui.row = 0; turn(BLUE_KNOB, 3); at = written_files; rest(1500); CHECK(written_files == at && ui.dirty, "the tape comes first"); rest(500); CHECK(written_files == at + 1, "a small file after half a minute"); record(800, SINE); fresh = sound(); at = written_sound; rest(4000); CHECK(written_sound == at && ui.dirty, "no sound is written while the tape runs"); tape = 0; stage(); rest(300); CHECK(!ui.dirty, "then it is"); power_on(); CHECK(sound() == fresh, "and is there");
}

static void test_store() {
    disk.clear(); power_on(); CHECK(store.boot == BC_READY && rec.current == BC_NONE && !rec.loading, "an empty disk");
    static unsigned long long c;
    auto workflow = [](unsigned long long* a, unsigned long long* b) {   // a take, chopped, saved; another, trimmed, saved; a third saved over it; a fourth: the second is taken off
        record(1300, BEAT); *a = sound(); page(VIEW_CHOP); ui.method = BY_EQUAL; ui.pieces = 8; press(KEY_TAN); press(KEY_BLUE); now().sheet.c[2].semis = 7; rest(400);
        page(VIEW_PROJECTS); press(KEY_WHITE); rest(60);
        record(900, NOISE); *b = sound(); rest(400); page(VIEW_TRIM); turn(TAN_KNOB, 9); rest(150);
        page(VIEW_PROJECTS); turn(BLUE_KNOB, 1); press(KEY_WHITE); rest(60); record(520, SINE); rest(400); page(VIEW_PROJECTS); press(KEY_WHITE); press(KEY_BLUE); rest(200); page(VIEW_TRIM); turn(TAN_KNOB, 5); c = sound(); rest(200);
        record(600, NOISE); rest(300); page(VIEW_PLAY); turn(TAN_KNOB, 1); turn(TAN_KNOB, -1); rest(400);
    };
    unsigned long long a, b, d; workflow(&a, &b); d = sound();
    page(VIEW_PROJECTS); CHECK(store.projects[0].count == 8 && store.projects[1].count == 0 && store.projects[0].audio && store.projects[1].audio, "two projects"); CHECK(!ui.project_is && !ui.dirty, "a take in no project, kept on the disk"); ui.notice = 0; frame("40-projects");
    unsigned recordings = 0; for (auto& f : disk) recordings += f.first.size() == 10 && f.first[0] == 'a'; CHECK(recordings == 3 && !disk.count("a00002.bci") && !disk.count("a00002_00.bca") && !store.trashed, "a recording nothing names is taken off, and no other");
    { BcSession f; for (const char* n : {"session0.bcs", "session1.bcs"}) { memcpy(&f, disk[n].data(), sizeof f); f.play.since = 0; for (auto& c : f.kept[0].sheet.c) c.mode = 0; f.check = bc_sum_words(&f, sizeof f - 4); memcpy(disk[n].data(), &f, sizeof f); } }
    power_on(); CHECK(sound() == d && play.mono == 1, "the sample is there after a start"); press(KEY_WHITE); stage(); frames(2); CHECK(sound() == c && now().start > 0, "and the one before, trimmed"); press(KEY_WHITE); stage(); frames(2);
    page(VIEW_PROJECTS); press(KEY_BLUE); CHECK(asked == ASKED_LOAD, "asks"); frame("41-load-question"); press(KEY_BLUE); rest(200); CHECK(sound() == a && now().sheet.count == 8 && now().sheet.c[2].semis == 7 && now().sheet.c[2].mode == BC_ONE_SHOT, "a project comes back, chops and all"); good("loaded"); CHECK(ui.project_is == 1 && !ui.project_changed, "and the page knows it"); now().sheet.c[1].level = -3; frames(20); CHECK(ui.project_is == 1 && ui.project_changed && ui.dirty, "a change shows"); ui.notice = 0; frame("42-project-changed"); rest(200); CHECK(!ui.dirty, "and is kept"); 
    page(VIEW_PROJECTS); press(KEY_TAN); frame("43-delete-question"); press(KEY_ORANGE); CHECK(store.projects[0].audio, "not deleted"); press(KEY_TAN); press(KEY_BLUE); rest(100); CHECK(!store.projects[0].audio && !disk.count("p01.bcp") && sound() == a, "deleted; what is in memory stays"); power_on(); CHECK(sound() == a, "and is kept");

    // the power fails at every single file operation of the workflow: the next start finds the newest whole state, never a wrong sound
    long n = 0, lost = 0;
    for (long at = 1;; ++at) {
        disk.clear(); disk_ops = 0; power_at = -1; power_on(); disk_ops = 0; power_at = at;
        unsigned long long x, y;
        workflow(&x, &y); unsigned long long z = sound(), w = c; long done = disk_ops; unsigned p1 = disk.count("p01.bcp") ? 1 : 0, p2 = disk.count("p02.bcp") ? 1 : 0, sessions = disk.count("session0.bcs") + disk.count("session1.bcs");
        power_at = -1; power_on(); good("after a power cut");
        unsigned long long got = sound();
        CHECK(store.boot == BC_READY && !rec.loading, "it starts"); CHECK(got == 0 ? sessions == 0 : got == x || got == y || got == z || got == w, "a whole sample, or none was ever kept"); CHECK(store.said != BC_SAID_DAMAGED && store.said != BC_SAID_NO_FILE, "everything named is there");
        lost += got == 0;
        for (unsigned k = 0; k < 2; ++k) if (k ? p2 : p1) { view = VIEW_PROJECTS; ui.project = k; store.want_load = k + 1; rest(200); CHECK(k ? sound() == y || sound() == w : sound() == x && now().sheet.count == 8, "every project loads whole"); }
        ++n; if (done <= at || failures > 5) break;
    }
    printf("power cut at %ld places; nothing kept yet in %ld of them\n", n, lost);

    // a full disk, a damaged piece, the computer at the disk, the tape running
    disk.clear(); power_on(); record(1300, BEAT); a = sound(); rest(400); CHECK(store.in[rec.current].number == now().number, "stored");
    record(900, NOISE); refused = 1000; b = sound(); rest(400); CHECK(store.stuck == now().number && sound() == b, "full: said, and the sample plays on"); refused = 0; power_on(); CHECK(sound() == a, "the one before is still on the disk");
    { File f = disk["a00001_01.bca"]; disk["a00001_01.bca"][777] ^= 1; power_on(); CHECK(sound() == 0 && store.said == BC_SAID_DAMAGED && !rec.loading, "a damaged recording is not played"); rest(300); CHECK(disk.count("a00001.bci") && disk.count("a00001_01.bca"), "nor taken off"); disk["a00001_01.bca"] = f; power_on(); CHECK(sound() == a, "and is there when the file is good again"); }
    record(700, SINE); c = sound(); tape = 1; stage(); long then = disk_ops; rest(300); CHECK(disk_ops == then, "nothing while the tape runs"); tape = 0; stage(); disk_busy = 1; rest(100); disk_busy = 0; rest(400); power_on(); CHECK(sound() == c, "later it is kept");
    disk["session0.bcs"].resize(100); disk["session1.bcs"][50] ^= 4; power_on(); rest(200); unsigned pieces = 0; for (auto& f : disk) pieces += f.first[0] == 'a'; CHECK(pieces > 2 && store.boot == BC_READY, "with both sessions spoilt nothing is swept");
}

int main() {
    setvbuf(stdout, 0, _IOLBF, 0);
    for (int k = 0; k < 3; ++k) the_memory[k] = memory[k] = (unsigned char*)calloc(1, k < 2 ? (size_t)BC_MEMORY : (size_t)BC_PIECE_BYTES + 2 * (BC_BLOCKS + 1));   // to the byte, for the sanitizer
    CHECK(sizeof(BcChop) == 32 && sizeof(BcSheet) == 776, "as they stand in files");
    kit = (short*)calloc(882000, 4);
    power_on(); CHECK(play.mono == 1, "new work starts in mono"); frame("01-record-empty");
    test_recorder(); test_voices(); test_playing(); test_chops(); test_monitor(); test_truncate(); test_drop(); test_trials(); test_color(); test_normal(); test_resample(); test_pages(); test_autosave(); test_store();
    // sixty seconds: the end of the buffer, the work of a frame, and back from the disk
    disk.clear(); power_on(); most_reads = 0; press(KEY_BLUE);
    for (unsigned b = 0; b < BC_BLOCKS + 20u; ++b) { for (int k = 0; k < 64; ++k) host_in[2 * k] = host_in[2 * k + 1] = (int)(beat_at((b * 64.0 + k) / 44100) * 2e8); stage(); if (b % 12 == 0) { if (b % 3000 == 0) frame(); else frames(1); } }
    frames(2); CHECK(now().full == 1 && now().frames == (unsigned)BC_MOST_FRAMES && most_reads < 32000, "60 s, a bounded frame"); unsigned long long whole = sound();
    rest(100); frame("09-record-full-saving"); rest(800); render(0, 1, 0); unsigned n = 1; while (render(0, 0, 0)) ++n; CHECK(n + 1u == (unsigned)BC_BLOCKS, "plays to its last frame"); power_on(); CHECK(sound() == whole && now().peak > 0, "and comes back");
    test_costs();
    CHECK(outside == 0 && cut_letters == 0, "nothing painted outside the picture, no letter cut off"); CHECK(cut_covers == 0 && most_drawn < DRAWS_MOST, "no letter cut off, room for every page"); printf("the fullest page: %ld boxes and covers of %d\n", most_drawn, (int)DRAWS_MOST); CHECK(spills == 0, "every text fits its place"); if (spills) printf("%ld texts too long\n", spills);
    for (int k = 0; k < 3; ++k) free(memory[k]);
    free(kit);
    printf("%ld checks, %ld failures\n", checks, failures);
    return failures != 0;
}
