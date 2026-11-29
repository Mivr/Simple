#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st;

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    (void)rvfx_add_event(&g_st, 2, RVFX_EVENT_START, RVFX_EVENT_END);
}

static const resv_view_t *view_of(unsigned resv) {
    return rvfx_view(&g_st, resv);
}

static const resv_record_t *mirror_of(unsigned resv) {
    return rvfx_mirror(&g_st, resv);
}

static uint32_t ask_cancel(unsigned resv) {
    resv_request_t r = rvfx_cancel(resv);
    rvfx_texts_t why = {{NULL, NULL, NULL, NULL, "Guest called to cancel"}};
    return rvfx_ask_with_texts(&g_st, &r, &why);
}

static resv_core_t pulled(unsigned resv, uint8_t party, int64_t updated_utc) {
    resv_core_t c = rvfx_core(resv, 1, "booth-1", party, 1290);
    c.updated_utc = updated_utc;
    c.texts = RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL;
    return c;
}

static void t_a_pull_while_a_change_waits_keeps_the_change_on_top(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 6, 0);
    resv_core_t outside;
    open_night();
    CHECK_EQ_U64(t, rvfx_seed_row(&g_st, 1, 1, "booth-1"), 1 + 3);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_seed_row(&g_st, 1, 1, "booth-1"), 0);
    CHECK_EQ_U64(t, view_of(1)->core.party, 6);
    outside = pulled(1, 5, RVFX_NOW);
    CHECK_EQ_U64(t, rvfx_put(&g_st, &outside), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_SET);
    CHECK_EQ_U64(t, mirror_of(1)->core.party, 5);
    CHECK_EQ_U64(t, view_of(1)->core.party, 6);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(t, view_of(1)->waiting_fields, RESV_F_PARTY);
    CHECK_EQ_U64(t, view_of(1)->outside_fields, 0);
    outside.arrival_min = 1320;
    outside.updated_utc = RVFX_NOW + 60;
    CHECK_EQ_U64(t, rvfx_put(&g_st, &outside), 2);
    CHECK_EQ_U64(t, rvfx_fact(1)->h.type, RESV_CHANGED_OUTSIDE);
    CHECK_EQ_U64(t, view_of(1)->outside_fields, RESV_F_ARRIVAL);
    CHECK_EQ_I64(t, view_of(1)->outside_utc, RVFX_NOW + 60);
    CHECK_EQ_U64(t, view_of(1)->core.arrival_min, 1320);
}

static void t_two_changes_of_one_reservation_apply_in_order(ctest_t *t) {
    resv_request_t first = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    resv_request_t second = rvfx_update(1, RESV_F_PARTY | RESV_F_TABLE, "booth-2", 6, 0);
    resv_outbound_t out;
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &first), 1);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &second), 2);
    CHECK_EQ_U64(t, view_of(1)->core.party, 6);
    CHECK(t, memcmp(view_of(1)->core.table, "booth-2", 8) == 0);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, out.request.change, 1);
    CHECK(t, !resv_outbound(&g_st.core, &g_st.texts, 2, &out));
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 2), 1);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_NOT_READY);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, mirror_of(1)->core.party, 5);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, out.request.change, 2);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 2), 1);
    CHECK_EQ_U64(t, mirror_of(1)->core.party, 6);
    CHECK(t, memcmp(mirror_of(1)->core.table, "booth-2", 8) == 0);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_IN_SYNC);
    CHECK(t, !resv_next_change(&g_st.core, &g_st.texts, &out));
}

static void t_a_failed_change_then_a_new_one_settles_in_sync(ctest_t *t) {
    resv_request_t first = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    resv_request_t second = rvfx_update(1, RESV_F_ARRIVAL, NULL, 0, 1350);
    const resv_change_t *history[4];
    uint8_t id[16];
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &first), 1);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: table taken"), 1);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(t, view_of(1)->core.party, 4);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &second), 2);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 2), 1);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_IN_SYNC);
    CHECK_EQ_U64(t, view_of(1)->core.arrival_min, 1350);
    rvfx_id(id, 1);
    CHECK_EQ_U64(t, resv_history(&g_st.core, id, history, 4), 2);
    CHECK_EQ_U64(t, history[0]->state, RESV_CHANGE_FAILED);
    CHECK_EQ_STR(t, history[0]->reason, "website: table taken");
    CHECK_EQ_U64(t, history[1]->state, RESV_CHANGE_APPLIED);
}

static uint32_t book_ben(uint8_t id[16]) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1320, RESV_T_NAME | RESV_T_EMAIL);
    rvfx_texts_t guest = {{"Ben Sample", NULL, "ben@example.com", NULL, NULL}};
    uint32_t change = rvfx_ask_with_texts(&g_st, &r, &guest);
    const resv_change_t *c = resv_change(&g_st.core, change);
    if (c != NULL) memcpy(id, c->request.resv, 16);
    return change;
}

static void t_a_booking_born_here_is_applied_then_pulled_under_its_id(ctest_t *t) {
    uint8_t id[16], listed[2][16];
    resv_core_t row;
    rvfx_texts_t outside = {{"Ben Sample (phone)", NULL, "ben@example.com", NULL, NULL}};
    resv_view_t v;
    open_night();
    CHECK_EQ_U64(t, book_ben(id), 1);
    CHECK(t, resv_view(&g_st.core, id, &v));
    CHECK_EQ_U64(t, v.core.status, RESV_ACTIVE);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, NULL, listed, 2), 0);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->applies, 1);
    CHECK_EQ_U64(t, g_st.core.n_records, 1);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, NULL, listed, 2), 1);
    CHECK(t, memcmp(listed[0], id, 16) == 0);
    CHECK(t, rvfx_str_is(resv_view_text(&g_st.core, &g_st.texts, id, RESV_TEXT_NAME), "Ben Sample"));
    row = v.core;
    row.updated_utc = RVFX_NOW + 30;
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &row, &outside), 1 + 1);
    CHECK(t, resv_view(&g_st.core, id, &v));
    CHECK_EQ_U64(t, v.outside_fields, 0);
    CHECK_EQ_U64(t, v.mark, RESV_IN_SYNC);
    CHECK(t, rvfx_str_is(resv_view_text(&g_st.core, &g_st.texts, id, RESV_TEXT_NAME), "Ben Sample (phone)"));
    CHECK_EQ_U64(t, g_st.core.n_records, 1);
}

static void t_an_edit_made_outside_with_no_waiting_change_is_recorded(ctest_t *t) {
    resv_core_t outside = pulled(1, 5, RVFX_NOW);
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0101", "mira@example.com", "Birthday, bring a cake.", NULL}};
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &outside, &texts), 2 + 2);
    CHECK_EQ_U64(t, rvfx_fact(1)->h.type, RESV_CHANGED_OUTSIDE);
    CHECK_EQ_U64(t, view_of(1)->outside_fields, RESV_F_PARTY | RESV_F_NOTES);
    CHECK_EQ_I64(t, view_of(1)->outside_utc, RVFX_NOW);
    CHECK_EQ_U64(t, view_of(1)->core.party, 5);
    CHECK_EQ_U64(t, view_of(1)->mark, RESV_IN_SYNC);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), "Birthday, bring a cake."));
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &outside, &texts), 0);
}

static void t_a_reservation_removed_outside_keeps_its_waiting_change(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    resv_id_t gone;
    resv_outbound_t out;
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    rvfx_id(gone.id, 1);
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_DROP, &gone, sizeof gone), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_REMOVED);
    CHECK_EQ_U64(t, rvfx_status(&g_st, 1), 0);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 1)->state, RESV_CHANGE_WAITING);
    CHECK(t, resv_next_change(&g_st.core, &g_st.texts, &out));
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->applies, 0);
    CHECK_EQ_U64(t, g_st.core.n_records, 0);
    CHECK_EQ_U64(t, g_st.texts.used, 0);
}

static void t_a_change_whose_texts_never_arrive_is_failed_by_the_tick(ctest_t *t) {
    resv_request_t r = rvfx_cancel(1);
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    (void)rvfx_seed_row(&g_st, 2, 1, "booth-2");
    (void)rvfx_seed_row(&g_st, 3, 1, "booth-3");
    (void)rvfx_seed_row(&g_st, 4, 1, "booth-4");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    rvfx_id(r.resv, 2);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 2);
    rvfx_id(r.resv, 3);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 3);
    CHECK_EQ_U64(t, ask_cancel(4), 4);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 2);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->change, 1);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(1))->change, 2);
    CHECK_EQ_STR(t, rvfx_outcome_of(rvfx_fact(1))->reason, "texts incomplete");
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 1);
    CHECK_EQ_U64(t, rvfx_outcome_of(rvfx_fact(0))->change, 3);
    CHECK_EQ_U64(t, rvfx_tick(&g_st), 0);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_MARK_FAILED);
    CHECK_EQ_U64(t, rvfx_status(&g_st, 1), RESV_ACTIVE);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 4)->state, RESV_CHANGE_WAITING);
}

static uint8_t refusal_of(const resv_request_t *r) {
    return rvfx_ask(&g_st, r) != 0 ? 0 : rvfx_reason(rvfx_fact(0));
}

static uint8_t refused_booking(unsigned event, const char *table) {
    resv_request_t r = rvfx_book(event, table, 3, 1380, RESV_T_NAME);
    return refusal_of(&r);
}

static uint8_t refused_move(unsigned resv, const char *table) {
    resv_request_t r = rvfx_update(resv, RESV_F_TABLE, table, 0, 0);
    return refusal_of(&r);
}

static uint8_t refused_reinstate(unsigned resv) {
    resv_request_t r = rvfx_reinstate(resv);
    return refusal_of(&r);
}

static void t_the_table_taken_rule_reads_the_effective_view(ctest_t *t) {
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    (void)rvfx_seed_row(&g_st, 2, 1, "booth-2");
    CHECK_EQ_U64(t, refused_move(2, "booth-1"), RESV_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    CHECK_EQ_U64(t, refused_move(2, "booth-1"), 0);
    CHECK_EQ_U64(t, refused_booking(1, "booth-2"), 0);
    CHECK_EQ_U64(t, refused_booking(1, "booth-1"), RESV_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(t, refused_booking(2, "booth-1"), 0);
    CHECK_EQ_U64(t, refused_reinstate(1), RESV_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(t, refused_move(2, "booth-2"), RESV_REJECT_TABLE_TAKEN);
}

CTEST_SUITE("resv_scenario",
    {"a_pull_while_a_change_waits_keeps_the_change_on_top", t_a_pull_while_a_change_waits_keeps_the_change_on_top},
    {"two_changes_of_one_reservation_apply_in_order", t_two_changes_of_one_reservation_apply_in_order},
    {"a_failed_change_then_a_new_one_settles_in_sync", t_a_failed_change_then_a_new_one_settles_in_sync},
    {"a_booking_born_here_is_applied_then_pulled_under_its_id",
     t_a_booking_born_here_is_applied_then_pulled_under_its_id},
    {"an_edit_made_outside_with_no_waiting_change_is_recorded",
     t_an_edit_made_outside_with_no_waiting_change_is_recorded},
    {"a_reservation_removed_outside_keeps_its_waiting_change",
     t_a_reservation_removed_outside_keeps_its_waiting_change},
    {"a_change_whose_texts_never_arrive_is_failed_by_the_tick",
     t_a_change_whose_texts_never_arrive_is_failed_by_the_tick},
    {"the_table_taken_rule_reads_the_effective_view", t_the_table_taken_rule_reads_the_effective_view})
