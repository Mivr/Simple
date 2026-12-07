#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_match/tests/ask_match_bench.h"

enum { WORLD_LINES = 16, WORLD_INVOICES = 6, NIGHT_DAY = 20760 };

static bool world(void) {
    if (!ask_match_ask_bench_start()) return false;
    ask_bench_account(1, "bank-main");
    ask_bench_account(2, "wallet-eur");
    ask_bench_counts(WORLD_LINES, 2, WORLD_LINES, WORLD_INVOICES);
    ask_bench_requests(2, 2);
    ask_bench_person(1, "pay@example.test", true);
    ask_bench_person(7, "seven@example.test", true);
    ask_bench_link(3, 1);
    ask_bench_link(4, 1);
    return true;
}

static books_suggest suggest_of(int32_t from_day, int32_t to_day, uint8_t account, uint8_t source) {
    books_suggest request;
    memset(&request, 0, sizeof request);
    request.from_day = from_day;
    request.to_day = to_day;
    request.account = account;
    request.source = source;
    request.month_given = 1;
    return request;
}

static void t_suggest_reads_last_month_of_every_account(ctest_t *test) {
    books_suggest request = suggest_of(ASK_BENCH_NOVEMBER, ASK_BENCH_NOVEMBER_LAST, 0, BOOKS_FROM_BANK);
    CHECK(test, world());
    CHECK(test, ask_bench_sends_suggest("{}", &request));
    CHECK(test, ask_bench_sends_suggest("{\"source\":\"bank\",\"offset\":0}", &request));
}

static void t_suggest_takes_month_account_source_and_offset(ctest_t *test) {
    books_suggest request = suggest_of(ASK_BENCH_OCTOBER, ASK_BENCH_NOVEMBER - 1, 1, BOOKS_FROM_BANK);
    CHECK(test, world());
    request.offset = 3;
    CHECK(test, ask_bench_sends_suggest("{\"month\":\"2026-10\",\"account\":\"bank-main\",\"offset\":3}", &request));
    request = suggest_of(ASK_BENCH_NOVEMBER, ASK_BENCH_NOVEMBER_LAST, 2, BOOKS_FROM_BANK);
    request.offset = BOOKS_OFFSET_MAX;
    CHECK(test, ask_bench_sends_suggest("{\"account\":\"2\",\"offset\":16384}", &request));
    request = suggest_of(ASK_BENCH_NOVEMBER, ASK_BENCH_NOVEMBER_LAST, 0, BOOKS_FROM_CASH);
    CHECK(test, ask_bench_sends_suggest("{\"month\":\"2026-11\",\"source\":\"cash\"}", &request));
    request = suggest_of(BOOKS_DAY_MAX - 30, BOOKS_DAY_MAX, 0, BOOKS_FROM_BANK);
    CHECK(test, ask_bench_sends_suggest("{\"month\":\"2099-12\"}", &request));
}

static void t_apply_carries_the_month_and_the_account(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_bench_sends_apply("{\"month\":\"2026-11\"}", ASK_BENCH_NOVEMBER, 0));
    CHECK(test, ask_bench_sends_apply("{\"account\":\"wallet-eur\",\"month\":\"2026-10\"}", ASK_BENCH_OCTOBER, 2));
    CHECK(test, ask_bench_sends_apply("{\"month\":\"2000-01\",\"account\":\"1\"}", BOOKS_DAY_MIN, 1));
}

static bool fee_match_sent(void) {
    books_match request = ask_bench_match_of(BOOKS_REASON_FEE, 1);
    books_match_member members[2] = {ask_bench_member(BOOKS_MEMBER_LINE, 1, 0)};
    return ask_bench_sends_match("{\"line_ids\":[1],\"reason\":\"fee\"}", &request, members, 1);
}

static bool line_and_cash_match_sent(void) {
    books_match request = ask_bench_match_of(0, 2);
    books_match_member members[2] = {ask_bench_member(BOOKS_MEMBER_LINE, 1, 0), ask_bench_member(BOOKS_MEMBER_CASH, 2, 0)};
    return ask_bench_sends_match("{\"cash_ids\":[2],\"line_ids\":[1]}", &request, members, 2);
}

static void t_a_fee_match_carries_its_line_and_reason(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, fee_match_sent());
    CHECK(test, line_and_cash_match_sent());
}

static void t_a_request_brings_its_invoices_with_amount_zero(ctest_t *test) {
    books_match request = ask_bench_match_of(0, 5);
    books_match_member members[5] = {
        ask_bench_member(BOOKS_MEMBER_LINE, 1, 0), ask_bench_member(BOOKS_MEMBER_INVOICE, 4, 0),
        ask_bench_member(BOOKS_MEMBER_INVOICE, 3, 0), ask_bench_member(BOOKS_MEMBER_REQUEST, 1, 0),
        ask_bench_member(BOOKS_MEMBER_REQUEST, 2, 0)};
    CHECK(test, world());
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[1],\"request_ids\":[1,2],\"invoice_ids\":[4]}", &request, members,
                                      5));
}

static books_match given_request;

static void t_amounts_are_given_to_their_members(ctest_t *test) {
    books_match *request = &given_request;
    books_match_member members[3] = {ask_bench_member(BOOKS_MEMBER_LINE, 2, 1250),
                                     ask_bench_member(BOOKS_MEMBER_CASH, 1, 0),
                                     ask_bench_member(BOOKS_MEMBER_INVOICE, 1, 7)};
    CHECK(test, world());
    *request = ask_bench_match_of(BOOKS_REASON_OTHER, 3);
    request->reason_cents = 300;
    request->reason_cents_given = 1;
    request->note_len = 3;
    memcpy(request->note, "why", 3);
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[2],\"cash_ids\":[1],\"invoice_ids\":[1],\"reason\":\"other\","
                                      "\"note\":\"why\",\"amounts\":{\"line:2\":12.5,\"reason\":3,\"invoice:1\":0.07}}",
                                      request, members, 3));
    *request = ask_bench_match_of(0, 1);
    members[0] = ask_bench_member(BOOKS_MEMBER_LINE, 1, 100000000);
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[1],\"amounts\":{\"line:1\":1000000}}", request, members, 1));
}

static void t_each_makes_one_match_per_money_item(ctest_t *test) {
    books_match request = ask_bench_match_of(BOOKS_REASON_FEE, 3);
    books_match_member members[3] = {ask_bench_member(BOOKS_MEMBER_LINE, 1, 0),
                                     ask_bench_member(BOOKS_MEMBER_LINE, 2, 0),
                                     ask_bench_member(BOOKS_MEMBER_CASH, 5, 0)};
    CHECK(test, world());
    request.each = 1;
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[1,2],\"cash_ids\":[5],\"reason\":\"fee\",\"each\":true}", &request,
                                      members, 3));
    request.each = 0;
    CHECK(test, ask_bench_sends_match("{\"line_ids\":[1,2],\"cash_ids\":[5],\"reason\":\"fee\",\"each\":false}",
                                      &request, members, 3));
}

static void t_the_why_fields_are_carried(ctest_t *test) {
    books_match request = ask_bench_match_of(BOOKS_REASON_UNDOCUMENTED, 1);
    books_match_member members[1] = {ask_bench_member(BOOKS_MEMBER_CASH, 3, 0)};
    CHECK(test, world());
    request.undocumented = BOOKS_UNDOCUMENTED_SHIFT_PAY;
    request.night = NIGHT_DAY;
    request.payee = 1;
    CHECK(test, ask_bench_sends_match("{\"cash_ids\":[3],\"reason\":\"undocumented\",\"class\":\"shift_pay\","
                                      "\"night\":\"2026-11-03\",\"payee\":\"pay@example.test\"}",
                                      &request, members, 1));
    request = ask_bench_match_of(BOOKS_REASON_SALARY, 1);
    request.payee = 7;
    CHECK(test, ask_bench_sends_match("{\"cash_ids\":[3],\"reason\":\"salary\",\"payee\":7}", &request, members, 1));
    request = ask_bench_match_of(BOOKS_REASON_CARD_INCOME, 1);
    request.night = NIGHT_DAY;
    CHECK(test, ask_bench_sends_match("{\"cash_ids\":[3],\"reason\":\"card_income\",\"night\":\"2026-11-03\"}", &request,
                                      members, 1));
    request = ask_bench_match_of(BOOKS_REASON_UNDOCUMENTED, 1);
    request.undocumented = BOOKS_UNDOCUMENTED_PURCHASE;
    CHECK(test, ask_bench_sends_match("{\"cash_ids\":[3],\"reason\":\"undocumented\",\"class\":\"purchase\"}", &request,
                                      members, 1));
}

static void t_unmatch_carries_the_match_and_why(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_bench_sends_unmatch("{\"match_id\":2,\"why\":\"the wrong line\"}", 2, "the wrong line"));
    CHECK(test, ask_bench_sends_unmatch("{\"why\":\"x\",\"match_id\":1}", 1, "x"));
}

static void t_void_takes_a_line_or_a_statement(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_bench_sends_void("{\"line_id\":2,\"void_reason\":\"other\"}", 2, BOOKS_VOID_LINE, BOOKS_VOID_OTHER));
    CHECK(test, ask_bench_sends_void("{\"line_id\":16,\"void_reason\":\"duplicate\"}", 16, BOOKS_VOID_LINE,
                                     BOOKS_VOID_DUPLICATE));
}

static void t_void_takes_a_statement_with_its_lines(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_bench_sends_void("{\"statement_id\":2,\"void_reason\":\"wrong_import\"}", 2, BOOKS_VOID_STATEMENT,
                                     BOOKS_VOID_WRONG_IMPORT));
}

CTEST_SUITE("ask_match_request", {"suggest_reads_last_month_of_every_account", t_suggest_reads_last_month_of_every_account},
            {"suggest_takes_month_account_source_and_offset", t_suggest_takes_month_account_source_and_offset},
            {"apply_carries_the_month_and_the_account", t_apply_carries_the_month_and_the_account},
            {"a_fee_match_carries_its_line_and_reason", t_a_fee_match_carries_its_line_and_reason},
            {"a_request_brings_its_invoices_with_amount_zero", t_a_request_brings_its_invoices_with_amount_zero},
            {"amounts_are_given_to_their_members", t_amounts_are_given_to_their_members},
            {"each_makes_one_match_per_money_item", t_each_makes_one_match_per_money_item},
            {"the_why_fields_are_carried", t_the_why_fields_are_carried},
            {"unmatch_carries_the_match_and_why", t_unmatch_carries_the_match_and_why},
            {"void_takes_a_line_or_a_statement", t_void_takes_a_line_or_a_statement},
            {"void_takes_a_statement_with_its_lines", t_void_takes_a_statement_with_its_lines})
