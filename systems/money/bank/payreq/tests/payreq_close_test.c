#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"

static bool opened_with_one(void) {
    evwire_report report;
    if (!payreq_bench_open() || direct_open(&report) != EVPLAN_OK) return false;
    bench_put_request(payreq_direct_bank(), 1, MONEY_BANK_REQUESTED);
    return bench_open_due(payreq_bench_today() + 2) == 1;
}

static bool kit_mark_refused(uint32_t request, int32_t paid_day, uint8_t reason) {
    return payreq_bench_mark(request, paid_day, false) == EVTEST_OK && payreq_bench_refused_with(reason);
}

static bool direct_mark_refused(bank_payreq_mark_paid paid, int64_t time_us, uint8_t reason) {
    return payreq_direct_handle(BANK_PAYREQ_MARK_PAID, &paid, sizeof paid, time_us) && direct_refused_with(reason);
}

static bool direct_cancel_refused(bank_payreq_cancel cancel, int64_t time_us, uint8_t reason) {
    return payreq_direct_handle(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, time_us) && direct_refused_with(reason);
}

static void t_marking_paid_records_who_and_the_paid_day(ctest_t *test) {
    bank_payreq_payment_marked marked;
    bank_answered_requests answered;
    ev_head head;
    const unsigned char *payload = NULL;
    int32_t paid_day = 0;
    CHECK(test, opened_with_one());
    CHECK_EQ_I64(test, payreq_bench_mark(1, payreq_bench_today() - 3, false), EVTEST_OK);
    CHECK(test, payreq_bench_output(BANK_PAYREQ_PAYMENT_MARKED, 0, &head, &payload));
    memcpy(&marked, payload, sizeof marked);
    CHECK_EQ_U64(test, marked.request, 1);
    CHECK_EQ_U64(test, marked.marked_by, BENCH_PERSON);
    CHECK_EQ_I64(test, marked.paid_day, payreq_bench_today() - 3);
    CHECK_EQ_U64(test, marked.paid_by, BANK_PAID_BY_PERSON);
    CHECK(test, payreq_bench_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, BANK_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered.paid_day, payreq_bench_today() - 3);
    CHECK_EQ_U64(test, money_bank_request_state(bench_bank(), 1, &paid_day), MONEY_BANK_PAID);
    CHECK_EQ_I64(test, paid_day, payreq_bench_today() - 3);
}

static void t_paid_again_or_cancelled_after_paid_is_not_requested(ctest_t *test) {
    CHECK(test, opened_with_one());
    CHECK_EQ_I64(test, payreq_bench_mark(1, payreq_bench_today(), false), EVTEST_OK);
    CHECK(test, kit_mark_refused(1, payreq_bench_today(), BANK_PAYREQ_REJECT_NOT_REQUESTED));
    CHECK_EQ_I64(test, payreq_bench_cancel(1, false), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_NOT_REQUESTED));
}

static void t_cancelling_closes_the_request_once(ctest_t *test) {
    bank_payreq_cancel_recorded cancelled;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, opened_with_one());
    CHECK_EQ_I64(test, payreq_bench_cancel(1, false), EVTEST_OK);
    CHECK(test, payreq_bench_output(BANK_PAYREQ_CANCEL_RECORDED, 0, &head, &payload));
    memcpy(&cancelled, payload, sizeof cancelled);
    CHECK_EQ_U64(test, cancelled.request, 1);
    CHECK_EQ_U64(test, cancelled.cancelled_by, BENCH_PERSON);
    CHECK_EQ_U64(test, money_bank_request_state(bench_bank(), 1, NULL), MONEY_BANK_CANCELLED);
    CHECK_EQ_I64(test, payreq_bench_cancel(1, false), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_NOT_REQUESTED));
    CHECK(test, kit_mark_refused(1, payreq_bench_today(), BANK_PAYREQ_REJECT_NOT_REQUESTED));
}

static void t_mark_field_errors_are_bad_field(ctest_t *test) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = 1, .paid_day = payreq_bench_today()};
    CHECK(test, opened_with_one());
    paid.call.ticket.person = 0;
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_BAD_FIELD));
    paid.request = 9;
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_BAD_FIELD));
}

static void t_mark_for_no_such_request_is_unknown(ctest_t *test) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = 0, .paid_day = payreq_bench_today()};
    CHECK(test, opened_with_one());
    CHECK(test, kit_mark_refused(2, payreq_bench_today(), BANK_PAYREQ_REJECT_UNKNOWN));
    CHECK(test, kit_mark_refused(BANK_REQUESTS_MAX, payreq_bench_today(), BANK_PAYREQ_REJECT_UNKNOWN));
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_UNKNOWN));
    paid.request = UINT32_MAX;
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_UNKNOWN));
}

static void t_mark_dates_out_of_range_or_after_today_are_bad_date(ctest_t *test) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = 1, .paid_day = BANK_DAY_MIN - 1};
    CHECK(test, opened_with_one());
    CHECK(test, kit_mark_refused(1, payreq_bench_today() + 1, BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_BAD_DATE));
    paid.paid_day = BANK_DAY_MAX + 1;
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_BAD_DATE));
    paid.paid_day = payreq_bench_today();
    CHECK(test, direct_mark_refused(paid, INT64_MIN, BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK_EQ_I64(test, payreq_bench_mark(1, BANK_DAY_MIN, false), EVTEST_OK);
    CHECK_EQ_U64(test, money_bank_request_state(bench_bank(), 1, NULL), MONEY_BANK_PAID);
}

static void t_cancel_errors_follow_the_check_order(ctest_t *test) {
    bank_payreq_cancel cancel = {.call = payreq_bench_call(), .request = 9, .reserved = 1};
    CHECK(test, opened_with_one());
    CHECK(test, direct_cancel_refused(cancel, INT64_MIN, BANK_PAYREQ_REJECT_BAD_FIELD));
    cancel.reserved = 0;
    cancel.call.ticket.person = 0;
    CHECK(test, direct_cancel_refused(cancel, INT64_MIN, BANK_PAYREQ_REJECT_BAD_FIELD));
    cancel.call.ticket.person = BENCH_PERSON;
    CHECK(test, direct_cancel_refused(cancel, INT64_MIN, BANK_PAYREQ_REJECT_UNKNOWN));
    cancel.request = 1;
    payreq_direct_bank()->request[0].status = MONEY_BANK_PAID;
    CHECK(test, direct_cancel_refused(cancel, INT64_MIN, BANK_PAYREQ_REJECT_NOT_REQUESTED));
    payreq_direct_bank()->request[0].status = MONEY_BANK_REQUESTED;
    CHECK(test, direct_cancel_refused(cancel, INT64_MIN, BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, bench_us(BENCH_NOW_S)));
    CHECK_EQ_U64(test, payreq_direct_count(BANK_PAYREQ_CANCEL_RECORDED), 1);
}

static void t_a_refused_close_echoes_the_request_and_day(ctest_t *test) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = UINT32_MAX, .paid_day = BANK_DAY_MAX + 1};
    bank_answered_requests answered;
    CHECK(test, opened_with_one());
    CHECK(test, kit_mark_refused(5, payreq_bench_today(), BANK_PAYREQ_REJECT_UNKNOWN));
    CHECK(test, payreq_bench_answered(&answered));
    CHECK_EQ_U64(test, answered.request, 5);
    CHECK_EQ_I64(test, answered.paid_day, payreq_bench_today());
    CHECK(test, direct_mark_refused(paid, bench_us(BENCH_NOW_S), BANK_PAYREQ_REJECT_UNKNOWN));
    CHECK(test, direct_answered(&answered));
    CHECK_EQ_U64(test, answered.request, 0);
    CHECK_EQ_I64(test, answered.paid_day, 0);
}

static void t_a_refused_close_changes_no_request(ctest_t *test) {
    const money_bank_request *record;
    CHECK(test, opened_with_one());
    CHECK(test, kit_mark_refused(1, payreq_bench_today() + 1, BANK_PAYREQ_REJECT_BAD_DATE));
    record = money_bank_request_of(bench_bank(), 1);
    CHECK(test, record != NULL && record->status == MONEY_BANK_REQUESTED);
    CHECK_EQ_U64(test, bench_bank()->n_request_rejected, 1);
}

CTEST_SUITE("payreq_close",
            {"marking_paid_records_who_and_the_paid_day", t_marking_paid_records_who_and_the_paid_day},
            {"paid_again_or_cancelled_after_paid_is_not_requested",
             t_paid_again_or_cancelled_after_paid_is_not_requested},
            {"cancelling_closes_the_request_once", t_cancelling_closes_the_request_once},
            {"mark_field_errors_are_bad_field", t_mark_field_errors_are_bad_field},
            {"mark_for_no_such_request_is_unknown", t_mark_for_no_such_request_is_unknown},
            {"mark_dates_out_of_range_or_after_today_are_bad_date",
             t_mark_dates_out_of_range_or_after_today_are_bad_date},
            {"cancel_errors_follow_the_check_order", t_cancel_errors_follow_the_check_order},
            {"a_refused_close_echoes_the_request_and_day", t_a_refused_close_echoes_the_request_and_day},
            {"a_refused_close_changes_no_request", t_a_refused_close_changes_no_request})
