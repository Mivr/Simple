#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st;
static resv_view_t g_list[8];

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
    (void)rvfx_add_event(&g_st, 2, RVFX_EVENT_START, RVFX_EVENT_END);
}

static void seed(unsigned resv, const char *table, uint16_t arrival) {
    resv_core_t c = rvfx_core(resv, 1, table, 4, arrival);
    (void)rvfx_put(&g_st, &c);
}

static size_t list(unsigned event, bool with_cancelled) {
    uint8_t id[16];
    memset(g_list, 0, sizeof g_list);
    rvfx_event_id(id, event);
    return resv_list_event(&g_st.core, id, with_cancelled, g_list, 8);
}

static unsigned number_of(const resv_view_t *v) {
    return ((unsigned)v->core.id[14] << 8) | v->core.id[15];
}

static uint32_t ask_cancel(unsigned resv) {
    resv_request_t r = rvfx_cancel(resv);
    return rvfx_ask(&g_st, &r);
}

static void t_the_list_orders_by_arrival_then_table_then_id(ctest_t *t) {
    open_night();
    seed(1, "booth-2", 1320);
    seed(2, "booth-1", 1320);
    seed(3, "booth-9", 1260);
    seed(4, "booth-1", 1320);
    CHECK_EQ_U64(t, list(1, false), 4);
    CHECK_EQ_U64(t, number_of(&g_list[0]), 3);
    CHECK_EQ_U64(t, number_of(&g_list[1]), 2);
    CHECK_EQ_U64(t, number_of(&g_list[2]), 4);
    CHECK_EQ_U64(t, number_of(&g_list[3]), 1);
    CHECK_EQ_U64(t, list(2, false), 0);
}

static void t_the_list_counts_all_but_writes_only_cap(ctest_t *t) {
    uint8_t id[16];
    unsigned resv;
    open_night();
    for (resv = 1; resv <= 12; resv++) seed(resv, "booth-1", (uint16_t)(1400 - resv));
    rvfx_event_id(id, 1);
    CHECK_EQ_U64(t, resv_list_event(&g_st.core, id, false, g_list, 3), 12);
    CHECK_EQ_U64(t, number_of(&g_list[0]), 12);
    CHECK_EQ_U64(t, number_of(&g_list[2]), 10);
    CHECK_EQ_U64(t, resv_list_event(&g_st.core, id, false, NULL, 0), 12);
    CHECK_EQ_U64(t, resv_list_event(NULL, id, false, g_list, 3), 0);
    CHECK_EQ_U64(t, resv_list_event(&g_st.core, NULL, false, g_list, 3), 0);
}

static void t_a_waiting_cancel_leaves_the_list_unless_cancelled_are_asked_for(ctest_t *t) {
    open_night();
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(t, ask_cancel(1), 1);
    CHECK_EQ_U64(t, list(1, false), 1);
    CHECK_EQ_U64(t, number_of(&g_list[0]), 2);
    CHECK_EQ_U64(t, list(1, true), 2);
    CHECK_EQ_U64(t, g_list[0].core.status, RESV_CANCELLED);
    CHECK_EQ_I64(t, g_list[0].cancelled_utc, RVFX_NOW);
    CHECK_EQ_U64(t, g_list[0].core.texts & RESV_T_REASON, RESV_T_REASON);
}

static void t_a_waiting_booking_is_listed_and_a_failed_one_is_not_booked(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1290, RESV_T_NAME);
    open_night();
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, list(1, false), 1);
    CHECK_EQ_U64(t, g_list[0].core.status, RESV_ACTIVE);
    CHECK_EQ_U64(t, g_list[0].mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(t, g_list[0].waiting_fields, RESV_F_BOOK);
    CHECK_EQ_I64(t, g_list[0].core.created_utc, RVFX_NOW);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 1, "website: guest already booked"), 1);
    CHECK_EQ_U64(t, list(1, false), 1);
    CHECK_EQ_U64(t, g_list[0].core.status, RESV_NOT_BOOKED);
    CHECK_EQ_U64(t, g_list[0].mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(t, g_list[0].last_change, 1);
}

static void t_a_waiting_move_frees_the_old_table(ctest_t *t) {
    resv_request_t move = rvfx_update(1, RESV_F_TABLE, "booth-5", 0, 0);
    resv_request_t book = rvfx_book(1, "booth-1", 2, 1290, RESV_T_NAME);
    open_night();
    seed(1, "booth-1", 1320);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &book), 0);
    CHECK_EQ_U64(t, rvfx_reason(rvfx_fact(0)), RESV_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &move), 1);
    CHECK(t, memcmp(rvfx_view(&g_st, 1)->core.table, "booth-5", 8) == 0);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &book), 2);
}

static void t_marks_follow_the_newest_change(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    open_night();
    seed(1, "booth-1", 1320);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_IN_SYNC);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 2);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 2, "website: busy"), 1);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_MARK_WAITING);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_MARK_FAILED);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->last_change, 2);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 3);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 3), 1);
    CHECK_EQ_U64(t, rvfx_mark(&g_st, 1), RESV_IN_SYNC);
}

static void t_effective_text_comes_from_the_newest_covering_change(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_NOTES, NULL, 0, 0);
    rvfx_texts_t first = {{NULL, NULL, NULL, "Window seat", NULL}};
    rvfx_texts_t second = {{NULL, NULL, NULL, "Near the stage", NULL}};
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1320);
    rvfx_texts_t mirror = {{"Mira Example", NULL, NULL, "Quiet table", NULL}};
    open_night();
    (void)rvfx_put_row(&g_st, &c, &mirror);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), "Quiet table"));
    r.texts = RESV_T_NOTES;
    CHECK_EQ_U64(t, rvfx_ask_with_texts(&g_st, &r, &first), 1);
    CHECK_EQ_U64(t, rvfx_ask_with_texts(&g_st, &r, &second), 2);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), "Near the stage"));
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NAME), "Mira Example"));
    r.texts = 0;
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 3);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, RESV_TEXT_NOTES).len, 0);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->core.texts & RESV_T_NOTES, 0);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, 0).len, 0);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, 6).len, 0);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 2, RESV_TEXT_NAME).len, 0);
}

static void t_history_lists_every_change_oldest_first(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 5, 0);
    const resv_change_t *out[2];
    uint8_t id[16];
    open_night();
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, ask_cancel(2), 2);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 3);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 4);
    rvfx_id(id, 1);
    CHECK_EQ_U64(t, resv_history(&g_st.core, id, out, 2), 3);
    CHECK_EQ_U64(t, out[0]->request.change, 1);
    CHECK_EQ_U64(t, out[1]->request.change, 3);
    CHECK_EQ_U64(t, resv_history(&g_st.core, id, NULL, 0), 3);
    CHECK_EQ_U64(t, resv_history(NULL, id, out, 2), 0);
    CHECK(t, resv_change(&g_st.core, 0) == NULL);
    CHECK(t, resv_change(&g_st.core, 9) == NULL);
    CHECK_EQ_U64(t, resv_change(&g_st.core, 2)->request.kind, RESV_CANCEL);
}

static void t_counts_report_waiting_failed_and_bookings(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1290, RESV_T_NAME);
    resv_counts_t n;
    open_night();
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, ask_cancel(1), 2);
    CHECK_EQ_U64(t, ask_cancel(2), 3);
    CHECK_EQ_U64(t, rvfx_fail(&g_st, 3, "website: busy"), 1);
    resv_counts(&g_st.core, &n);
    CHECK_EQ_U64(t, n.records, 2);
    CHECK_EQ_U64(t, n.waiting, 2);
    CHECK_EQ_U64(t, n.failed, 1);
    CHECK_EQ_U64(t, n.bookings_waiting, 1);
    resv_counts(NULL, &n);
    CHECK_EQ_U64(t, n.records + n.waiting + n.failed + n.bookings_waiting, 0);
    resv_counts(&g_st.core, NULL);
}

static void t_record_ids_walk_the_mirror_in_byte_order(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1290, RESV_T_NAME);
    uint8_t out[2][16], after[16];
    open_night();
    seed(300, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    seed(40, "booth-3", 1320);
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, NULL, out, 2), 2);
    rvfx_id(after, 2);
    CHECK(t, memcmp(out[0], after, 16) == 0);
    rvfx_id(after, 40);
    CHECK(t, memcmp(out[1], after, 16) == 0);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, after, out, 2), 1);
    rvfx_id(after, 300);
    CHECK(t, memcmp(out[0], after, 16) == 0);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, after, out, 2), 0);
    CHECK_EQ_U64(t, resv_record_ids(&g_st.core, NULL, out, 0), 0);
    CHECK_EQ_U64(t, resv_record_ids(NULL, NULL, out, 2), 0);
}

static void t_selectors_take_null_arguments(ctest_t *t) {
    resv_view_t v;
    uint8_t id[16];
    open_night();
    seed(1, "booth-1", 1320);
    rvfx_id(id, 1);
    CHECK(t, !resv_view(NULL, id, &v));
    CHECK(t, !resv_view(&g_st.core, NULL, &v));
    CHECK(t, !resv_view(&g_st.core, id, NULL));
    CHECK(t, resv_view(&g_st.core, id, &v));
    CHECK_EQ_U64(t, resv_view_text(NULL, &g_st.texts, id, 1).len, 0);
    CHECK_EQ_U64(t, resv_view_text(&g_st.core, NULL, id, 1).len, 0);
    CHECK(t, resv_change(NULL, 1) == NULL);
}

CTEST_SUITE("resv_view",
    {"the_list_orders_by_arrival_then_table_then_id", t_the_list_orders_by_arrival_then_table_then_id},
    {"the_list_counts_all_but_writes_only_cap", t_the_list_counts_all_but_writes_only_cap},
    {"a_waiting_cancel_leaves_the_list_unless_cancelled_are_asked_for",
     t_a_waiting_cancel_leaves_the_list_unless_cancelled_are_asked_for},
    {"a_waiting_booking_is_listed_and_a_failed_one_is_not_booked",
     t_a_waiting_booking_is_listed_and_a_failed_one_is_not_booked},
    {"a_waiting_move_frees_the_old_table", t_a_waiting_move_frees_the_old_table},
    {"marks_follow_the_newest_change", t_marks_follow_the_newest_change},
    {"effective_text_comes_from_the_newest_covering_change", t_effective_text_comes_from_the_newest_covering_change},
    {"history_lists_every_change_oldest_first", t_history_lists_every_change_oldest_first},
    {"counts_report_waiting_failed_and_bookings", t_counts_report_waiting_failed_and_bookings},
    {"record_ids_walk_the_mirror_in_byte_order", t_record_ids_walk_the_mirror_in_byte_order},
    {"selectors_take_null_arguments", t_selectors_take_null_arguments})
