// BUTCHER: the guide, over the page while HELP is held (as in the owner's other packs). Its first sheet is the page's:
// what each knob does turned, clicked and with shift held. Any knob turned right shows the second: the keys and the way
// through. Part of butcher_pages.h.

struct Sheet { const char *what, *how, *row[4][4]; };     // turn, click; with shift: turn, click
enum { SHEET_SLICER = 7 };
static const Sheet SHEETS[8] = {
    {"RECORD", "THE SOURCE IS CHOSEN ON THE [INPUT] SCREEN",
     {{"MONITOR", "RECORD, STOP", "ITS LEVEL", 0}, {"HAND OR SOUND", 0, 0, 0}, {"START AT", "SWAP TAKES", 0, 0}, {"PRE-ROLL", "CANCEL", 0, 0}}},
    {"TRIM", "KEYS PLAY ITS START, THE LAST FOUR ITS END",
     {{"ZOOM", "OTHER END", "SCROLL", 0}, {"START", "TRUNCATE", "FINE START", "NORMALIZE"}, {"END", "UNTRIM", "FINE END", 0}, {"LEVEL", "UNDO", "LEVEL", 0}}},
    {"CHOP", "EACH CHOP GETS A KEY, FROM THE LEFT",
     {{"ZOOM", "CUT HERE", "SCROLL", "SNAP"}, {"CHOP START", "OPEN SLICE", "FINE START", 0}, {"CHOOSE CHOP", "JOIN TO LAST", 0, 0}, {"CHOP END", "UNDO", "FINE END", 0}}},
    {"EDIT", "THE KNOBS HAVE ONE ROW. [T3] BRINGS THE NEXT",
     {{"ITS SETTING", "COPY TO ALL", 0, 0}, {"ITS SETTING", "REVERSE", "FINE START", 0}, {"ITS SETTING", "SHOT OR GATE", "FINE END", 0}, {"ITS SETTING", "UNDO", 0, 0}}},
    {"PLAY", "RESAMPLE MAKES YOUR PLAYING A NEW TAKE",
     {{"CHOPS, NOTES", "PROJECTS", 0, 0}, {"MONO, POLY", "VELOCITY", 0, 0}, {"OCTAVE", "RESAMPLE", 0, 0}, {"LEVEL", "STOP ALL", "LEVEL", 0}}},
    {"PROJECTS", "COPIES OF YOUR WORK TO COME BACK TO",
     {{"CHOOSE", "LOAD", "BY EIGHT", 0}, {0, "DELETE", 0, 0}, {0, "SAVE HERE", 0, 0}, {0, "BACK", 0, 0}}},
    {"COLOR", "TRY OLD SAMPLERS ON THE KEYS, THEN APPLY",
     {{"WHICH ONE", "APPLY", 0, 0}, {"HOW MUCH", 0, 0, 0}, {"COMPARE", "COMPARE", 0, 0}, {"LEVEL", "UNDO", "LEVEL", 0}}},
    {"SLICE", "LOOK, TAP KEYS, THEN KEEP OR CANCEL",
     {{"ZOOM", "KEEP", "SCROLL", 0}, {"HOW TO SLICE", 0, 0, 0}, {"HOW MANY", 0, 0, 0}, {0, "CANCEL", 0, 0}}},
};
static const char* const KNOB_NAMES[4] = {"DARK BLUE", "TAN", "WHITE", "ORANGE"};

static void sheet_head(const char* t, const char* more) {
    box(0, 0, 480, 28, WHITE);
    text(12, 4, t, BLACK, MIDDLE);
    text_right(468, 6, more, BLACK);
}

static void paint_help() {
    u32 v = view;
    const Sheet* h = &SHEETS[v == (u32)VIEW_CHOP && ui.slicing ? (u32)SHEET_SLICER : v];
    if (!help_page) {
        sheet_head(h->what, "TURN ANY KNOB FOR MORE");
        text(12, 34, h->how, WHITE);
        SPILL(width(h->how) > 456);
        mask(34, 56, SIGN, SIGN, SIGN_TURN, GREY);
        text(56, 57, "TURN", GREY);
        mask(190, 56, SIGN, SIGN, SIGN_DISC, GREY);
        mask(190, 56, SIGN, SIGN, SIGN_PRESS, GROUND);
        text(212, 57, "CLICK", GREY);
        text(338, 57, "[SHIFT] HELD", GREY);
        for (u32 n = 0; n < 4u; ++n) {
            int y = 78 + (int)n * 36;
            box(6, y, 468, 34, PANEL);
            box(6, y, 18, 34, FACES[n]);
            text(34, y + 1, KNOB_NAMES[n], KNOBS[n], TINY);
            if (h->row[n][0]) text(34, y + 17, h->row[n][0], WHITE);
            if (h->row[n][1]) text(190, y + 17, h->row[n][1], WHITE);
            for (u32 c = 0; c < 2u; ++c) if (h->row[n][2u + c]) {
                int by = h->row[n][2u + (c ^ 1u)] ? (c ? y + 18 : y + 2) : y + 9;   // both: one over the other
                SPILL(width(h->row[n][2u + c], TINY) > 112);
                if (c) { mask(338, by - 1, SIGN, SIGN, SIGN_DISC, GREY); mask(338, by - 1, SIGN, SIGN, SIGN_PRESS, PANEL); } else mask(338, by - 1, SIGN, SIGN, SIGN_TURN, GREY);
                text(360, by + 1, h->row[n][2u + c], WHITE, TINY);
            }
            SPILL(h->row[n][0] && width(h->row[n][0]) > 150);
            SPILL(h->row[n][1] && width(h->row[n][1]) > 142);
        }
        return;
    }
    sheet_head("OVERVIEW", "KEYS ARE SQUARE, KNOBS ARE ROUND");
    static const char* const LINES[8] = {"[T1] RECORD \011 TRIM", "[T3] EDIT, 3 ROWS", "PRESS A [T] KEY AGAIN FOR ITS OTHER PAGE \011", TURN_WHITE " TURN A KNOB      " CLICK_WHITE " CLICK: PRESS THE KNOB",
        CLICK_BLUE " DARK BLUE: YES     " CLICK_ORANGE " ORANGE: NO, UNDO", "[SHIFT] HOLD IT: THE KNOBS DO MORE", "[SHIFT] + [T1] ENGINES  [T3] EFFECTS  [T4] LFOS", "[DROP] BRINGS IN WHAT YOU LIFTED FROM TAPE"};
    for (int n = 0, y = 36; n < 8; ++n, y += 24) {
        text(12, y, LINES[n], n < 2 ? WHITE : GREY);
        SPILL(width(LINES[n]) > 460);
        if (n < 2) text(250, y, n ? "[T4] PLAY \011 PROJECTS" : "[T2] CHOP \011 COLOR", WHITE);
    }
}
