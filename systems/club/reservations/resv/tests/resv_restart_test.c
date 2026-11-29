#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

enum { LOG_CAP = 256, NOTES_BYTES = 156 };

static rvfx_store_t g_st, g_before;
static ev_t g_log[LOG_CAP];
static size_t g_n_log;
static char g_stored[NOTES_BYTES + 1], g_other[NOTES_BYTES + 1], g_next[NOTES_BYTES + 1];

static void fill(char *text, char c, size_t n) {
    memset(text, c, n);
    text[n] = '\0';
}

static void owner_of(uint8_t owner[16]) {
    rvfx_id(owner, 1);
}

static unsigned send_parts(uint16_t type, const uint8_t owner[16], uint8_t field, const char *text, size_t parts) {
    unsigned facts = 0;
    size_t k;
    for (k = 0; k < parts; k++) {
        textparts_part_t p = rvfx_part(owner, field, text, k);
        facts += rvfx_send(&g_st, type, &p, sizeof p);
    }
    return facts;
}

static unsigned pull_notes(const char *text) {
    uint8_t owner[16];
    owner_of(owner);
    return rvfx_send_text(&g_st, RESV_PUT_TEXT, owner, RESV_TEXT_NOTES, text);
}

static unsigned interrupt_after(const char *text, size_t parts) {
    uint8_t owner[16];
    owner_of(owner);
    return send_parts(RESV_PUT_TEXT, owner, RESV_TEXT_NOTES, text, parts);
}

static void open_row_with_notes(void) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    rvfx_record(g_log, LOG_CAP, &g_n_log);
    c.texts = RESV_T_NOTES;
    (void)rvfx_put(&g_st, &c);
    fill(g_stored, 'a', NOTES_BYTES);
    fill(g_other, 'b', NOTES_BYTES);
    (void)pull_notes(g_stored);
}

static bool notes_are(const char *text) {
    return rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), text);
}

static void t_a_repull_after_an_interruption_never_mixes_two_pulls(ctest_t *t) {
    open_row_with_notes();
    CHECK_EQ_U64(t, interrupt_after(g_other, 2), 2);
    CHECK_EQ_U64(t, g_st.texts.stage.state.next_part, 2);
    memcpy(g_next, g_stored, sizeof g_next);
    g_next[150] = 'z';
    CHECK_EQ_U64(t, pull_notes(g_next), 3);
    CHECK(t, notes_are(g_next));
    CHECK_EQ_U64(t, g_st.texts.stage.state.n_parts, 0);
    CHECK_EQ_U64(t, g_st.texts.n_refused, 0);
}

static void t_a_repull_of_another_part_count_after_an_interruption_is_whole(ctest_t *t) {
    open_row_with_notes();
    CHECK_EQ_U64(t, interrupt_after(g_other, 1), 1);
    CHECK_EQ_U64(t, pull_notes("Window seat, two candles."), 1);
    CHECK(t, notes_are("Window seat, two candles."));
    fill(g_next, 'c', 2 * TEXTPARTS_PART_BYTES + 20);
    CHECK_EQ_U64(t, interrupt_after(g_other, 2), 2);
    CHECK_EQ_U64(t, pull_notes(g_next), 3);
    CHECK(t, notes_are(g_next));
}

static void t_a_repull_of_the_identical_text_after_an_interruption_restores_it(ctest_t *t) {
    open_row_with_notes();
    CHECK_EQ_U64(t, interrupt_after(g_other, 2), 2);
    CHECK_EQ_U64(t, pull_notes(g_stored), 3);
    CHECK(t, notes_are(g_stored));
    CHECK_EQ_U64(t, g_st.texts.stage.state.n_parts, 0);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, 0);
    g_before = g_st;
    CHECK_EQ_U64(t, pull_notes(g_stored), 0);
    CHECK_EQ_MEM(t, &g_st.texts, sizeof g_st.texts, &g_before.texts, sizeof g_before.texts);
}

static void t_an_identical_repull_after_an_interruption_is_no_change_outside(ctest_t *t) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    open_row_with_notes();
    c.texts = RESV_T_NOTES;
    c.updated_utc = RVFX_NOW;
    CHECK_EQ_U64(t, rvfx_put(&g_st, &c), 1);
    CHECK_EQ_U64(t, interrupt_after(g_other, 2), 2);
    CHECK_EQ_U64(t, pull_notes(g_stored), 3);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, 0);
    memcpy(g_next, g_stored, sizeof g_next);
    g_next[10] = 'z';
    CHECK_EQ_U64(t, pull_notes(g_next), 3 + 1);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, RESV_F_NOTES);
}

static void t_a_repull_of_an_unchanged_row_still_adds_nothing(ctest_t *t) {
    size_t logged;
    open_row_with_notes();
    logged = g_n_log;
    g_before = g_st;
    CHECK_EQ_U64(t, pull_notes(g_stored), 0);
    CHECK_EQ_U64(t, rvfx_seed_row(&g_st, 2, 1, "booth-2"), 4);
    CHECK_EQ_U64(t, rvfx_seed_row(&g_st, 2, 1, "booth-2"), 0);
    CHECK_EQ_U64(t, g_n_log, logged + 4);
    CHECK(t, memcmp(&g_st.texts.stage, &g_before.texts.stage, sizeof g_st.texts.stage) == 0);
}

static void t_a_half_text_of_another_field_does_not_force_a_rewrite(ctest_t *t) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    uint8_t owner[16];
    open_row_with_notes();
    c.texts = RESV_T_NOTES | RESV_T_NAME;
    c.updated_utc++;
    (void)rvfx_put(&g_st, &c);
    owner_of(owner);
    CHECK_EQ_U64(t, send_parts(RESV_PUT_TEXT, owner, RESV_TEXT_NAME, rvfx_fill(100, 'n'), 1), 1);
    CHECK_EQ_U64(t, pull_notes(g_stored), 0);
}

static void t_replaying_a_restarted_pull_gives_the_same_slices(ctest_t *t) {
    size_t i;
    open_row_with_notes();
    (void)interrupt_after(g_other, 2);
    (void)pull_notes(g_stored);
    memset(&g_before.core, 0, sizeof g_before.core);
    memset(&g_before.texts, 0, sizeof g_before.texts);
    for (i = 0; i < g_n_log; i++) {
        resv_fold(&g_before.core, &g_log[i]);
        resv_texts_fold(&g_before.texts, &g_log[i]);
    }
    CHECK_EQ_MEM(t, &g_before.core, sizeof g_before.core, &g_st.core, sizeof g_st.core);
    CHECK_EQ_MEM(t, &g_before.texts, sizeof g_before.texts, &g_st.texts, sizeof g_st.texts);
}

static uint32_t ask_cancel(void) {
    resv_request_t r = rvfx_cancel(1);
    return rvfx_ask(&g_st, &r);
}

static void t_a_request_text_resent_from_its_first_part_is_whole(ctest_t *t) {
    uint8_t owner[16];
    open_row_with_notes();
    fill(g_next, 'r', RESV_CANCEL_REASON_MAX);
    CHECK_EQ_U64(t, ask_cancel(), 1);
    club_id_from_u32(owner, 1);
    CHECK_EQ_U64(t, send_parts(RESV_REQUEST_TEXT, owner, RESV_TEXT_REASON, g_next, 2), 2);
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_REQUEST_TEXT, owner, RESV_TEXT_REASON, "Guest called"), 1);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_REASON), "Guest called"));
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: busy"), 1);
    CHECK_EQ_U64(t, ask_cancel(), 2);
    club_id_from_u32(owner, 2);
    CHECK_EQ_U64(t, send_parts(RESV_REQUEST_TEXT, owner, RESV_TEXT_REASON, g_next, 1), 1);
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_REQUEST_TEXT, owner, RESV_TEXT_REASON, g_next), 3);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_REASON), g_next));
}

CTEST_SUITE("resv_restart",
    {"a_repull_after_an_interruption_never_mixes_two_pulls", t_a_repull_after_an_interruption_never_mixes_two_pulls},
    {"a_repull_of_another_part_count_after_an_interruption_is_whole",
     t_a_repull_of_another_part_count_after_an_interruption_is_whole},
    {"a_repull_of_the_identical_text_after_an_interruption_restores_it",
     t_a_repull_of_the_identical_text_after_an_interruption_restores_it},
    {"an_identical_repull_after_an_interruption_is_no_change_outside",
     t_an_identical_repull_after_an_interruption_is_no_change_outside},
    {"a_repull_of_an_unchanged_row_still_adds_nothing", t_a_repull_of_an_unchanged_row_still_adds_nothing},
    {"a_half_text_of_another_field_does_not_force_a_rewrite",
     t_a_half_text_of_another_field_does_not_force_a_rewrite},
    {"replaying_a_restarted_pull_gives_the_same_slices", t_replaying_a_restarted_pull_gives_the_same_slices},
    {"a_request_text_resent_from_its_first_part_is_whole", t_a_request_text_resent_from_its_first_part_is_whole})
