#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

static rfx_store_t g_st;

static uint8_t open_one(void) {
    requests_open_t o = rfx_open(RFX_TEO, REQUESTS_FEATURE, 1, 0);
    return rfx_send(&g_st, REQUESTS_OPEN, &o, sizeof o);
}

static uint8_t comment_one(void) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 1);
    return rfx_send(&g_st, REQUESTS_COMMENT, &c, sizeof c);
}

static uint8_t toggle_status(uint32_t n) {
    uint8_t next = (n % 2u == 0) ? REQUESTS_STATUS_ACCEPTED : REQUESTS_STATUS_PLANNED;
    return rfx_set(&g_st, 1, RFX_TEO, next, 0);
}

static uint8_t edit_one(void) {
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_BODY, 0, 0);
    return rfx_send(&g_st, REQUESTS_EDIT, &d, sizeof d);
}

static uint32_t fill_requests(uint32_t n) {
    uint32_t i, accepted = 0;
    for (i = 0; i < n; i++) {
        if (open_one() == RFX_NOT_REJECTED) accepted++;
    }
    return accepted;
}

static void start(void) {
    rfx_reset(&g_st);
    (void)rfx_create(&g_st, RFX_MIRA, REQUESTS_FEATURE, "Lamps", "Dim.");
}

static void t_the_last_request_is_accepted_then_full(ctest_t *t) {
    rfx_reset(&g_st);
    CHECK_EQ_U64(t, fill_requests(REQUESTS_CAP - 1u), REQUESTS_CAP - 1u);
    CHECK_EQ_U64(t, rfx_create(&g_st, RFX_MIRA, REQUESTS_BUG, "Last", "slot"), REQUESTS_CAP);
    CHECK(t, rfx_str_is(requests_title(&g_st.list, REQUESTS_CAP), "Last"));
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, REQUESTS_CAP), "slot"));
    CHECK_EQ_U64(t, open_one(), REQUESTS_REJECT_FULL);
    CHECK_EQ_U64(t, g_st.list.n_requests, REQUESTS_CAP);
    CHECK_EQ_U64(t, g_st.list.n_rejected, 1);
}

static void t_a_full_list_still_takes_comments_and_status_changes(ctest_t *t) {
    rfx_reset(&g_st);
    CHECK_EQ_U64(t, fill_requests(REQUESTS_CAP), REQUESTS_CAP);
    CHECK_EQ_U64(t, rfx_add_comment(&g_st, REQUESTS_CAP, RFX_MIRA, "Still here"), 1);
    CHECK_EQ_U64(t, rfx_set(&g_st, REQUESTS_CAP, RFX_MIRA, REQUESTS_STATUS_DONE, 0), RFX_NOT_REJECTED);
}

static void t_the_last_comment_is_accepted_then_full(ctest_t *t) {
    uint32_t i, accepted = 0;
    start();
    for (i = 0; i + 1u < REQUESTS_COMMENTS_CAP; i++) {
        if (comment_one() == RFX_NOT_REJECTED) accepted++;
    }
    CHECK_EQ_U64(t, accepted, REQUESTS_COMMENTS_CAP - 1u);
    CHECK_EQ_U64(t, rfx_add_comment(&g_st, 1, RFX_MIRA, "Last word"), REQUESTS_COMMENTS_CAP);
    CHECK(t, rfx_str_is(requests_comment_text(&g_st.comments.comment[REQUESTS_COMMENTS_CAP - 1u]), "Last word"));
    CHECK_EQ_U64(t, comment_one(), REQUESTS_REJECT_COMMENTS_FULL);
    CHECK_EQ_U64(t, g_st.comments.n_comments, REQUESTS_COMMENTS_CAP);
    CHECK_EQ_U64(t, g_st.list.req[0].n_comments, REQUESTS_COMMENTS_CAP);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_DONE, 0), RFX_NOT_REJECTED);
}

static uint32_t fill_history_with_status_changes(uint32_t n) {
    uint32_t i, accepted = 0;
    for (i = 0; i < n; i++) {
        if (toggle_status(i) == RFX_NOT_REJECTED) accepted++;
    }
    return accepted;
}

static void check_history_is_full(ctest_t *t) {
    CHECK_EQ_U64(t, g_st.history.n_changes, REQUESTS_CHANGES_CAP);
    CHECK_EQ_U64(t, toggle_status(1), REQUESTS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, edit_one(), REQUESTS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0), REQUESTS_REJECT_CHANGES_FULL);
    CHECK_EQ_U64(t, g_st.history.n_changes, REQUESTS_CHANGES_CAP);
    CHECK_EQ_U64(t, rfx_add_comment(&g_st, 1, RFX_TEO, "Comments still work"), 1);
}

static void t_the_last_change_as_a_status_change_then_full(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, fill_history_with_status_changes(REQUESTS_CHANGES_CAP - 1u), REQUESTS_CHANGES_CAP - 1u);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_IN_PROGRESS, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.history.change[REQUESTS_CHANGES_CAP - 1u].status, REQUESTS_STATUS_IN_PROGRESS);
    check_history_is_full(t);
}

static void t_the_last_change_as_an_edit_then_full(ctest_t *t) {
    uint32_t i, accepted = 0;
    start();
    for (i = 0; i + 1u < REQUESTS_CHANGES_CAP; i++) {
        if (edit_one() == RFX_NOT_REJECTED) accepted++;
    }
    CHECK_EQ_U64(t, accepted, REQUESTS_CHANGES_CAP - 1u);
    CHECK_EQ_U64(t, rfx_change(&g_st, 1, RFX_MIRA, "Final", NULL), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.history.change[REQUESTS_CHANGES_CAP - 1u].edits, REQUESTS_EDITS_TITLE);
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Final"));
    check_history_is_full(t);
}

CTEST_SUITE("requests_capacity",
    {"the_last_request_is_accepted_then_full", t_the_last_request_is_accepted_then_full},
    {"a_full_list_still_takes_comments_and_status_changes", t_a_full_list_still_takes_comments_and_status_changes},
    {"the_last_comment_is_accepted_then_full", t_the_last_comment_is_accepted_then_full},
    {"the_last_change_as_a_status_change_then_full", t_the_last_change_as_a_status_change_then_full},
    {"the_last_change_as_an_edit_then_full", t_the_last_change_as_an_edit_then_full})
