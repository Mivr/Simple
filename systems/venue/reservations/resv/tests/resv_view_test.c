#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_view_row rows[8];

static void seed(unsigned resv, const char *table, uint16_t arrival) {
    reservations_core core = resv_bench_core(resv, 1, table, 4);
    core.arrival_min = arrival;
    (void)resv_bench_put(&core, NULL);
}

static size_t list(unsigned event, bool with_cancelled) {
    resv_filter filter = {.with_cancelled = with_cancelled};
    memset(rows, 0, sizeof rows);
    bench_event_id(filter.event, event);
    return resv_list_event(resv_bench_book(), &filter, rows, 8);
}

static unsigned number_of(const resv_view_row *row) {
    return ((unsigned)row->core.reservation[14] << 8) | row->core.reservation[15];
}

static uint32_t ask_cancel(unsigned resv) {
    resv_request request = bench_cancel(resv);
    return bench_ask(&request, NULL);
}

static void t_the_list_orders_by_arrival_then_table_then_id(ctest_t *test) {
    CHECK(test, resv_bench_open());
    seed(1, "booth-2", 1320);
    seed(2, "booth-1", 1320);
    seed(3, "booth-9", 1260);
    seed(4, "booth-1", 1320);
    CHECK_EQ_U64(test, list(1, false), 4);
    CHECK_EQ_U64(test, number_of(&rows[0]), 3);
    CHECK_EQ_U64(test, number_of(&rows[1]), 2);
    CHECK_EQ_U64(test, number_of(&rows[2]), 4);
    CHECK_EQ_U64(test, number_of(&rows[3]), 1);
    CHECK_EQ_U64(test, list(2, false), 0);
}

static void t_the_list_counts_all_but_writes_only_cap(ctest_t *test) {
    resv_filter filter = {.with_cancelled = false};
    CHECK(test, resv_bench_open());
    for (unsigned resv = 1; resv <= 12; resv++) seed(resv, "booth-1", (uint16_t)(1400 - resv));
    bench_event_id(filter.event, 1);
    CHECK_EQ_U64(test, resv_list_event(resv_bench_book(), &filter, rows, 3), 12);
    CHECK_EQ_U64(test, number_of(&rows[0]), 12);
    CHECK_EQ_U64(test, number_of(&rows[2]), 10);
    CHECK_EQ_U64(test, resv_list_event(resv_bench_book(), &filter, NULL, 0), 12);
    CHECK_EQ_U64(test, resv_list_event(NULL, &filter, rows, 3), 0);
    CHECK_EQ_U64(test, resv_list_event(resv_bench_book(), NULL, rows, 3), 0);
}

static void t_a_waiting_cancel_leaves_the_list_unless_cancelled_are_asked_for(ctest_t *test) {
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(test, ask_cancel(1), 1);
    CHECK_EQ_U64(test, list(1, false), 1);
    CHECK_EQ_U64(test, number_of(&rows[0]), 2);
    CHECK_EQ_U64(test, list(1, true), 2);
    CHECK_EQ_U64(test, rows[0].core.status, RESERVATIONS_STATUS_CANCELLED);
    CHECK_EQ_I64(test, rows[0].cancelled_utc, BENCH_NOW);
    CHECK_EQ_U64(test, rows[0].core.texts & RESERVATIONS_TEXT_BIT_REASON, RESERVATIONS_TEXT_BIT_REASON);
}

static void t_a_waiting_booking_is_listed_and_a_failed_one_is_not_booked(ctest_t *test) {
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, RESERVATIONS_TEXT_BIT_NAME);
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, list(1, false), 1);
    CHECK_EQ_U64(test, rows[0].core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, rows[0].mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(test, rows[0].waiting_fields, RESERVATIONS_CHANGE_FIELDS_ALL);
    CHECK_EQ_I64(test, rows[0].core.created_utc, BENCH_NOW);
    CHECK_EQ_U64(test, bench_fail(1, "website: guest already booked"), 1);
    CHECK_EQ_U64(test, list(1, false), 1);
    CHECK_EQ_U64(test, rows[0].core.status, RESV_NOT_BOOKED);
    CHECK_EQ_U64(test, rows[0].mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, rows[0].last_change, 1);
}

static void t_a_waiting_move_frees_the_old_table(ctest_t *test) {
    resv_request move = bench_update(1, RESERVATIONS_CHANGE_TABLE, "booth-5", 0);
    uint8_t nobody[16] = {0};
    uint8_t event[16];
    char table[16];
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    bench_event_id(event, 1);
    resv_bench_table(table, "booth-1");
    CHECK(test, resv_table_taken(resv_bench_book(), nobody, event, table));
    CHECK_EQ_U64(test, bench_ask(&move, NULL), 1);
    CHECK(test, memcmp(resv_bench_view(1)->core.table, "booth-5", 8) == 0);
    CHECK(test, !resv_table_taken(resv_bench_book(), nobody, event, table));
    resv_bench_table(table, "booth-5");
    CHECK(test, resv_table_taken(resv_bench_book(), nobody, event, table));
    CHECK(test, !resv_table_taken(resv_bench_book(), resv_bench_view(1)->core.reservation, event, table));
    CHECK(test, !resv_table_taken(NULL, nobody, event, table));
}

static void t_marks_follow_the_newest_change(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 2);
    CHECK_EQ_U64(test, bench_fail(2, "website: busy"), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, resv_bench_view(1)->last_change, 2);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 3);
    CHECK_EQ_U64(test, bench_apply(3), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
}

static void t_effective_text_comes_from_the_newest_covering_change(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_NOTES, NULL, 0);
    bench_texts first = {{NULL, NULL, NULL, "Window seat", NULL}};
    bench_texts second = {{NULL, NULL, NULL, "Near the stage", NULL}};
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts mirror = {{"Mira Example", NULL, NULL, "Quiet table", NULL}};
    CHECK(test, resv_bench_open());
    (void)bench_put_row(&core, &mirror);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Quiet table"));
    request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    CHECK_EQ_U64(test, bench_ask(&request, &first), 1);
    CHECK_EQ_U64(test, bench_ask(&request, &second), 2);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Near the stage"));
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NAME), "Mira Example"));
    request.texts = 0;
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 3);
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_NOTES).len, 0);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.texts & RESERVATIONS_TEXT_BIT_NOTES, 0);
    CHECK_EQ_U64(test, bench_text(1, 0).len, 0);
    CHECK_EQ_U64(test, bench_text(1, 6).len, 0);
    CHECK_EQ_U64(test, bench_text(2, RESERVATIONS_FIELD_NAME).len, 0);
}

static void t_history_lists_every_change_oldest_first(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    const resv_entry *out[2];
    uint8_t identity[16];
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, ask_cancel(2), 2);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 3);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 4);
    bench_id(identity, 1);
    CHECK_EQ_U64(test, resv_history(resv_bench_book(), identity, out, 2), 3);
    CHECK_EQ_U64(test, out[0]->request.change, 1);
    CHECK_EQ_U64(test, out[1]->request.change, 3);
    CHECK_EQ_U64(test, resv_history(resv_bench_book(), identity, NULL, 0), 3);
    CHECK_EQ_U64(test, resv_history(NULL, identity, out, 2), 0);
    CHECK(test, resv_entry_of(resv_bench_book(), 0) == NULL);
    CHECK(test, resv_entry_of(resv_bench_book(), 9) == NULL);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 2)->request.kind, RESERVATIONS_KIND_CANCEL);
}

static void t_counts_report_waiting_failed_and_bookings(ctest_t *test) {
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, RESERVATIONS_TEXT_BIT_NAME);
    resv_tally tally;
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, ask_cancel(1), 2);
    CHECK_EQ_U64(test, ask_cancel(2), 3);
    CHECK_EQ_U64(test, bench_fail(3, "website: busy"), 1);
    resv_counts(resv_bench_book(), &tally);
    CHECK_EQ_U64(test, tally.records, 2);
    CHECK_EQ_U64(test, tally.waiting, 2);
    CHECK_EQ_U64(test, tally.failed, 1);
    CHECK_EQ_U64(test, tally.bookings_waiting, 1);
    resv_counts(NULL, &tally);
    CHECK_EQ_U64(test, tally.records + tally.waiting + tally.failed + tally.bookings_waiting, 0);
    resv_counts(resv_bench_book(), NULL);
}

static void t_record_ids_walk_the_mirror_in_byte_order(ctest_t *test) {
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, RESERVATIONS_TEXT_BIT_NAME);
    uint8_t out[2][16];
    uint8_t after[16];
    CHECK(test, resv_bench_open());
    seed(300, "booth-1", 1320);
    seed(2, "booth-2", 1320);
    seed(40, "booth-3", 1320);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), NULL, out, 2), 2);
    bench_id(after, 2);
    CHECK(test, memcmp(out[0], after, 16) == 0);
    bench_id(after, 40);
    CHECK(test, memcmp(out[1], after, 16) == 0);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), after, out, 2), 1);
    bench_id(after, 300);
    CHECK(test, memcmp(out[0], after, 16) == 0);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), after, out, 2), 0);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), NULL, out, 0), 0);
    CHECK_EQ_U64(test, resv_record_ids(NULL, NULL, out, 2), 0);
}

static void t_selectors_take_null_arguments(ctest_t *test) {
    resv_view_row row;
    uint8_t identity[16];
    CHECK(test, resv_bench_open());
    seed(1, "booth-1", 1320);
    bench_id(identity, 1);
    CHECK(test, !resv_view(NULL, identity, &row));
    CHECK(test, !resv_view(resv_bench_book(), NULL, &row));
    CHECK(test, !resv_view(resv_bench_book(), identity, NULL));
    CHECK(test, resv_view(resv_bench_book(), identity, &row));
    CHECK_EQ_U64(test, resv_view_text(NULL, identity, 1).len, 0);
    CHECK_EQ_U64(test, resv_view_text(resv_bench_book(), NULL, 1).len, 0);
    CHECK(test, resv_entry_of(NULL, 1) == NULL);
    CHECK(test, resv_forgettable(NULL) == NULL);
    CHECK(test, !resv_booking_room(NULL));
    CHECK_EQ_U64(test, resv_first_misfit(NULL, 0, NULL), 0);
}

static void t_text_missing_shows_incomplete(ctest_t *test) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts texts = {{"Mira Example", NULL, NULL, NULL, NULL}};
    CHECK(test, resv_bench_open());
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES;
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->missing, RESERVATIONS_TEXT_BIT_NOTES);
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_NOTES).len, 0);
    CHECK_EQ_U64(test, list(1, false), 1);
    CHECK_EQ_U64(test, rows[0].missing, RESERVATIONS_TEXT_BIT_NOTES);
    CHECK_EQ_U64(test, ask_cancel(1), 1);
    CHECK(test, resv_entry_of(resv_bench_book(), 1) != NULL);
    CHECK_EQ_U64(test, resv_bench_view(1)->missing, RESERVATIONS_TEXT_BIT_NOTES | RESERVATIONS_TEXT_BIT_REASON);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_READY);
    CHECK_EQ_U64(test, resv_bench_tick(), 1);
    CHECK_EQ_STR(test, bench_outcome(0).reason, "texts incomplete");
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
            {"effective_text_comes_from_the_newest_covering_change",
             t_effective_text_comes_from_the_newest_covering_change},
            {"history_lists_every_change_oldest_first", t_history_lists_every_change_oldest_first},
            {"counts_report_waiting_failed_and_bookings", t_counts_report_waiting_failed_and_bookings},
            {"record_ids_walk_the_mirror_in_byte_order", t_record_ids_walk_the_mirror_in_byte_order},
            {"selectors_take_null_arguments", t_selectors_take_null_arguments},
            {"text_missing_shows_incomplete", t_text_missing_shows_incomplete})
