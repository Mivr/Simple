#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { TILL = 1, CASH = 41000, CARD = 52000 };

static books_fiscal_device_set till(void) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    return bench_device(&spec);
}

static books_fiscal_report_set payments(void) {
    return bench_payments(bench_at_month(TILL, bench_month("2026-11"), BOOKS_REPORT_PRINTED), CASH, CARD);
}

static bool ends_with_the_answer(uint8_t outcome) {
    books_answered answered = fiscal_bench_answered();
    call_request call = fiscal_bench_call();
    if (fiscal_bench_kind(fiscal_bench_outputs() - 1u) != BOOKS_ANSWERED_DEVICES || answered.outcome != outcome) return false;
    return memcmp(&answered.call, &call, sizeof call) == 0;
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    books_fiscal_device_set device = till();
    books_fiscal_report_set report = payments();
    CHECK(test, fiscal_bench_open());
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_ACCEPTED);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_DONE));
    CHECK_EQ_U64(test, bench_device_outcome(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_REFUSED));
    device.device = TILL;
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_NOTHING);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_UNCHANGED));
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_ACCEPTED);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_DONE));
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_NOTHING);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_UNCHANGED));
    report.device = 2;
    CHECK_EQ_U64(test, bench_report_outcome(&report), BOOKS_FISCAL_REJECT_UNKNOWN);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_REFUSED));
}

static void t_the_answer_names_the_device_it_set(ctest_t *test) {
    books_fiscal_device_set device = till();
    books_answered answered;
    CHECK(test, fiscal_bench_open());
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_ACCEPTED);
    answered = fiscal_bench_answered();
    CHECK_EQ_U64(test, answered.device, TILL);
    CHECK_EQ_U64(test, answered.added, 1);
    CHECK_EQ_U64(test, answered.reason, 0);
    device.device = TILL;
    device.to_day = fiscal_bench_day("2026-12-31");
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_ACCEPTED);
    answered = fiscal_bench_answered();
    CHECK_EQ_U64(test, answered.device, TILL);
    CHECK_EQ_U64(test, answered.added, 0);
    CHECK_EQ_U64(test, answered.report, 0);
    CHECK_EQ_I64(test, answered.month_day, 0);
}

static void t_the_answer_names_the_report_key(ctest_t *test) {
    books_fiscal_device_set device = till();
    books_fiscal_report_set report = payments();
    books_answered answered;
    CHECK(test, fiscal_bench_open() && bench_add_device(&device));
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_ACCEPTED);
    answered = fiscal_bench_answered();
    CHECK_EQ_U64(test, answered.device, TILL);
    CHECK_EQ_U64(test, answered.report, BOOKS_REPORT_PAYMENTS);
    CHECK_EQ_U64(test, answered.report_source, BOOKS_REPORT_PRINTED);
    CHECK_EQ_I64(test, answered.month_day, bench_month("2026-11"));
    CHECK_EQ_U64(test, answered.added, 0);
    CHECK_EQ_U64(test, answered.refusal, 0);
}

static void t_an_answer_keeps_only_values_inside_its_ranges(ctest_t *test) {
    books_fiscal_report_set report = payments();
    books_answered answered;
    CHECK(test, fiscal_bench_open_direct());
    report.device = 200;
    report.kind = 9;
    report.source = 7;
    report.month_day = -5;
    CHECK_EQ_U64(test, bench_report_outcome(&report), BOOKS_FISCAL_REJECT_BAD_FIELD);
    answered = fiscal_bench_answered();
    CHECK_EQ_U64(test, answered.device, 0);
    CHECK_EQ_U64(test, answered.report, 0);
    CHECK_EQ_U64(test, answered.report_source, 0);
    CHECK_EQ_I64(test, answered.month_day, 0);
    CHECK_EQ_U64(test, fiscal_bench_rejected().device, 200);
}

static uint32_t outputs_of_a_bad_call(const call_request *call) {
    books_fiscal_device_set device = till();
    books_monthend_set_device request = bench_set_request(&device);
    books_fiscal_report_set report = payments();
    books_monthend_submit_fiscal_report submit = bench_submit_request(&report);
    uint32_t outputs;
    request.call = *call;
    submit.call = *call;
    if (fiscal_bench_send(BOOKS_MONTHEND_SET_DEVICE, &request, sizeof request) != EVTEST_OK) return UINT32_MAX;
    outputs = fiscal_bench_outputs();
    if (fiscal_bench_send(BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &submit, sizeof submit) != EVTEST_OK) return UINT32_MAX;
    return outputs + fiscal_bench_outputs();
}

static void t_a_malformed_call_is_dropped_without_an_answer(ctest_t *test) {
    call_request call = fiscal_bench_call();
    CHECK(test, fiscal_bench_open_direct());
    call.ticket.caller = 0;
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&call), 0);
    call = fiscal_bench_call();
    call.address.slot = 0;
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&call), 0);
    call = fiscal_bench_call();
    call.address.system = 0;
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&call), 0);
    call = fiscal_bench_call();
    call.ticket.reserved = 1;
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&call), 0);
    call = fiscal_bench_call();
    call.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&call), 0);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices + fiscal_bench_book()->n_rejected, 0);
    CHECK_EQ_U64(test, outputs_of_a_bad_call(&(call_request){0}), 0);
}

static void t_a_missing_book_answers_broken(ctest_t *test) {
    books_fiscal_device_set device = till();
    books_fiscal_report_set report = payments();
    CHECK(test, fiscal_bench_open_direct());
    bench_bookless(true);
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_ODD);
    CHECK_EQ_U64(test, fiscal_bench_outputs(), 1);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_BROKEN));
    CHECK_EQ_U64(test, bench_report_outcome(&report), BENCH_ODD);
    CHECK(test, ends_with_the_answer(BOOKS_OUTCOME_BROKEN));
    CHECK_EQ_U64(test, fiscal_bench_answered().device, TILL);
    bench_bookless(false);
    CHECK_EQ_U64(test, bench_device_outcome(&device), BENCH_ACCEPTED);
}

CTEST_SUITE("fiscal_answer",
    {"every_request_ends_with_answered", t_every_request_ends_with_answered},
    {"the_answer_names_the_device_it_set", t_the_answer_names_the_device_it_set},
    {"the_answer_names_the_report_key", t_the_answer_names_the_report_key},
    {"an_answer_keeps_only_values_inside_its_ranges", t_an_answer_keeps_only_values_inside_its_ranges},
    {"a_malformed_call_is_dropped_without_an_answer", t_a_malformed_call_is_dropped_without_an_answer},
    {"a_missing_book_answers_broken", t_a_missing_book_answers_broken})
