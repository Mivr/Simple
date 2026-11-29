#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { LOG_CAP = 512 };

static rfx_store_t g_st, g_replayed;
static ev_t g_log[LOG_CAP];
static size_t g_n_log;

static const char g_cyrillic_title[] = "\xd0\x9f\xd0\xbe\xd0\xb2\xd0\xb5\xd1\x87\xd0\xb5 \xd1\x81\xd0\xb2\xd0\xb5\xd1"
                                       "\x82\xd0\xbb\xd0\xb8\xd0\xbd\xd0\xb0";

static void create_two_requests(void) {
    (void)rfx_create(&g_st, RFX_MIRA, REQUESTS_FEATURE, "Show the guest count of tonight", rfx_fill(150, 'b'));
    (void)rfx_create(&g_st, RFX_TEO, REQUESTS_BUG, g_cyrillic_title, "");
}

static void comment_on_both(void) {
    (void)rfx_add_comment(&g_st, 1, RFX_TEO, "Per night or per calendar day?\nAsking for the bar.");
    (void)rfx_add_comment(&g_st, 2, RFX_MIRA, rfx_fill(REQUESTS_COMMENT_MAX, 'c'));
    (void)rfx_add_comment(&g_st, 1, RFX_MIRA, "Per night.");
}

static void edit_and_move(void) {
    (void)rfx_change(&g_st, 1, RFX_MIRA, NULL, "Guests per night,\tby hour.");
    (void)rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_ACCEPTED, 0);
    (void)rfx_set(&g_st, 2, RFX_TEO, REQUESTS_STATUS_DUPLICATE, 1);
    (void)rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_WITHDRAWN, 0);
    (void)rfx_set(&g_st, 1, RFX_MIRA, REQUESTS_STATUS_PLANNED, 0);
    (void)rfx_change(&g_st, 1, RFX_MIRA, "Guests per night", NULL);
}

static void be_refused(void) {
    (void)rfx_change(&g_st, 1, RFX_TEO, "Mine now", NULL);
    (void)rfx_set(&g_st, 9, RFX_TEO, REQUESTS_STATUS_DONE, 0);
    (void)rfx_set(&g_st, 1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    (void)rfx_send_text(&g_st, REQUESTS_FIELD_TITLE, 1, "Guests per night");
}

static void run_the_session(void) {
    rfx_reset(&g_st);
    rfx_record(g_log, LOG_CAP, &g_n_log);
    create_two_requests();
    comment_on_both();
    edit_and_move();
    be_refused();
    rfx_record(NULL, 0, NULL);
}

static void fold_the_log_into(rfx_store_t *st) {
    size_t i;
    rfx_reset(st);
    for (i = 0; i < g_n_log; i++) rfx_fold(st, &g_log[i]);
}

static void t_the_session_produces_only_durable_facts(ctest_t *t) {
    size_t i, rejected = 0;
    run_the_session();
    CHECK(t, g_n_log > 20 && g_n_log < LOG_CAP);
    for (i = 0; i < g_n_log; i++) {
        const ev_type_t *row = requests_row(g_log[i].h.type);
        CHECK(t, row != NULL && row->cls == EV_DURABLE);
        if (g_log[i].h.type == REQUESTS_REJECTED) rejected++;
    }
    CHECK_EQ_U64(t, rejected, 4);
    CHECK_EQ_U64(t, g_st.list.n_rejected, 4);
}

static void t_the_session_leaves_the_expected_state(ctest_t *t) {
    run_the_session();
    CHECK_EQ_U64(t, g_st.list.n_requests, 2);
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 1), "Guests per night"));
    CHECK(t, rfx_str_is(requests_body(&g_st.bodies, 1), "Guests per night,\tby hour."));
    CHECK(t, rfx_str_is(requests_title(&g_st.list, 2), g_cyrillic_title));
    CHECK_EQ_U64(t, g_st.list.req[0].status, REQUESTS_STATUS_PLANNED);
    CHECK_EQ_U64(t, g_st.list.req[0].prev_status, REQUESTS_STATUS_WITHDRAWN);
    CHECK_EQ_U64(t, g_st.list.req[1].status, REQUESTS_STATUS_DUPLICATE);
    CHECK_EQ_U64(t, g_st.list.req[1].duplicate_of, 1);
    CHECK_EQ_U64(t, g_st.list.req[0].n_comments, 2);
    CHECK_EQ_U64(t, g_st.comments.n_comments, 3);
    CHECK(t, requests_comment_complete(&g_st.comments.comment[1]));
    CHECK_EQ_U64(t, g_st.history.n_changes, 6);
}

static void t_replaying_the_facts_into_zeroed_slices_gives_the_same_bytes(ctest_t *t) {
    run_the_session();
    fold_the_log_into(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed.list, sizeof g_replayed.list, &g_st.list, sizeof g_st.list);
    CHECK_EQ_MEM(t, &g_replayed.bodies, sizeof g_replayed.bodies, &g_st.bodies, sizeof g_st.bodies);
    CHECK_EQ_MEM(t, &g_replayed.comments, sizeof g_replayed.comments, &g_st.comments, sizeof g_st.comments);
    CHECK_EQ_MEM(t, &g_replayed.history, sizeof g_replayed.history, &g_st.history, sizeof g_st.history);
}

static bool is_creation(uint16_t type) {
    return type == REQUESTS_OPENED || type == REQUESTS_COMMENTED;
}

static void t_creation_facts_applied_twice_leave_the_bytes_unchanged(ctest_t *t) {
    size_t i, creations = 0;
    run_the_session();
    fold_the_log_into(&g_replayed);
    for (i = 0; i < g_n_log; i++) {
        if (!is_creation(g_log[i].h.type)) continue;
        rfx_fold(&g_replayed, &g_log[i]);
        creations++;
    }
    CHECK_EQ_U64(t, creations, 5);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_st, sizeof g_st);
}

static void t_a_creation_fact_applied_twice_at_once_is_harmless(ctest_t *t) {
    size_t i;
    rfx_reset(&g_replayed);
    run_the_session();
    for (i = 0; i < g_n_log; i++) {
        rfx_fold(&g_replayed, &g_log[i]);
        if (is_creation(g_log[i].h.type)) rfx_fold(&g_replayed, &g_log[i]);
    }
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_st, sizeof g_st);
}

CTEST_SUITE("requests_replay",
    {"the_session_produces_only_durable_facts", t_the_session_produces_only_durable_facts},
    {"the_session_leaves_the_expected_state", t_the_session_leaves_the_expected_state},
    {"replaying_the_facts_into_zeroed_slices_gives_the_same_bytes",
     t_replaying_the_facts_into_zeroed_slices_gives_the_same_bytes},
    {"creation_facts_applied_twice_leave_the_bytes_unchanged",
     t_creation_facts_applied_twice_leave_the_bytes_unchanged},
    {"a_creation_fact_applied_twice_at_once_is_harmless", t_a_creation_fact_applied_twice_at_once_is_harmless})
