// BUTCHER: what stands on the disk, and how it gets there. Display thread only, at most one file operation a frame,
// none while the recorder works, a note sounds, the tape runs or the computer has the disk. After FUNERAL's store (phase 5.3).
//
//   a00012_00.bca ...   the sound of recording 12 in pieces of 128 KB, as it stands in memory
//   a00012.bci          its index: length, and a checksum of each piece. Written last: without it there is no recording
//   session0.bcs, session1.bcs   the two samples in memory with their markers, chops and settings, and the page's
//                       settings, written in turn with a rising number: the last good one counts
//   p01.bcp to p24.bcp  the owner's projects: one sample's markers, chops and settings
//
// When. A recording is written once, as soon as it is complete, and never for a setting. The session is written when what
// it says differs from what stands on the disk, two seconds after the last change, however many there were; looking,
// choosing a chop, playing and zooming are no part of it, and a change taken back is none. After a recording or a
// truncate it follows at once. What has to wait for a note or the tape stays pending; after half a minute the session's
// one small file goes anyway, and a recording goes on behind notes at two pieces a second, never behind the tape.
//
// A recording's pieces are written once, each read back and compared by checksum, and never written again: sessions and
// projects only name it. So a write cut short can spoil no recording that was there. The base writes every file beside
// the old one and renames it over. A recording's files go only once no session and no project names it any more, and
// only after the file that stopped naming it has landed.
#ifndef BUTCHER_STORE_H
#define BUTCHER_STORE_H

#include "butcher_chop.h"
#include "butcher_voice.h"

enum { BC_PIECE_BLOCKS = 512, BC_PIECE_BYTES = BC_PIECE_BLOCKS * BC_FRAMES * 4, BC_PIECES = 81, BC_PROJECTS = 24, BC_TRASH = 16,
       BC_NAME = 16, BC_LIST_BYTES = BC_PIECE_BYTES };
enum { BC_MAGIC_INDEX = 0x49434231, BC_MAGIC_SESSION = 0x53434231, BC_MAGIC_PROJECT = 0x50434231, BC_FORMAT = 1 };
enum { BC_DISK_NONE = -1, BC_DISK_LATER = -3 };           // the base's OP1F_NO_FILE and OP1F_NOT_NOW

struct BcDisk {                                           // the four file calls of the base, for the pack's one folder
    int (*read)(const char* name, void* to, u32 room);
    int (*write)(const char* name, const void* from, u32 bytes);
    int (*remove)(const char* name);
    int (*list)(char* names, u32 room);
};

struct BcIndex { u32 magic, format, audio, stamp, frames, pieces, sum[BC_PIECES], check; };
struct BcKept { u32 audio, stamp, frames, start, end; BcSheet sheet; };   // a sample on the disk: which recording, and all about it
struct BcProject { u32 magic, format, bytes, spare; BcKept kept; BcPlay play; u32 check; };
struct BcSettings { u32 threshold_mode, pre, snap; int threshold; };
struct BcSession { u32 magic, format, bytes, turn, next, spare; BcKept kept[2]; BcPlay play; BcSettings set; u32 check; };   // kept[0] the current one

enum { BC_BOOT_WAIT = 0, BC_BOOT_SESSIONS = 1, BC_BOOT_PROJECTS = 2, BC_BOOT_SWEEP = 3, BC_BOOT_LOAD = 4, BC_READY = 5 };
enum { BC_JOB_NONE = 0, BC_JOB_WRITE = 1, BC_JOB_VERIFY = 2, BC_JOB_INDEX = 3, BC_JOB_LOAD_INDEX = 4, BC_JOB_LOAD = 5 };
enum { BC_REST_MS = 2000, BC_STARVED_MS = 30000, BC_PACE_MS = 500, BC_LOOK_MS = 250 };
enum { BC_MAY_NOT = 0, BC_MAY = 1, BC_MAY_NOTES = 2, BC_MAY_TAPE = 3 };   // never now; freely; notes sound; the tape runs
enum { BC_SAID_NONE = 0, BC_SAID_SAVED = 1, BC_SAID_LOADED = 2, BC_SAID_DELETED = 3, BC_SAID_FULL = 4, BC_SAID_DAMAGED = 5, BC_SAID_NO_FILE = 6 };

struct BcStore {
    u32 boot, at, next, turn, sound_files;                // where the start is; the next recording's number; the session's; 0: do not sweep
    u32 job, buffer, number, piece, tries, gone;          // the running job; gone: pieces of a recording taken off
    u32 stuck;                                            // of which take a write failed for good: not tried again
    u32 written, seen, seen_ms;                           // the session's checksum on the disk; the one last seen, and when it was looked at
    u32 pending, changed_ms, since_ms, hurry, paced_ms;   // the session differs from the disk: the last change, the first; no waiting; the last piece behind notes
    u32 want_save, want_load, want_delete;                // a project's number and 1, or 0
    u32 loads[2], load_current;                           // at the start: kept[k] is still to be read
    u32 said, said_project, said_count;                   // what happened last, for the page and the log
    struct { u32 number, audio, stamp; } in[2];           // the recording that stands on the disk for what is in a buffer
    struct { u32 audio, frames, count, sum; } projects[BC_PROJECTS];   // `sum`: of what the project holds, as bc_state_sum has it
    u32 named[4];                                         // the recordings the two session files name, two each
    BcKept held[2];                                       // what the last session names and could not be read: it goes on naming it
    u32 trash[BC_TRASH], trashed;
    BcIndex index;
    BcKept load;
    BcSession session;                                    // at the start what was read, later what is written
    BcProject project;
    u32* scratch;                                         // a piece of working memory
    u32 extra;                                            // the settings a session keeps in its spare word; 0 in those before pack 7
};

static inline u32 bc_sum_words(const void* p, u32 bytes) {
    const bc_word* w = (const bc_word*)p;
    u32 h = 0x811c9dc5u;
    for (u32 n = bytes >> 2; n; --n) { h = (h ^ *w++) * 0x01000193u; h ^= h >> 15; }
    return h;
}

static inline void bc_copy(void* to, const void* from, u32 bytes) {
    bc_word* a = (bc_word*)to;
    const bc_word* b = (const bc_word*)from;
    for (u32 n = bytes >> 2; n; --n) *a++ = *b++;
}

static inline void bc_clear(void* to, u32 bytes) { bc_word* a = (bc_word*)to; for (u32 n = bytes >> 2; n; --n) *a++ = 0; }

static inline void bc_digits(char* out, u32 n, u32 digits) {
    static const u32 TENS[5] = {1, 10, 100, 1000, 10000};
    while (digits--) { u32 d = 0; while (n >= TENS[digits] && d < 9u) { n -= TENS[digits]; ++d; } *out++ = (char)('0' + d); }
}

static inline const char* bc_name(char* out, char kind, u32 n, int piece) {   // a00012_03.bca, a00012.bci, p07.bcp, session0.bcs
    char* p = out;
    if (kind == 's') { const char* t = "session"; while (*t) *p++ = *t++; *p++ = (char)('0' + (n & 1u)); }
    else { *p++ = kind; bc_digits(p, n, kind == 'a' ? 5 : 2); p += kind == 'a' ? 5 : 2; if (piece >= 0) { *p++ = '_'; bc_digits(p, (u32)piece, 2); p += 2; } }
    *p++ = '.'; *p++ = 'b'; *p++ = 'c';
    *p++ = kind == 's' ? 's' : kind == 'p' ? 'p' : piece >= 0 ? 'a' : 'i';
    *p = 0;
    return out;
}

static inline u32 bc_pieces(u32 frames) { return (frames + (u32)(BC_PIECE_BLOCKS * BC_FRAMES) - 1u) >> 15; }
static inline u32 bc_piece_bytes(u32 frames, u32 piece) {
    u32 rest = frames * 4u - piece * (u32)BC_PIECE_BYTES;
    return rest > (u32)BC_PIECE_BYTES ? (u32)BC_PIECE_BYTES : rest;
}

// Whatever a file says is held to what a voice may be handed.
static inline int bc_kept_good(const BcKept* k) {
    if (!k->audio) return 1;
    if (k->audio > 99999u || k->frames < (u32)BC_LEAST_FRAMES || k->frames > (u32)BC_MOST_FRAMES || (k->frames & 63u)) return 0;
    if (k->end > k->frames || k->start >= k->end || k->end - k->start < (u32)BC_LEAST_FRAMES) return 0;
    if (k->sheet.count > (u32)BC_CHOPS || k->sheet.count == 1u || (k->sheet.count ? k->sheet.selected >= k->sheet.count : k->sheet.selected != 0)) return 0;
    for (u32 i = 0; i < (u32)BC_CHOPS; ++i) {
        const BcChop* c = &k->sheet.c[i];
        if (i < k->sheet.count && (c->end > k->frames || c->start >= c->end || c->end - c->start < (u32)BC_LEAST_FRAMES)) return 0;
        if (c->semis < -24 || c->semis > 24 || c->cents < -50 || c->cents > 50 || c->level < -48 || c->level > 12 || c->pan < -50 || c->pan > 50) return 0;
        if (c->attack >= BC_TIMES || c->release >= BC_TIMES || c->mode > 1 || c->choke > 4 || c->filter > 3 || c->cutoff >= BC_CUTS || c->reso >= BC_RESOS || c->reverse > 1) return 0;
    }
    return 1;
}
static inline int bc_play_good(const BcPlay* p) { return p->chromatic < 2u && p->mono < 2u && p->velocity < 2u && p->octave >= -2 && p->octave <= 2 && p->master >= -24 && p->master <= 24; }

static inline void bc_renew(BcKept* k, const BcPlay* p) { // chops kept by pack 3 play to their ends like new ones
    if (p->since < (u32)BC_SINCE && k->sheet.count) bc_first_cut(&k->sheet);
}

template <class T> static inline int bc_whole_file(const T* f, int got, u32 magic) {
    return got == (int)sizeof(T) && f->magic == magic && f->format == (u32)BC_FORMAT && f->check == bc_sum_words(f, sizeof(T) - 4u);
}

static inline int bc_named(const BcStore* d, u32 audio) { // does anything, on the disk or in memory, name this recording?
    if (!audio || audio == d->in[0].audio || audio == d->in[1].audio || audio == d->held[0].audio || audio == d->held[1].audio) return 1;
    for (u32 k = 0; k < 4u; ++k) if (d->named[k] == audio) return 1;
    for (u32 k = 0; k < (u32)BC_PROJECTS; ++k) if (d->projects[k].audio == audio) return 1;
    return 0;
}

static inline void bc_trash(BcStore* d, u32 audio) {      // looked at again when it is taken off
    if (!audio || d->trashed == (u32)BC_TRASH) return;    // full: the next start sweeps what is left
    for (u32 k = 0; k < d->trashed; ++k) if (d->trash[k] == audio) return;
    d->trash[d->trashed++] = audio;
}

static inline void bc_say(BcStore* d, u32 what, u32 project) { d->said = what; d->said_project = project; d->said_count += 1u; }

// What a project holds, as one number; the chop that happens to be chosen is no part of it.
static inline u32 bc_state_sum(const BcKept* k, const BcPlay* p) {
    u32 h = k->audio ^ k->start * 31u ^ k->end * 131u ^ k->sheet.count << 24;
    return h ^ bc_sum_words(k->sheet.c, k->sheet.count ? sizeof k->sheet.c : sizeof k->sheet.c[0]) ^ bc_sum_words(p, sizeof *p) * 3u;
}

static inline u32 bc_session_sum(BcSession* f) {          // nor is it a reason to write the session again
    u32 a = f->kept[0].sheet.selected, b = f->kept[1].sheet.selected;
    f->kept[0].sheet.selected = f->kept[1].sheet.selected = 0;
    u32 sum = bc_sum_words(f, sizeof *f);
    f->kept[0].sheet.selected = a;
    f->kept[1].sheet.selected = b;
    return sum;
}

static inline void bc_fill(BcKept* k, const BcStore* d, const BcRecorder* r, u32 b) {
    bc_clear(k, sizeof *k);
    const BcSample* s = &r->s[b];
    if (b > 1u || !s->frames || d->in[b].number != s->number || !d->in[b].audio) return;
    k->audio = d->in[b].audio;
    k->stamp = d->in[b].stamp;
    k->frames = s->frames;
    k->start = s->start;
    k->end = s->end;
    bc_copy(&k->sheet, &s->sheet, sizeof k->sheet);
}

static inline void bc_fill_session(BcStore* d, const BcRecorder* r, const BcPlay* play, const BcSettings* set) {
    BcSession* f = &d->session;
    bc_clear(f, sizeof *f);
    f->magic = BC_MAGIC_SESSION;
    f->format = BC_FORMAT;
    f->bytes = sizeof *f;
    f->next = d->next;
    f->spare = d->extra;
    bc_fill(&f->kept[0], d, r, r->current);
    if (r->current < 2u) bc_fill(&f->kept[1], d, r, r->current ^ 1u);
    for (u32 k = 0; k < 2u; ++k) {                        // what could not be read keeps its name while there is a place for it
        u32 free = !f->kept[0].audio ? 0u : !f->kept[1].audio ? 1u : 2u;
        if (d->held[k].audio && free < 2u) bc_copy(&f->kept[free], &d->held[k], sizeof d->held[k]);
        else d->held[k].audio = 0;
    }
    f->play = *play;
    f->set = *set;
}

// A recording read into a buffer: nobody plays or records there meanwhile.
static inline void bc_load_begin(BcStore* d, BcRecorder* r, u32 target) {
    BcSample* s = &r->s[target];
    r->loading = 1;
    if (r->current == target) r->current = BC_NONE;
    s->frames = 0;
    r->numbers = r->numbers + 1u;
    s->number = r->numbers;
    s->blocks = s->peak = s->silent = s->full = s->pre = 0;
    d->in[target].audio = 0;
    d->buffer = target;
    d->piece = 0;
    d->job = BC_JOB_LOAD_INDEX;
}

static inline void bc_load_end(BcStore* d, BcRecorder* r, int good, u32 current) {
    BcSample* s = &r->s[d->buffer];
    if (good) {
        s->start = d->load.start;
        s->end = d->load.end;
        bc_copy(&s->sheet, &d->load.sheet, sizeof s->sheet);
        d->in[d->buffer].number = s->number;
        d->in[d->buffer].audio = d->load.audio;
        d->in[d->buffer].stamp = d->load.stamp;
        s->frames = d->load.frames;
        if (current) r->current = d->buffer;
    } else s->blocks = 0;
    d->job = BC_JOB_NONE;
    r->loading = 0;
}

static inline void bc_peaks_of(BcSample* s, u32 from, u32 to) {
    unsigned short* peaks = bc_peaks(s);
    for (u32 b = from; b < to; ++b) {
        const short* p = s->pcm + b * (2u * BC_FRAMES);
        int most = 0;
        for (u32 k = 0; k < 2u * BC_FRAMES; ++k) { int x = *p++; most = bc_high(most, bc_high(x, ~x)); }
        peaks[b] = (unsigned short)most;
        if ((u32)most > s->peak) s->peak = (u32)most;
    }
}

static inline void bc_load_step(BcStore* d, BcRecorder* r, const BcDisk* disk, u32 current) {
    char name[BC_NAME];
    BcSample* s = &r->s[d->buffer];
    if (d->job == (u32)BC_JOB_LOAD_INDEX) {
        int got = disk->read(bc_name(name, 'a', d->load.audio, -1), &d->index, sizeof d->index);
        if (got == BC_DISK_LATER) return;
        const BcIndex* x = &d->index;
        if (!bc_whole_file(x, got, BC_MAGIC_INDEX) || x->audio != d->load.audio || x->stamp != d->load.stamp || x->frames != d->load.frames || x->pieces != bc_pieces(x->frames)) {
            bc_load_end(d, r, 0, 0);
            bc_say(d, got == BC_DISK_NONE ? BC_SAID_NO_FILE : BC_SAID_DAMAGED, d->said_project);
            return;
        }
        d->job = BC_JOB_LOAD;
        return;
    }
    u32 bytes = bc_piece_bytes(d->load.frames, d->piece);
    char* to = (char*)s->pcm + d->piece * (u32)BC_PIECE_BYTES;
    int got = disk->read(bc_name(name, 'a', d->load.audio, (int)d->piece), to, bytes);
    if (got == BC_DISK_LATER) return;
    if (got != (int)bytes || bc_sum_words(to, bytes) != d->index.sum[d->piece]) {
        bc_load_end(d, r, 0, 0);
        bc_say(d, got == BC_DISK_NONE ? BC_SAID_NO_FILE : BC_SAID_DAMAGED, d->said_project);
        return;
    }
    u32 from = d->piece * (u32)BC_PIECE_BLOCKS;
    bc_peaks_of(s, from, from + (bytes >> 8));
    s->blocks = from + (bytes >> 8);
    if (++d->piece == d->index.pieces) bc_load_end(d, r, 1, current);
}

static inline void bc_write_failed(BcStore* d, int answer) {   // the disk is the computer's: later; else twice more, then left alone
    if (answer == BC_DISK_LATER || ++d->tries < 3u) return;
    bc_trash(d, d->index.audio);
    d->stuck = d->number;
    d->job = BC_JOB_NONE;
    d->tries = 0;
    bc_say(d, BC_SAID_FULL, 0);
}

static inline void bc_audio_step(BcStore* d, BcRecorder* r, const BcDisk* disk) {
    char name[BC_NAME];
    BcSample* s = &r->s[d->buffer];
    BcIndex* x = &d->index;
    if (s->number != d->number || !s->frames) {           // recorded over before it was all written
        bc_trash(d, x->audio);
        d->job = BC_JOB_NONE;
        return;
    }
    if (d->job == (u32)BC_JOB_INDEX) {
        x->check = bc_sum_words(x, sizeof *x - 4u);
        int answer = disk->write(bc_name(name, 'a', x->audio, -1), x, sizeof *x);
        if (answer != (int)sizeof *x) { bc_write_failed(d, answer); return; }
        d->in[d->buffer].number = d->number;
        d->in[d->buffer].audio = x->audio;
        d->in[d->buffer].stamp = x->stamp;
        d->job = BC_JOB_NONE;
        d->tries = 0;
        d->hurry = 1;                                     // the session names it at once
        return;
    }
    u32 bytes = bc_piece_bytes(x->frames, d->piece);
    const char* from = (const char*)s->pcm + d->piece * (u32)BC_PIECE_BYTES;
    bc_name(name, 'a', x->audio, (int)d->piece);
    if (d->job == (u32)BC_JOB_WRITE) {
        int answer = disk->write(name, from, bytes);
        if (answer != (int)bytes) { bc_write_failed(d, answer); return; }
        x->sum[d->piece] = bc_sum_words(from, bytes);
        d->job = BC_JOB_VERIFY;
        return;
    }
    int got = disk->read(name, d->scratch, BC_PIECE_BYTES);
    if (got == BC_DISK_LATER) return;
    if (got != (int)bytes || bc_sum_words(d->scratch, bytes) != x->sum[d->piece]) { d->job = BC_JOB_WRITE; bc_write_failed(d, 0); return; }
    d->tries = 0;
    d->job = ++d->piece == x->pieces ? BC_JOB_INDEX : BC_JOB_WRITE;
}

static inline int bc_unsaved(const BcStore* d, const BcRecorder* r, u32 b) {
    return b < 2u && r->s[b].pcm && r->s[b].frames && r->s[b].number != d->in[b].number;
}

static inline u32 bc_number_in(const char* name) {        // the recording a file belongs to, or 0
    if (name[0] != 'a') return 0;
    u32 n = 0;
    for (u32 k = 1; k < 6u; ++k) { if (name[k] < '0' || name[k] > '9') return 0; n = n * 10u + (u32)(name[k] - '0'); }
    return n;
}

static inline void bc_boot_step(BcStore* d, BcRecorder* r, BcPlay* play, BcSettings* set, const BcDisk* disk) {
    char name[BC_NAME];
    if (d->boot == (u32)BC_BOOT_WAIT) {
        if (!r->s[0].pcm || !d->scratch || (!r->s[1].pcm && ++d->at < 600u)) return;   // the second buffer may come a little later
        r->loading = 1;
        d->sound_files = 1;
        d->next = 1;
        d->boot = BC_BOOT_SESSIONS;
        d->at = 0;
        bc_clear(&d->session, sizeof d->session);
    } else if (d->boot == (u32)BC_BOOT_SESSIONS) {
        BcSession* f = (BcSession*)d->scratch;
        int got = disk->read(bc_name(name, 's', d->at, -1), f, sizeof *f);
        if (got == BC_DISK_LATER) return;
        int good = bc_whole_file(f, got, BC_MAGIC_SESSION) && bc_kept_good(&f->kept[0]) && bc_kept_good(&f->kept[1]) && bc_play_good(&f->play)
                && f->set.threshold_mode < 2u && f->set.pre < 4u && f->set.snap < 2u && f->set.threshold >= -60 && f->set.threshold <= -3;
        if (good) {
            for (u32 k = 0; k < 2u; ++k) if (f->kept[k].audio >= d->next) d->next = f->kept[k].audio + 1u;
            if (f->next > d->next) d->next = f->next;
            d->named[2u * d->at] = f->kept[0].audio;
            d->named[2u * d->at + 1u] = f->kept[1].audio;
            if (!d->session.magic || f->turn > d->session.turn) bc_copy(&d->session, f, sizeof *f);
        } else if (got != BC_DISK_NONE) d->sound_files = 0;
        if (++d->at < 2u) return;
        if (d->session.magic) {
            d->turn = d->session.turn;
            for (u32 k = 0; k < 2u; ++k) bc_renew(&d->session.kept[k], &d->session.play);
            *play = d->session.play;
            play->since = BC_SINCE;
            *set = d->session.set;
            d->extra = d->session.spare;
            for (u32 k = 0; k < 2u; ++k) { bc_copy(&d->held[k], &d->session.kept[k], sizeof d->held[k]); d->loads[k] = d->held[k].audio != 0; }
        }
        d->boot = BC_BOOT_PROJECTS;
        d->at = 0;
    } else if (d->boot == (u32)BC_BOOT_PROJECTS) {
        BcProject* f = &d->project;
        int got = disk->read(bc_name(name, 'p', d->at + 1u, -1), f, sizeof *f);
        if (got == BC_DISK_LATER) return;
        if (bc_whole_file(f, got, BC_MAGIC_PROJECT) && f->kept.audio && bc_kept_good(&f->kept)) {
            d->projects[d->at].audio = f->kept.audio;
            d->projects[d->at].frames = f->kept.frames;
            d->projects[d->at].count = f->kept.sheet.count;
            bc_renew(&f->kept, &f->play);
            f->play.since = BC_SINCE;
            d->projects[d->at].sum = bc_state_sum(&f->kept, &f->play);
            if (f->kept.audio >= d->next) d->next = f->kept.audio + 1u;
        } else if (got != BC_DISK_NONE) d->sound_files = 0;   // a file this pack cannot read may name a recording
        if (++d->at == (u32)BC_PROJECTS) { d->boot = BC_BOOT_SWEEP; d->at = 0; }
    } else if (d->boot == (u32)BC_BOOT_SWEEP) {           // what a cut power left behind: recordings nothing names
        int n = disk->list((char*)d->scratch, BC_LIST_BYTES);
        if (n == BC_DISK_LATER) return;
        const char* p = (const char*)d->scratch;
        for (int k = 0; k < n; ++k) {
            u32 a = bc_number_in(p);
            if (a >= d->next) d->next = a + 1u;
            if (a && d->sound_files && !bc_named(d, a)) bc_trash(d, a);
            while (*p) ++p;
            ++p;
        }
        d->boot = BC_BOOT_LOAD;
    } else {
        if (d->job != (u32)BC_JOB_NONE) {
            bc_load_step(d, r, disk, d->load_current);
            if (d->job == (u32)BC_JOB_NONE) {
                r->loading = 1;
                if (r->s[d->buffer].frames) d->held[d->load_current ? 0 : 1].audio = 0;
            }
            return;
        }
        u32 k = d->loads[0] ? 0u : 1u;
        if (d->loads[k] && (k == 0 || r->s[1].pcm)) {
            d->loads[k] = 0;
            bc_copy(&d->load, &d->session.kept[k], sizeof d->load);
            d->load_current = k == 0;
            bc_load_begin(d, r, k);
            return;
        }
        if (r->current == (u32)BC_NONE && r->s[1].frames) r->current = 1;
        r->loading = 0;
        d->boot = BC_READY;
        if (d->session.magic) { bc_fill_session(d, r, play, set); d->written = bc_session_sum(&d->session); }
    }
}

// Four times a second, also while nothing may be written: does what is in memory differ from the session on the disk?
static inline void bc_look_for_changes(BcStore* d, const BcRecorder* r, const BcPlay* play, const BcSettings* set, u32 ms) {
    if (ms - d->seen_ms < (u32)BC_LOOK_MS) return;
    d->seen_ms = ms;
    bc_fill_session(d, r, play, set);
    u32 sum = bc_session_sum(&d->session), before = d->pending;
    if (sum != d->seen) d->changed_ms = ms;
    d->seen = sum;
    d->pending = sum != d->written;
    if (d->pending && !before) d->since_ms = ms;
    if (!d->pending) d->hurry = 0;
}

static inline void bc_session_step(BcStore* d, BcRecorder* r, BcPlay* play, BcSettings* set, const BcDisk* disk, u32 ms) {
    char name[BC_NAME];
    bc_fill_session(d, r, play, set);
    BcSession* f = &d->session;
    u32 sum = bc_session_sum(f);
    f->turn = d->turn + 1u;
    f->check = bc_sum_words(f, sizeof *f - 4u);
    int answer = disk->write(bc_name(name, 's', f->turn, -1), f, sizeof *f);
    if (answer != (int)sizeof *f) {
        d->changed_ms = ms;                               // again after the next rest
        if (answer != BC_DISK_LATER && ++d->tries == 3u) bc_say(d, BC_SAID_FULL, 0);
        return;
    }
    d->tries = 0;
    d->turn = f->turn;
    d->written = d->seen = sum;
    d->pending = d->hurry = 0;
    for (u32 k = 0; k < 2u; ++k) {                        // what the file named before: gone, unless something else names it
        u32 at = 2u * (f->turn & 1u) + k, before = d->named[at];
        d->named[at] = f->kept[k].audio;
        bc_trash(d, before);
    }
}

// One step a frame. `may`: whether files may be touched now, and what stands against it (BC_MAY_*).
static inline void bc_store_step(BcStore* d, BcRecorder* r, BcPlay* play, BcSettings* set, const BcDisk* disk, u32 ms, int may) {
    char name[BC_NAME];
    u32 loads = d->job >= (u32)BC_JOB_LOAD_INDEX, works = d->job != (u32)BC_JOB_NONE;
    if (d->boot == (u32)BC_READY && !loads) bc_look_for_changes(d, r, play, set, ms);
    if (may == BC_MAY_NOT) return;
    if (may != BC_MAY) {                                  // only what has waited too long, and only so much that nobody hears it
        if (d->boot != (u32)BC_READY || loads) return;
        u32 c = r->current, sound = works || bc_unsaved(d, r, c);
        if (sound && !d->paced_ms) d->paced_ms = ms + (u32)BC_STARVED_MS;   // when the first piece may go
        if (may == BC_MAY_NOTES && sound && r->s[c & 1u].number != d->stuck) { if ((int)(ms - d->paced_ms) < 0) return; d->paced_ms = ms + (u32)BC_PACE_MS; }
        else { if (d->pending && !sound && ms - d->since_ms >= (u32)BC_STARVED_MS) bc_session_step(d, r, play, set, disk, ms); return; }
    } else if (!works) d->paced_ms = 0;
    if (d->boot != (u32)BC_READY) { bc_boot_step(d, r, play, set, disk); return; }
    if (d->job >= (u32)BC_JOB_LOAD_INDEX) {
        u32 count = d->said_count;
        bc_load_step(d, r, disk, 1);
        if (d->job == (u32)BC_JOB_NONE && count == d->said_count) { *play = d->project.play; play->since = BC_SINCE; d->hurry = 1; bc_say(d, BC_SAID_LOADED, d->said_project); }
        return;
    }
    if (d->want_delete) {
        u32 k = d->want_delete - 1u, audio = d->projects[k].audio;
        int answer = disk->remove(bc_name(name, 'p', k + 1u, -1));
        if (answer == BC_DISK_LATER) return;
        d->want_delete = 0;
        if (answer != 0 && answer != BC_DISK_NONE) { bc_say(d, BC_SAID_FULL, k + 1u); return; }
        d->projects[k].audio = 0;
        bc_trash(d, audio);
        bc_say(d, BC_SAID_DELETED, k + 1u);
        return;
    }
    u32 c = r->current;
    if (d->want_load && d->job == (u32)BC_JOB_NONE && (!bc_unsaved(d, r, c) || r->s[c].number == d->stuck)) {
        u32 k = d->want_load - 1u;
        BcProject* f = &d->project;
        int got = disk->read(bc_name(name, 'p', k + 1u, -1), f, sizeof *f);
        if (got == BC_DISK_LATER) return;
        d->want_load = 0;
        d->said_project = k + 1u;
        if (!bc_whole_file(f, got, BC_MAGIC_PROJECT) || !f->kept.audio || !bc_kept_good(&f->kept) || !bc_play_good(&f->play)) {
            bc_say(d, got == BC_DISK_NONE ? BC_SAID_NO_FILE : BC_SAID_DAMAGED, k + 1u);
            return;
        }
        bc_renew(&f->kept, &f->play);
        bc_copy(&d->load, &f->kept, sizeof d->load);
        bc_load_begin(d, r, r->current == (u32)BC_NONE ? 0u : r->s[1].pcm ? r->current ^ 1u : 0u);
        return;
    }
    if (d->job != (u32)BC_JOB_NONE) { bc_audio_step(d, r, disk); return; }
    u32 b = bc_unsaved(d, r, c) && r->s[c].number != d->stuck ? c : c < 2u && bc_unsaved(d, r, c ^ 1u) && r->s[c ^ 1u].number != d->stuck ? c ^ 1u : 2u;
    if (b < 2u && d->next <= 99999u) {
        BcIndex* x = &d->index;
        bc_clear(x, sizeof *x);
        x->magic = BC_MAGIC_INDEX;
        x->format = BC_FORMAT;
        x->audio = d->next;
        x->stamp = ms ^ r->s[b].peak << 16 ^ r->s[b].frames;
        x->frames = r->s[b].frames;
        x->pieces = bc_pieces(x->frames);
        d->next += 1u;
        d->buffer = b;
        d->number = r->s[b].number;
        d->piece = d->tries = 0;
        d->job = BC_JOB_WRITE;
        return;
    }
    if (d->want_save) {
        u32 k = d->want_save - 1u;
        BcProject* f = &d->project;
        bc_clear(f, sizeof *f);
        f->magic = BC_MAGIC_PROJECT;
        f->format = BC_FORMAT;
        f->bytes = sizeof *f;
        bc_fill(&f->kept, d, r, r->current);
        if (!f->kept.audio) { d->want_save = 0; bc_say(d, BC_SAID_FULL, k + 1u); return; }   // its sound could not be stored
        f->play = *play;
        f->check = bc_sum_words(f, sizeof *f - 4u);
        int answer = disk->write(bc_name(name, 'p', k + 1u, -1), f, sizeof *f);
        if (answer == BC_DISK_LATER) return;
        d->want_save = 0;
        if (answer != (int)sizeof *f) { bc_say(d, BC_SAID_FULL, k + 1u); return; }
        u32 before = d->projects[k].audio;
        d->projects[k].audio = f->kept.audio;
        d->projects[k].frames = f->kept.frames;
        d->projects[k].count = f->kept.sheet.count;
        d->projects[k].sum = bc_state_sum(&f->kept, &f->play);
        bc_trash(d, before);
        bc_say(d, BC_SAID_SAVED, k + 1u);
        return;
    }
    if (d->pending && (d->hurry || ms - d->changed_ms >= (u32)BC_REST_MS || ms - d->since_ms >= (u32)BC_STARVED_MS)) {
        bc_session_step(d, r, play, set, disk, ms);
        return;
    }
    if (d->trashed) {                                     // one file a frame, the index first
        u32 audio = d->trash[d->trashed - 1u];
        if (d->gone == 0 && bc_named(d, audio)) { --d->trashed; return; }
        int answer = disk->remove(bc_name(name, 'a', audio, (int)d->gone - 1));
        if (answer == BC_DISK_LATER) return;
        if (++d->gone > (u32)BC_PIECES) { d->gone = 0; --d->trashed; }
    }
}

#endif
