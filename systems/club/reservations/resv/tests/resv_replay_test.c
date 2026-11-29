#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

enum { LOG_CAP = 512 };

static rvfx_store_t g_st, g_again;
static ev_t g_log[LOG_CAP];
static size_t g_n_log;

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    rvfx_record(g_log, LOG_CAP, &g_n_log);
}

static uint32_t book_guest(const char *table, const char *name, const char *phone) {
    resv_request_t r = rvfx_book(1, table, 2, 1320, RESV_T_NAME | RESV_T_PHONE);
    rvfx_texts_t guest = {{name, phone, NULL, NULL, NULL}};
    return rvfx_ask_with_texts(&g_st, &r, &guest);
}

static void pull_rows(void) {
    resv_core_t c = rvfx_core(2, 1, "booth-2", 3, 1350);
    resv_cancelled_t k = {{0}, RVFX_NOW - 900};
    rvfx_texts_t texts = {{"Nora Invented", NULL, "nora@example.com", rvfx_fill(140, 'w'), "Weather"}};
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    c.status = RESV_CANCELLED;
    (void)rvfx_put_row(&g_st, &c, &texts);
    rvfx_id(k.id, 2);
    (void)rvfx_send(&g_st, RESV_PUT_CANCELLED, &k, sizeof k);
}

static void run_a_mixed_history(void) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY | RESV_F_ARRIVAL, NULL, 6, 1380);
    resv_id_t gone;
    pull_rows();
    (void)rvfx_ask(&g_st, &r);
    (void)book_guest("terrace-3", "Ivo Invented", "+000 000 0404");
    r = rvfx_reinstate(2);
    (void)rvfx_ask(&g_st, &r);
    (void)rvfx_apply(&g_st, 1);
    (void)rvfx_apply(&g_st, 2);
    (void)rvfx_fail(&g_st, 3, "website: table taken");
    (void)book_guest("terrace-4", "Ana Invented", "");
    (void)rvfx_tick(&g_st);
    pull_rows();
    rvfx_id(gone.id, 2);
    (void)rvfx_send(&g_st, RESV_DROP, &gone, sizeof gone);
    r = rvfx_update(9, RESV_F_PARTY, NULL, 3, 0);
    (void)rvfx_ask(&g_st, &r);
}

static void replay_into(rvfx_store_t *st) {
    size_t i;
    memset(&st->core, 0, sizeof st->core);
    memset(&st->texts, 0, sizeof st->texts);
    for (i = 0; i < g_n_log; i++) {
        resv_fold(&st->core, &g_log[i]);
        resv_texts_fold(&st->texts, &g_log[i]);
    }
}

static void t_replaying_the_facts_rebuilds_both_slices_byte_for_byte(ctest_t *t) {
    open_night();
    run_a_mixed_history();
    CHECK(t, g_n_log > 20);
    CHECK(t, g_n_log < LOG_CAP);
    CHECK(t, g_st.core.n_rejected >= 1);
    CHECK_EQ_U64(t, g_st.core.n_records, 2);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 4)->state, RESV_CHANGE_FAILED);
    replay_into(&g_again);
    CHECK_EQ_MEM(t, &g_again.core, sizeof g_again.core, &g_st.core, sizeof g_st.core);
    CHECK_EQ_MEM(t, &g_again.texts, sizeof g_again.texts, &g_st.texts, sizeof g_st.texts);
}

static void t_every_fact_of_the_log_is_durable(ctest_t *t) {
    size_t i;
    open_night();
    run_a_mixed_history();
    for (i = 0; i < g_n_log; i++) CHECK_EQ_U64(t, rvfx_row(g_log[i].h.type)->cls, EV_DURABLE);
}

static bool holds(const uint8_t *hay, size_t n, const char *needle) {
    size_t len = strlen(needle), i;
    for (i = 0; i + len <= n; i++) {
        if (memcmp(hay + i, needle, len) == 0) return true;
    }
    return false;
}

static bool leaks(const char *text) {
    size_t i;
    for (i = 0; i < g_n_log; i++) {
        uint16_t type = g_log[i].h.type;
        bool answer = type == RESV_REJECTED || type == RESV_FAILED || type == RESV_CHANGED_OUTSIDE;
        if (answer && holds(g_log[i].p.b, sizeof g_log[i].p.b, text)) return true;
    }
    return false;
}

static void t_no_rejection_or_failure_carries_guest_text(ctest_t *t) {
    const char *long_phone = "+000 000 0404 0404 0404 0404 0404";
    uint8_t owner[16];
    uint32_t change;
    open_night();
    change = book_guest("terrace-3", "Ivo Invented", "");
    CHECK_EQ_U64(t, change, 1);
    club_id_from_u32(owner, change);
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_REQUEST_TEXT, owner, RESV_TEXT_NAME, "Ivo Invented"), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_REQUEST_TEXT, owner, RESV_TEXT_PHONE, long_phone), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 1);
    CHECK_EQ_STR(t, rvfx_outcome_of(rvfx_fact(0))->reason, "texts incomplete");
    CHECK(t, !leaks("Ivo"));
    CHECK(t, !leaks("+000"));
    CHECK(t, g_n_log >= 5);
}

CTEST_SUITE("resv_replay",
    {"replaying_the_facts_rebuilds_both_slices_byte_for_byte",
     t_replaying_the_facts_rebuilds_both_slices_byte_for_byte},
    {"every_fact_of_the_log_is_durable", t_every_fact_of_the_log_is_durable},
    {"no_rejection_or_failure_carries_guest_text", t_no_rejection_or_failure_carries_guest_text})
