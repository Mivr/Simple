#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum {
    SAME_BY_ANOTHER,
    WITHDRAW_BY_AUTHOR,
    WITHDRAW_BY_ANOTHER,
    EDIT_BY_AUTHOR,
    EDIT_BY_ANOTHER,
    COMMENT_BY_ANYONE,
    ACTIONS
};

static rfx_store_t g_st;

static uint32_t original_for(uint8_t status) {
    return status == REQUESTS_STATUS_DUPLICATE ? 2u : 0u;
}

static void bring_to(uint8_t status) {
    rfx_reset(&g_st);
    (void)rfx_create(&g_st, RFX_MIRA, REQUESTS_FEATURE, "Lamps", "Dim.");
    (void)rfx_create(&g_st, RFX_TEO, REQUESTS_BUG, "Door", "");
    (void)rfx_create(&g_st, RFX_TEO, REQUESTS_BUG, "Bell", "");
    if (status == REQUESTS_STATUS_WITHDRAWN) {
        (void)rfx_set(&g_st, 1, RFX_MIRA, status, 0);
    } else if (status != REQUESTS_STATUS_NEW) {
        (void)rfx_set(&g_st, 1, RFX_TEO, status, original_for(status));
    }
}

static uint8_t act(uint8_t status, int action) {
    switch (action) {
    case SAME_BY_ANOTHER: return rfx_set(&g_st, 1, RFX_TEO, status, original_for(status));
    case WITHDRAW_BY_AUTHOR: return rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0);
    case WITHDRAW_BY_ANOTHER: return rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_WITHDRAWN, 0);
    case EDIT_BY_AUTHOR: return rfx_change(&g_st, 1, RFX_MIRA, "Lights", NULL);
    case EDIT_BY_ANOTHER: return rfx_change(&g_st, 1, RFX_TEO, "Lights", NULL);
    default: return rfx_add_comment(&g_st, 1, RFX_TEO, "Seen") != 0 ? RFX_NOT_REJECTED : RFX_NO_FACT;
    }
}

static uint8_t status_after(uint8_t status, int action, uint8_t reason) {
    return action == WITHDRAW_BY_AUTHOR && reason == RFX_NOT_REJECTED ? REQUESTS_STATUS_WITHDRAWN : status;
}

static void check_columns(ctest_t *t, uint8_t status, const uint8_t expected[ACTIONS]) {
    int action;
    for (action = 0; action < ACTIONS; action++) {
        uint8_t reason;
        bring_to(status);
        CHECK_EQ_U64(t, g_st.list.req[0].status, status);
        reason = act(status, action);
        CHECK_EQ_U64(t, reason, expected[action]);
        CHECK_EQ_U64(t, g_st.list.req[0].status, status_after(status, action, reason));
    }
}

static void check_set_another_status(ctest_t *t, uint8_t status, uint32_t by, uint8_t expected) {
    uint8_t next;
    for (next = REQUESTS_STATUS_NEW; next <= REQUESTS_STATUS_LAST; next++) {
        uint8_t prev;
        if (next == status || next == REQUESTS_STATUS_WITHDRAWN) continue;
        bring_to(status);
        prev = g_st.list.req[0].prev_status;
        CHECK_EQ_U64(t, rfx_set(&g_st, 1, by, next, original_for(next)), expected);
        CHECK_EQ_U64(t, g_st.list.req[0].status, expected == RFX_NOT_REJECTED ? next : status);
        CHECK_EQ_U64(t, g_st.list.req[0].prev_status, expected == RFX_NOT_REJECTED ? status : prev);
    }
}

static const uint8_t g_open_row[ACTIONS] = {REQUESTS_REJECT_SAME_STATUS, RFX_NOT_REJECTED, REQUESTS_REJECT_NOT_AUTHOR,
                                            RFX_NOT_REJECTED, REQUESTS_REJECT_NOT_AUTHOR, RFX_NOT_REJECTED};
static const uint8_t g_closed_row[ACTIONS] = {REQUESTS_REJECT_SAME_STATUS, REQUESTS_REJECT_CLOSED,
                                              REQUESTS_REJECT_NOT_AUTHOR,  REQUESTS_REJECT_CLOSED,
                                              REQUESTS_REJECT_NOT_AUTHOR,  RFX_NOT_REJECTED};
static const uint8_t g_withdrawn_row[ACTIONS] = {REQUESTS_REJECT_SAME_STATUS, REQUESTS_REJECT_SAME_STATUS,
                                                 REQUESTS_REJECT_SAME_STATUS, REQUESTS_REJECT_CLOSED,
                                                 REQUESTS_REJECT_NOT_AUTHOR,  RFX_NOT_REJECTED};

static void t_open_request_row(ctest_t *t) {
    uint8_t status;
    for (status = REQUESTS_STATUS_NEW; status <= REQUESTS_STATUS_IN_PROGRESS; status++) {
        check_set_another_status(t, status, RFX_TEO, RFX_NOT_REJECTED);
        check_columns(t, status, g_open_row);
    }
}

static void t_closed_request_row(ctest_t *t) {
    uint8_t status;
    for (status = REQUESTS_STATUS_DONE; status <= REQUESTS_STATUS_DUPLICATE; status++) {
        check_set_another_status(t, status, RFX_TEO, RFX_NOT_REJECTED);
        check_columns(t, status, g_closed_row);
    }
}

static void t_withdrawn_request_row(ctest_t *t) {
    check_set_another_status(t, REQUESTS_STATUS_WITHDRAWN, RFX_MIRA, RFX_NOT_REJECTED);
    check_set_another_status(t, REQUESTS_STATUS_WITHDRAWN, RFX_TEO, REQUESTS_REJECT_WITHDRAWN);
    check_columns(t, REQUESTS_STATUS_WITHDRAWN, g_withdrawn_row);
    bring_to(REQUESTS_STATUS_WITHDRAWN);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0), REQUESTS_REJECT_SAME_STATUS);
}

static void t_edit_and_comment_leave_the_status_and_its_time(ctest_t *t) {
    bring_to(REQUESTS_STATUS_PLANNED);
    CHECK_EQ_U64(t, act(REQUESTS_STATUS_PLANNED, EDIT_BY_AUTHOR), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, act(REQUESTS_STATUS_PLANNED, COMMENT_BY_ANYONE), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.list.req[0].status, REQUESTS_STATUS_PLANNED);
    CHECK_EQ_I64(t, g_st.list.req[0].changed_utc, RFX_NOW + 120);
    CHECK_EQ_U64(t, g_st.history.n_changes, 2);
}

static void t_duplicate_may_move_to_another_original(ctest_t *t) {
    bring_to(REQUESTS_STATUS_DUPLICATE);
    CHECK_EQ_U64(t, g_st.list.req[0].duplicate_of, 2);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_DUPLICATE, 3), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.list.req[0].duplicate_of, 3);
    CHECK_EQ_U64(t, g_st.list.req[0].prev_status, REQUESTS_STATUS_DUPLICATE);
    CHECK_EQ_U64(t, rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_ACCEPTED, 0), RFX_NOT_REJECTED);
    CHECK_EQ_U64(t, g_st.list.req[0].duplicate_of, 0);
}

static void t_a_new_request_starts_in_new_and_parts_never_move_it(ctest_t *t) {
    bring_to(REQUESTS_STATUS_NEW);
    CHECK_EQ_U64(t, g_st.list.req[0].status, REQUESTS_STATUS_NEW);
    CHECK_EQ_U64(t, g_st.list.req[0].prev_status, 0);
    CHECK(t, requests_title_complete(&g_st.list, 1));
    CHECK_EQ_I64(t, g_st.list.req[0].changed_utc, RFX_NOW);
}

CTEST_SUITE("requests_state",
    {"open_request_row", t_open_request_row},
    {"closed_request_row", t_closed_request_row},
    {"withdrawn_request_row", t_withdrawn_request_row},
    {"edit_and_comment_leave_the_status_and_its_time", t_edit_and_comment_leave_the_status_and_its_time},
    {"duplicate_may_move_to_another_original", t_duplicate_may_move_to_another_original},
    {"a_new_request_starts_in_new_and_parts_never_move_it", t_a_new_request_starts_in_new_and_parts_never_move_it})
