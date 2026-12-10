// BUTCHER host test (the same stand-in as FUNERAL): included ahead of module/build_r6b_paint.cpp (the base's painting helpers, compiled for the
// computer as they are). The base's card header lays its structures out for the unit's 4-byte addresses and refuses a
// computer's, and the helpers use none of it, so its guard is set here; its OP1F_NAMED is empty, as on the computer.
// The helpers are renamed so that the test's counting stand-ins, which carry the base's names, can call them.
#define OP1F_BUILD_R1_CARD_H
#define OP1F_NAMED(x)
#define op1f_paint_box base_paint_box
#define op1f_paint_line base_paint_line
#define op1f_paint_mask base_paint_mask
#define op1f_paint_text base_paint_text
