#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_outbound out;

static uint32_t ask_cancel(unsigned resv) {
    resv_request request = bench_cancel(resv);
    bench_texts why = {{NULL, NULL, NULL, NULL, "Guest called to cancel"}};
    return bench_ask(&request, &why);
}

static reservations_core pulled(unsigned resv, uint8_t party, int64_t updated_utc) {
    reservations_core core = resv_bench_core(resv, 1, "booth-1", party);
    core.updated_utc = updated_utc;
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE | RESERVATIONS_TEXT_BIT_EMAIL;
    return core;
}

static void t_a_pull_while_a_change_waits_keeps_the_change_on_top(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 6);
    reservations_core outside = pulled(1, 5, BENCH_NOW);
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 0);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 6);
    CHECK_EQ_U64(test, resv_bench_put(&outside, NULL), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_SET);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 5);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 6);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(test, resv_bench_view(1)->waiting_fields, RESERVATIONS_CHANGE_PARTY);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, 0);
    outside.arrival_min = 1320;
    outside.updated_utc = BENCH_NOW + 60;
    CHECK_EQ_U64(test, resv_bench_put(&outside, NULL), 2);
    CHECK_EQ_U64(test, resv_bench_kind(1), RESERVATIONS_CHANGED_OUTSIDE);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, RESERVATIONS_CHANGE_ARRIVAL);
    CHECK_EQ_I64(test, resv_bench_view(1)->outside_utc, BENCH_NOW + 60);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.arrival_min, 1320);
}

static void t_two_changes_of_one_reservation_apply_in_order(ctest_t *test) {
    resv_request first = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    resv_request second = bench_update(1, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_TABLE, "booth-2", 6);
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&first, NULL), 1);
    CHECK_EQ_U64(test, bench_ask(&second, NULL), 2);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 6);
    CHECK(test, memcmp(resv_bench_view(1)->core.table, "booth-2", 8) == 0);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, out.request.change, 1);
    CHECK(test, !resv_outbound_of(resv_bench_book(), 2, &out));
    CHECK_EQ_U64(test, bench_apply(2), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_READY);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 5);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, out.request.change, 2);
    CHECK_EQ_U64(test, bench_apply(2), 1);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 6);
    CHECK(test, memcmp(bench_mirror(1)->core.table, "booth-2", 8) == 0);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK(test, !resv_next_outbound(resv_bench_book(), &out));
}

static void t_a_failed_change_then_a_new_one_settles_in_sync(ctest_t *test) {
    resv_request first = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    resv_request second = bench_update(1, RESERVATIONS_CHANGE_ARRIVAL, NULL, 0);
    const resv_entry *history[4];
    uint8_t identity[16];
    second.arrival_min = 1350;
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&first, NULL), 1);
    CHECK_EQ_U64(test, bench_fail(1, "website: table taken"), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 4);
    CHECK_EQ_U64(test, bench_ask(&second, NULL), 2);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_WAITING);
    CHECK_EQ_U64(test, bench_apply(2), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.arrival_min, 1350);
    bench_id(identity, 1);
    CHECK_EQ_U64(test, resv_history(resv_bench_book(), identity, history, 4), 2);
    CHECK_EQ_U64(test, history[0]->state, RESV_ENTRY_FAILED);
    CHECK_EQ_STR(test, history[0]->reason, "website: table taken");
    CHECK_EQ_U64(test, history[1]->state, RESV_ENTRY_APPLIED);
}

static void t_a_booking_born_here_is_applied_then_pulled_under_its_id(ctest_t *test) {
    uint8_t bits = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_EMAIL;
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, bits);
    bench_texts guest = {{"Ben Sample", NULL, "ben@example.com", NULL, NULL}};
    bench_texts outside = {{"Ben Sample (phone)", NULL, "ben@example.com", NULL, NULL}};
    uint8_t listed[2][16];
    reservations_core row = resv_bench_core(BENCH_BOOKING_BASE + 1, 1, "terrace-3", 2);
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_ask(&request, &guest), 1);
    CHECK_EQ_U64(test, resv_bench_view(BENCH_BOOKING_BASE + 1)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), NULL, listed, 2), 0);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, bench_outcome(0).applies, 1);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 1);
    CHECK_EQ_U64(test, resv_record_ids(resv_bench_book(), NULL, listed, 2), 1);
    CHECK(test, memcmp(listed[0], resv_bench_view(BENCH_BOOKING_BASE + 1)->core.reservation, 16) == 0);
    CHECK(test, bench_str_is(bench_text(BENCH_BOOKING_BASE + 1, RESERVATIONS_FIELD_NAME), "Ben Sample"));
    row.created_utc = BENCH_NOW;
    row.updated_utc = BENCH_NOW + 30;
    CHECK_EQ_U64(test, bench_put_row(&row, &outside), 1);
    CHECK_EQ_U64(test, resv_bench_view(BENCH_BOOKING_BASE + 1)->outside_fields, 0);
    CHECK_EQ_U64(test, resv_bench_view(BENCH_BOOKING_BASE + 1)->mark, RESV_IN_SYNC);
    CHECK(test, bench_str_is(bench_text(BENCH_BOOKING_BASE + 1, RESERVATIONS_FIELD_NAME), "Ben Sample (phone)"));
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 1);
}

static void t_an_edit_made_outside_with_no_waiting_change_is_recorded(ctest_t *test) {
    reservations_core outside = pulled(1, 5, BENCH_NOW);
    bench_texts texts = {{"Mira Example", "+000 000 0101", "mira@example.com", "Birthday, bring a cake.", NULL}};
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_put_row(&outside, &texts), 2);
    CHECK_EQ_U64(test, resv_bench_kind(1), RESERVATIONS_CHANGED_OUTSIDE);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_NOTES);
    CHECK_EQ_I64(test, resv_bench_view(1)->outside_utc, BENCH_NOW);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 5);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_IN_SYNC);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), "Birthday, bring a cake."));
    CHECK_EQ_U64(test, bench_put_row(&outside, &texts), 0);
}

static void t_a_reservation_removed_outside_keeps_its_waiting_change(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    reservations_removal gone;
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    bench_id(gone.reservation, 1);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_DROP, &gone, sizeof gone), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_REMOVED);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.status, 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, bench_outcome(0).applies, 0);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 0);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
}

static void t_a_change_whose_texts_never_arrive_is_failed_by_the_tick(ctest_t *test) {
    static resv_request request;
    request = bench_cancel(1);
    CHECK(test, resv_bench_open());
    for (unsigned resv = 1; resv <= 4; resv++) (void)bench_seed_row(resv, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    bench_id(request.resv, 2);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 2);
    bench_id(request.resv, 3);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 3);
    CHECK_EQ_U64(test, ask_cancel(4), 4);
    CHECK_EQ_U64(test, resv_bench_tick(), 2);
    CHECK_EQ_U64(test, bench_outcome(0).change, 1);
    CHECK_EQ_U64(test, bench_outcome(1).change, 2);
    CHECK_EQ_STR(test, bench_outcome(1).reason, "texts incomplete");
    CHECK_EQ_U64(test, resv_bench_tick(), 1);
    CHECK_EQ_U64(test, bench_outcome(0).change, 3);
    CHECK_EQ_U64(test, resv_bench_tick(), 0);
    CHECK_EQ_U64(test, resv_bench_view(1)->mark, RESV_MARK_FAILED);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.status, RESERVATIONS_STATUS_ACTIVE);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 4)->state, RESV_ENTRY_WAITING);
}

static bool taken(unsigned self, unsigned event, const char *table) {
    uint8_t identity[16] = {0};
    uint8_t event_identity[16];
    char padded[16];
    if (self != 0) bench_id(identity, self);
    bench_event_id(event_identity, event);
    resv_bench_table(padded, table);
    return resv_table_taken(resv_bench_book(), identity, event_identity, padded);
}

static void t_the_table_taken_rule_reads_the_effective_view(ctest_t *test) {
    resv_request move = bench_update(2, RESERVATIONS_CHANGE_TABLE, "booth-1", 0);
    resv_request booking = resv_bench_book_request(1, "booth-2", 3, RESERVATIONS_TEXT_BIT_NAME);
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    (void)bench_seed_row(2, 1, "booth-2");
    CHECK(test, taken(2, 1, "booth-1"));
    CHECK_EQ_U64(test, ask_cancel(1), 1);
    CHECK(test, !taken(2, 1, "booth-1"));
    CHECK_EQ_U64(test, bench_ask(&move, NULL), 2);
    CHECK(test, !taken(0, 1, "booth-2"));
    CHECK_EQ_U64(test, bench_ask(&booking, NULL), 3);
    CHECK(test, taken(0, 1, "booth-1"));
    CHECK(test, !taken(0, 2, "booth-1"));
    CHECK(test, taken(1, 1, "booth-1"));
    CHECK(test, taken(2, 1, "booth-2"));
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
