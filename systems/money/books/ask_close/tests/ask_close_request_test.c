#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"

static bool reads_as(uint16_t tool, const char *arguments, int32_t month_day, uint8_t month_given) {
    books_answered answered = ask_bench_read_of(month_day, month_given);
    return ask_bench_answers(tool, arguments, &answered, NULL);
}

static bool sends_confirm(const char *arguments, const books_monthend_confirm *request) {
    ask_bench_record record = {.fixed = request, .fixed_bytes = sizeof *request};
    return ask_bench_sends(ASK_CLOSE_CONFIRM, arguments, BOOKS_MONTHEND_CONFIRM, &record);
}

static bool sends_close(const char *arguments, int32_t month_day) {
    books_monthend_close request;
    memset(&request, 0, sizeof request);
    request.month_day = month_day;
    ask_bench_record record = {.fixed = &request, .fixed_bytes = sizeof request};
    return ask_bench_sends(ASK_CLOSE_CLOSE, arguments, BOOKS_MONTHEND_CLOSE, &record);
}

static bool sends_reopen(const char *arguments, int32_t month_day, const char *reason) {
    books_monthend_reopen request;
    memset(&request, 0, sizeof request);
    request.month_day = month_day;
    request.reason_len = (uint8_t)strlen(reason);
    memcpy(request.reason, reason, request.reason_len);
    ask_bench_record record = {.fixed = &request, .fixed_bytes = sizeof request};
    return ask_bench_sends(ASK_CLOSE_REOPEN, arguments, BOOKS_MONTHEND_REOPEN, &record);
}

static void t_the_default_month_is_the_previous_one(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, reads_as(ASK_CLOSE_STATUS, "{}", ASK_BENCH_NOVEMBER, 0));
    CHECK(test, reads_as(ASK_CLOSE_FISCAL, "{}", ASK_BENCH_NOVEMBER, 0));
    CHECK(test, reads_as(ASK_CLOSE_STATUS, "{\"month\":\"2026-10\"}", ASK_BENCH_OCTOBER, 1));
    CHECK(test, reads_as(ASK_CLOSE_FISCAL, "{\"month\":\"2026-12\"}", ASK_BENCH_DECEMBER, 1));
    CHECK(test, sends_close("{\"month\":\"2026-12\"}", ASK_BENCH_DECEMBER));
    CHECK(test, sends_close("{\"month\":\"2000-01\"}", BOOKS_DAY_MIN));
}

static void t_devices_default_to_this_month(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, reads_as(ASK_CLOSE_DEVICES, "{}", ASK_BENCH_DECEMBER, 0));
    CHECK(test, reads_as(ASK_CLOSE_DEVICES, "{\"month\":\"2026-09\"}", ASK_BENCH_SEPTEMBER, 1));
}

static void t_the_pnl_view_defaults_to_accounting(ctest_t *test) {
    books_answered answered = ask_bench_read_of(ASK_BENCH_NOVEMBER, 0);
    CHECK(test, ask_close_ask_bench_seeded());
    answered.view = BOOKS_VIEW_ACCOUNTING;
    CHECK(test, ask_bench_answers(ASK_CLOSE_PNL, "{}", &answered, NULL));
    answered.view = BOOKS_VIEW_REAL;
    CHECK(test, ask_bench_answers(ASK_CLOSE_PNL, "{\"view\":\"real\"}", &answered, NULL));
    answered = ask_bench_read_of(ASK_BENCH_OCTOBER, 1);
    answered.view = BOOKS_VIEW_BOTH;
    CHECK(test, ask_bench_answers(ASK_CLOSE_PNL, "{\"view\":\"both\",\"month\":\"2026-10\"}", &answered, NULL));
}

static void t_a_closed_month_exports_its_parts(ctest_t *test) {
    books_answered answered = ask_bench_read_of(ASK_BENCH_SEPTEMBER, 1);
    CHECK(test, ask_close_ask_bench_seeded());
    answered.part = BOOKS_PART_CASH;
    answered.offset = ASK_CLOSE_OFFSET_MAX;
    CHECK(test, ask_bench_answers(ASK_CLOSE_EXPORT, "{\"month\":\"2026-09\",\"part\":\"cash\",\"offset\":65535}",
                                  &answered, NULL));
    answered.part = BOOKS_PART_MANIFEST;
    answered.offset = 0;
    CHECK(test, ask_bench_answers(ASK_CLOSE_EXPORT, "{\"month\":\"2026-09\",\"part\":\"manifest\"}", &answered, NULL));
}

static void t_an_open_month_is_refused(ctest_t *test) {
    books_answered answered = ask_bench_read_of(ASK_BENCH_NOVEMBER, 1);
    CHECK(test, ask_close_ask_bench_seeded());
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    answered.part = BOOKS_PART_FILES;
    CHECK(test, ask_bench_answers(ASK_CLOSE_EXPORT, "{\"month\":\"2026-11\",\"part\":\"files\"}", &answered, NULL));
    CHECK(test, ask_close_ask_bench_outputs() == 1u);
}

static void t_close_refuses_in_contract_order(ctest_t *test) {
    books_answered answered = ask_bench_read_of(ASK_BENCH_NOVEMBER, 0);
    CHECK(test, ask_close_ask_bench_seeded());
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    CHECK(test, sends_close("{\"month\":\"2026-11\"}", ASK_BENCH_NOVEMBER));
    CHECK(test, ask_bench_answers(ASK_CLOSE_REOPEN, "{\"month\":\"2026-11\",\"reason\":\"late slip\"}", &answered,
                                  "late slip"));
    ask_bench_world().months->months[0].reopens = 2;
    ask_bench_world().months->months[0].state = MONTHEND_STATE_OPEN;
    answered.month_day = ASK_BENCH_SEPTEMBER;
    answered.reopens = 2;
    CHECK(test, ask_bench_answers(ASK_CLOSE_REOPEN, "{\"month\":\"2026-09\",\"reason\":\"x\"}", &answered, "x"));
}

static void t_a_closed_month_is_reopened_with_its_reason(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, sends_reopen("{\"month\":\"2026-09\",\"reason\":\"late slip\"}", ASK_BENCH_SEPTEMBER, "late slip"));
    CHECK(test, sends_reopen("{\"month\":\"2026-09\",\"reason\":\"12345678901234567890123456789012345678901234567890123456\"}",
                             ASK_BENCH_SEPTEMBER, "12345678901234567890123456789012345678901234567890123456"));
}

static void t_a_device_waiver_with_kind_and_its_withdrawal(ctest_t *test) {
    books_monthend_confirm request = ask_bench_confirm_of(ASK_BENCH_NOVEMBER, BOOKS_ITEM_FISCAL, BOOKS_MARK_WAIVE);
    CHECK(test, ask_close_ask_bench_seeded());
    request.subject = 1;
    request.report = BOOKS_REPORT_VAT;
    request.note_len = 9;
    memcpy(request.note, "roll lost", 9);
    CHECK(test, sends_confirm("{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-a\","
                              "\"kind\":\"vat\",\"note\":\"roll lost\"}",
                              &request));
    request = ask_bench_confirm_of(ASK_BENCH_OCTOBER, BOOKS_ITEM_FISCAL, BOOKS_MARK_WITHDRAW);
    request.subject = 2;
    CHECK(test, sends_confirm("{\"month\":\"2026-10\",\"item\":\"fiscal\",\"mark\":\"withdraw\",\"device\":\"2\"}",
                              &request));
}

static void t_an_account_waiver_and_a_manual_step(ctest_t *test) {
    books_monthend_confirm request = ask_bench_confirm_of(ASK_BENCH_NOVEMBER, BOOKS_ITEM_STATEMENTS, BOOKS_MARK_WAIVE);
    CHECK(test, ask_close_ask_bench_seeded());
    request.subject = 2;
    request.note_len = 4;
    memcpy(request.note, "shut", 4);
    CHECK(test, sends_confirm("{\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"wallet-x\",\"note\":\"shut\"}",
                              &request));
    request.subject = 3;
    CHECK(test, sends_confirm("{\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"3\",\"note\":\"shut\"}",
                              &request));
    request = ask_bench_confirm_of(ASK_BENCH_NOVEMBER, BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM);
    CHECK(test, sends_confirm("{\"item\":\"package_sent\"}", &request));
    request = ask_bench_confirm_of(ASK_BENCH_NOVEMBER, BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW);
    CHECK(test, sends_confirm("{\"item\":\"cash\",\"mark\":\"withdraw\"}", &request));
}

static void t_a_supplier_class_is_sent_with_its_eik(ctest_t *test) {
    books_monthend_set_supplier_class request;
    ask_bench_record record = {.fixed = &request, .fixed_bytes = sizeof request};
    CHECK(test, ask_close_ask_bench_seeded());
    memset(&request, 0, sizeof request);
    request.supplier_class = BOOKS_CLASS_RENT;
    request.eik_len = 9;
    memcpy(request.eik, "121212121", 9);
    CHECK(test, ask_bench_sends(ASK_CLOSE_CLASS, "{\"eik\":\"121212121\",\"class\":\"rent\"}",
                                BOOKS_MONTHEND_SET_SUPPLIER_CLASS, &record));
    request.supplier_class = BOOKS_CLASS_NONE;
    CHECK(test, ask_bench_sends(ASK_CLOSE_CLASS, "{\"class\":\"none\",\"eik\":\"121212121\"}",
                                BOOKS_MONTHEND_SET_SUPPLIER_CLASS, &record));
}

CTEST_SUITE("ask_close_request", {"the_default_month_is_the_previous_one", t_the_default_month_is_the_previous_one},
            {"devices_default_to_this_month", t_devices_default_to_this_month},
            {"the_pnl_view_defaults_to_accounting", t_the_pnl_view_defaults_to_accounting},
            {"a_closed_month_exports_its_parts", t_a_closed_month_exports_its_parts},
            {"an_open_month_is_refused", t_an_open_month_is_refused},
            {"close_refuses_in_contract_order", t_close_refuses_in_contract_order},
            {"a_closed_month_is_reopened_with_its_reason", t_a_closed_month_is_reopened_with_its_reason},
            {"a_device_waiver_with_kind_and_its_withdrawal", t_a_device_waiver_with_kind_and_its_withdrawal},
            {"an_account_waiver_and_a_manual_step", t_an_account_waiver_and_a_manual_step},
            {"a_supplier_class_is_sent_with_its_eik", t_a_supplier_class_is_sent_with_its_eik})
