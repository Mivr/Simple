#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static const bench_texts called = {{NULL, NULL, NULL, NULL, "Guest called"}};

static bool open_night(void) {
    if (!resv_bench_open()) return false;
    return bench_seed_row(1, 1, "booth-1") == 1 && bench_seed_row(2, 1, "booth-2") == 1;
}

static uint8_t refusal(uint16_t kind, const void *payload, uint32_t length) {
    if (bench_send(kind, payload, length) == 0) return 0;
    return resv_bench_reason(0) == BENCH_NO_OUTPUT ? 0 : resv_bench_reason(0);
}

static uint32_t ask_cancel(unsigned resv, const bench_texts *texts) {
    resv_request request = bench_cancel(resv);
    return bench_ask(&request, texts);
}

static void t_request_text_refuses_texts_the_change_does_not_take(ctest_t *test) {
    static resv_outbound out;
    resv_request request = bench_cancel(1);
    bench_texts texts = {{"Mira Example", NULL, NULL, NULL, "Guest called"}};
    CHECK(test, open_night());
    request.change = 1;
    bench_event_id(request.event, 1);
    CHECK_EQ_I64(test, bench_fold_requested(&request, &texts, true), EVTEST_OK);
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 1);
    CHECK(test, resv_outbound_of(resv_bench_book(), 1, &out));
    CHECK(test, bench_str_is(out.text[RESERVATIONS_FIELD_REASON - 1], "Guest called"));
    CHECK_EQ_U64(test, out.text[RESERVATIONS_FIELD_NAME - 1].len, 0);
}

static void check_a_cancel_applied(ctest_t *test) {
    reservations_outcome applied = bench_outcome(0);
    CHECK_EQ_U64(test, applied.kind, RESERVATIONS_KIND_CANCEL);
    CHECK_EQ_U64(test, applied.fields, RESERVATIONS_CHANGE_STATUS);
    CHECK_EQ_U64(test, applied.texts, RESERVATIONS_TEXT_BIT_REASON);
    CHECK_EQ_U64(test, applied.applies, 1);
}

static uint64_t rejected_command(void) {
    reservations_rejected rejected = resv_bench_rejected(0);
    return rejected.command;
}

static void t_apply_checks_in_order_and_is_idempotent(ctest_t *test) {
    reservations_outcome outcome = resv_bench_result(1, NULL);
    CHECK(test, open_night());
    CHECK_EQ_U64(test, ask_cancel(1, NULL), 1);
    outcome.kind = RESERVATIONS_KIND_CANCEL;
    CHECK_EQ_U64(test, refusal(RESERVATIONS_APPLY, &outcome, sizeof outcome), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, rejected_command(), RESERVATIONS_COMMAND_APPLY);
    CHECK_EQ_U64(test, bench_apply(5), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_READY);
    CHECK_EQ_U64(test, bench_fail(1, "texts incomplete"), 1);
    CHECK_EQ_U64(test, ask_cancel(1, &called), 2);
    CHECK_EQ_U64(test, bench_apply(2), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_APPLIED);
    check_a_cancel_applied(test);
    CHECK_EQ_U64(test, bench_apply(2), 0);
    CHECK_EQ_U64(test, bench_mirror(1)->core.status, RESERVATIONS_STATUS_CANCELLED);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_REASON), "Guest called"));
}

static void t_apply_of_a_failed_change_is_not_waiting(ctest_t *test) {
    CHECK(test, open_night());
    CHECK_EQ_U64(test, ask_cancel(1, &called), 1);
    CHECK_EQ_U64(test, bench_fail(1, "website: no such row"), 1);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_WAITING);
    CHECK_EQ_U64(test, bench_fail(1, "website: no such row"), 0);
}

static void t_fail_checks_in_order(ctest_t *test) {
    reservations_outcome outcome = resv_bench_result(1, "website: table taken");
    CHECK(test, open_night());
    CHECK_EQ_U64(test, ask_cancel(1, &called), 1);
    outcome.applies = 1;
    CHECK_EQ_U64(test, refusal(RESERVATIONS_FAIL, &outcome, sizeof outcome), RESERVATIONS_REJECT_BAD_FIELD);
    outcome = resv_bench_result(1, "website: table taken");
    outcome.resv[3] = 1;
    CHECK_EQ_U64(test, refusal(RESERVATIONS_FAIL, &outcome, sizeof outcome), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, bench_fail(1, ""), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, bench_fail(1, "\xff"), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_BAD_TEXT);
    outcome = resv_bench_result(1, "website");
    outcome.reason[20] = 'x';
    CHECK_EQ_U64(test, refusal(RESERVATIONS_FAIL, &outcome, sizeof outcome), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, bench_fail(4, "website: no such row"), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, resv_bench_rejected(0).change, 4);
    CHECK_EQ_U64(test, bench_fail(1, "website: no such row"), 1);
    CHECK_EQ_U64(test, bench_outcome(0).applies, 0);
    CHECK_EQ_STR(test, bench_outcome(0).reason, "website: no such row");
}

static void t_fail_of_an_applied_change_is_not_waiting(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    CHECK(test, open_night());
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    CHECK_EQ_U64(test, bench_fail(1, "website: no such row"), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_NOT_WAITING);
    CHECK_EQ_U64(test, resv_bench_rejected(0).command, RESERVATIONS_COMMAND_FAIL);
    CHECK_EQ_U64(test, bench_mirror(1)->core.party, 5);
}

static void t_the_tick_fails_incomplete_changes_two_at_a_time(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, open_night());
    for (unsigned resv = 3; resv <= 7; resv++) (void)bench_seed_row(resv, 1, "booth-9");
    for (unsigned resv = 3; resv <= 7; resv++) CHECK_EQ_U64(test, ask_cancel(resv, resv == 4 ? &called : NULL), resv - 2);
    CHECK_EQ_U64(test, resv_bench_tick(), 2);
    CHECK_EQ_U64(test, bench_outcome(1).change, 3);
    CHECK_EQ_STR(test, bench_outcome(1).reason, "texts incomplete");
    CHECK(test, evtest_output(&resv_bench_kit()->bench, 1, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, bench_time_us(BENCH_NOW));
    CHECK_EQ_U64(test, resv_bench_tick(), 2);
    CHECK_EQ_U64(test, bench_outcome(1).change, 5);
    CHECK_EQ_U64(test, resv_bench_tick(), 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 2)->state, RESV_ENTRY_WAITING);
}

static void t_the_tick_ignores_other_inputs(ctest_t *test) {
    reservations_removal drop;
    CHECK(test, open_night());
    CHECK_EQ_U64(test, ask_cancel(1, NULL), 1);
    bench_id(drop.reservation, 9);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_DROP, &drop, sizeof drop), 0);
    CHECK_EQ_U64(test, resv_entry_of(resv_bench_book(), 1)->state, RESV_ENTRY_WAITING);
    CHECK_EQ_U64(test, resv_bench_tick(), 1);
}

static void t_the_queue_yields_the_oldest_ready_change_first(ctest_t *test) {
    static resv_outbound out;
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 5);
    CHECK(test, open_night());
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 2);
    CHECK_EQ_U64(test, ask_cancel(2, NULL), 3);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, out.request.change, 1);
    CHECK(test, !resv_outbound_of(resv_bench_book(), 3, &out));
    CHECK_EQ_U64(test, bench_fail(1, "website: table taken"), 1);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, out.request.change, 2);
    CHECK_EQ_U64(test, bench_fail(3, "texts incomplete"), 1);
    CHECK_EQ_U64(test, ask_cancel(2, &called), 4);
    CHECK(test, resv_outbound_of(resv_bench_book(), 4, &out));
    CHECK_EQ_U64(test, out.request.kind, RESERVATIONS_KIND_CANCEL);
    CHECK(test, bench_str_is(out.text[RESERVATIONS_FIELD_REASON - 1], "Guest called"));
    CHECK_EQ_U64(test, out.text[RESERVATIONS_FIELD_NAME - 1].len, 0);
    CHECK(test, !resv_next_outbound(NULL, &out));
    CHECK(test, !resv_outbound_of(resv_bench_book(), 4, NULL));
}

static void t_a_booking_hands_out_its_guest_texts(ctest_t *test) {
    static resv_outbound out;
    uint8_t bits = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE;
    resv_request request = resv_bench_book_request(1, "terrace-3", 2, bits);
    bench_texts guest = {{"Ben Sample", "+000 000 0303", NULL, NULL, NULL}};
    CHECK(test, open_night());
    CHECK_EQ_U64(test, bench_ask(&request, &guest), 1);
    CHECK(test, resv_next_outbound(resv_bench_book(), &out));
    CHECK_EQ_U64(test, out.request.kind, RESERVATIONS_KIND_BOOK);
    CHECK_EQ_U64(test, out.request.party, 2);
    CHECK(test, bench_str_is(out.text[RESERVATIONS_FIELD_NAME - 1], "Ben Sample"));
    CHECK(test, bench_str_is(out.text[RESERVATIONS_FIELD_PHONE - 1], "+000 000 0303"));
    CHECK(test, bench_str_is(resv_view_text(resv_bench_book(), out.request.resv, RESERVATIONS_FIELD_PHONE), "+000 000 0303"));
}

CTEST_SUITE("resv_lifecycle",
            {"request_text_refuses_texts_the_change_does_not_take",
             t_request_text_refuses_texts_the_change_does_not_take},
            {"apply_checks_in_order_and_is_idempotent", t_apply_checks_in_order_and_is_idempotent},
            {"apply_of_a_failed_change_is_not_waiting", t_apply_of_a_failed_change_is_not_waiting},
            {"fail_checks_in_order", t_fail_checks_in_order},
            {"fail_of_an_applied_change_is_not_waiting", t_fail_of_an_applied_change_is_not_waiting},
            {"the_tick_fails_incomplete_changes_two_at_a_time", t_the_tick_fails_incomplete_changes_two_at_a_time},
            {"the_tick_ignores_other_inputs", t_the_tick_ignores_other_inputs},
            {"the_queue_yields_the_oldest_ready_change_first", t_the_queue_yields_the_oldest_ready_change_first},
            {"a_booking_hands_out_its_guest_texts", t_a_booking_hands_out_its_guest_texts})
