#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"

static bool kit_refuses(const bank_payreq_request *request, const char *reason, uint8_t expected) {
    return payreq_bench_ask(request, reason, false) == EVTEST_OK && payreq_bench_refused_with(expected);
}

static bool direct_refuses(const bank_payreq_request *request, const char *reason, uint8_t expected) {
    return direct_ask(request, reason) && direct_refused_with(expected);
}

static bool opened(void) {
    evwire_report report;
    return payreq_bench_open() && direct_open(&report) == EVPLAN_OK;
}

static void t_a_valid_request_is_added_with_the_next_id(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today() + 3, bench_iban_bg);
    const money_bank_request *record;
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(2));
    record = money_bank_request_of(bench_bank(), 2);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->requested_by, BENCH_PERSON);
    CHECK_EQ_I64(test, record->amount_cents, BENCH_AMOUNT);
    CHECK_EQ_I64(test, record->due_day, payreq_bench_today() + 3);
    CHECK_EQ_U64(test, record->status, MONEY_BANK_REQUESTED);
    CHECK(test, payreq_bench_is(money_bank_reason(bench_bank(), 2), payreq_bench_reason));
}

static void t_the_answer_echoes_the_request_and_carries_the_reason(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_de);
    bank_answered_requests answered;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, BANK_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered.request, 1);
    CHECK_EQ_I64(test, answered.amount_cents, BENCH_AMOUNT);
    CHECK_EQ_I64(test, answered.due_day, payreq_bench_today());
    CHECK_EQ_MEM(test, answered.iban, answered.iban_len, bench_iban_de, strlen(bench_iban_de));
    CHECK_EQ_U64(test, answered.call.ticket.conn, payreq_bench_call().ticket.conn);
    CHECK_EQ_U64(test, answered.text_bytes, strlen(payreq_bench_reason));
    CHECK(test, payreq_bench_output(BANK_ANSWERED_REQUESTS, 0, &head, &payload));
    CHECK_EQ_MEM(test, payload + sizeof answered, answered.text_bytes, payreq_bench_reason, strlen(payreq_bench_reason));
}

static void t_field_errors_are_bad_field(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    CHECK(test, opened());
    request.call.ticket.person = 0;
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    CHECK(test, direct_refuses(&request, "", BANK_PAYREQ_REJECT_BAD_FIELD));
    request.reason_len = 5;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
    request.reason_len = BANK_REASON_MAX + 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    request.invoice_count = BANK_INVOICES_MAX + 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
    request.invoice_count = 0;
    request.reserved[1] = 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
}

static void t_iban_errors_are_bad_iban(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), "BG93PRQX40017766554433");
    CHECK(test, opened());
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), "BG92PRQX4001776655443");
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), "bg92prqx40017766554433");
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    request.iban[30] = 'X';
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), "BG92PRQX40017");
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request.iban_len = BANK_IBAN_MAX + 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
}

static void t_ibans_of_several_countries_are_accepted(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_de);
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_nl);
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(2));
    request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_longest);
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(3));
}

static void t_amounts_outside_one_cent_to_the_maximum_are_bad_amount(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(0, payreq_bench_today(), bench_iban_bg);
    CHECK(test, opened());
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = -1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = INT32_MIN;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = BANK_REQUEST_MAX_CENTS + 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = 1;
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
    request.amount_cents = BANK_REQUEST_MAX_CENTS;
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(2));
}

static void t_dates_out_of_range_or_before_today_are_bad_date(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today() - 1, bench_iban_bg);
    CHECK(test, opened());
    CHECK(test, kit_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_DATE));
    request.due_day = BANK_DAY_MIN - 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_DATE));
    request.due_day = BANK_DAY_MAX + 1;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_DATE));
    request.due_day = BANK_DAY_MAX;
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, bench_added_as(1));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    static _Alignas(8) unsigned char packed[BENCH_RECORD_BYTES];
    uint32_t bytes = bench_pack_request(&request, payreq_bench_reason, packed);
    CHECK(test, opened());
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_REQUEST, packed, bytes, INT64_MIN));
    CHECK(test, direct_refused_with(BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_REQUEST, packed, bytes, 999999));
    CHECK(test, direct_refused_with(BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK_EQ_I64(test, bench_ask_at(&request, payreq_bench_reason, INT64_MIN), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, bench_ask_at(&request, payreq_bench_reason, bench_us(BENCH_NOW_S + BENCH_DAY_S)), EVTEST_OK);
    CHECK(test, payreq_bench_refused_with(BANK_PAYREQ_REJECT_BAD_DATE));
    CHECK_EQ_I64(test, bench_ask_at(&request, payreq_bench_reason, bench_us(BENCH_NOW_S)), EVTEST_OK);
    CHECK(test, bench_added_as(1));
}

static void t_the_first_failing_check_names_the_reason(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(0, BANK_DAY_MIN - 1, "BG93PRQX40017766554433");
    CHECK(test, opened());
    request.call.ticket.person = 0;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_FIELD));
    request.call.ticket.person = BENCH_PERSON;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_IBAN));
    request = payreq_bench_request(0, BANK_DAY_MIN - 1, bench_iban_bg);
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_AMOUNT));
    request.amount_cents = BENCH_AMOUNT;
    CHECK(test, direct_refuses(&request, payreq_bench_reason, BANK_PAYREQ_REJECT_BAD_DATE));
}

static void t_a_refusal_names_the_request_command_and_adds_nothing(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today() - 1, bench_iban_bg);
    bank_payreq_rejected rejected;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, payreq_bench_open());
    CHECK_EQ_I64(test, payreq_bench_ask(&request, payreq_bench_reason, false), EVTEST_OK);
    CHECK(test, payreq_bench_output(BANK_PAYREQ_REJECTED, 0, &head, &payload));
    memcpy(&rejected, payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.command, BANK_PAYREQ_COMMAND_REQUEST);
    CHECK_EQ_U64(test, rejected.request, 0);
    CHECK_EQ_U64(test, payreq_bench_count(BANK_PAYREQ_ADDED), 0);
    CHECK_EQ_U64(test, money_bank_request_count(bench_bank()), 0);
    CHECK_EQ_U64(test, bench_bank()->n_request_rejected, 1);
}

static void check_a_request_is_broken_without_the_book(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    bank_answered_requests answered;
    CHECK(test, direct_ask(&request, payreq_bench_reason));
    CHECK(test, payreq_direct_sound() && direct_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, BANK_OUTCOME_BROKEN);
    CHECK_EQ_U64(test, answered.refusal, BANK_REFUSAL_NOT_RECORDED);
    CHECK_EQ_U64(test, payreq_direct_count(BANK_PAYREQ_ADDED) + payreq_direct_count(BANK_PAYREQ_REJECTED), 0);
}

static void check_a_cancel_is_broken_without_the_book(ctest_t *test) {
    bank_payreq_cancel cancel = {.call = payreq_bench_call(), .request = 1};
    bank_answered_requests answered;
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, bench_us(BENCH_NOW_S)));
    CHECK(test, payreq_direct_sound() && direct_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, BANK_OUTCOME_BROKEN);
}

static void t_the_handlers_answer_broken_without_the_bank_book(ctest_t *test) {
    CHECK(test, opened());
    payreq_direct_drop_reads(true);
    check_a_request_is_broken_without_the_book(test);
    check_a_cancel_is_broken_without_the_book(test);
    payreq_direct_drop_reads(false);
}

static void t_a_request_whose_call_is_out_of_range_is_dropped(ctest_t *test) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, payreq_bench_today(), bench_iban_bg);
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = 1, .paid_day = payreq_bench_today()};
    bank_payreq_cancel cancel = {.call = payreq_bench_call(), .request = 1};
    CHECK(test, opened());
    request.call.ticket.caller = 0;
    CHECK(test, direct_ask(&request, payreq_bench_reason) && payreq_direct_sound());
    CHECK_EQ_U64(test, payreq_direct_total(), 0);
    paid.call.address.slot = CALL_SLOT_MAX + 1u;
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_MARK_PAID, &paid, sizeof paid, bench_us(BENCH_NOW_S)));
    CHECK_EQ_U64(test, payreq_direct_total(), 0);
    cancel.call.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK(test, payreq_direct_handle(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, bench_us(BENCH_NOW_S)));
    CHECK_EQ_U64(test, payreq_direct_total(), 0);
    request.call = payreq_bench_call();
    request.call.address.system = 0;
    CHECK(test, direct_ask(&request, payreq_bench_reason));
    CHECK_EQ_U64(test, payreq_direct_total(), 0);
}

CTEST_SUITE("payreq_request",
            {"a_valid_request_is_added_with_the_next_id", t_a_valid_request_is_added_with_the_next_id},
            {"the_answer_echoes_the_request_and_carries_the_reason",
             t_the_answer_echoes_the_request_and_carries_the_reason},
            {"field_errors_are_bad_field", t_field_errors_are_bad_field},
            {"iban_errors_are_bad_iban", t_iban_errors_are_bad_iban},
            {"ibans_of_several_countries_are_accepted", t_ibans_of_several_countries_are_accepted},
            {"amounts_outside_one_cent_to_the_maximum_are_bad_amount",
             t_amounts_outside_one_cent_to_the_maximum_are_bad_amount},
            {"dates_out_of_range_or_before_today_are_bad_date", t_dates_out_of_range_or_before_today_are_bad_date},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"the_first_failing_check_names_the_reason", t_the_first_failing_check_names_the_reason},
            {"a_refusal_names_the_request_command_and_adds_nothing",
             t_a_refusal_names_the_request_command_and_adds_nothing},
            {"the_handlers_answer_broken_without_the_bank_book", t_the_handlers_answer_broken_without_the_bank_book},
            {"a_request_whose_call_is_out_of_range_is_dropped", t_a_request_whose_call_is_out_of_range_is_dropped})
