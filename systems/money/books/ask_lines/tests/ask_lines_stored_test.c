#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

enum { SET = ASK_LINES_TOOL_SET_ACCOUNT, STATEMENT = ASK_LINES_TOOL_SUBMIT_STATEMENT, LINES = ASK_LINES_TOOL_SUBMIT_LINES };

static bool world(void) {
    bench_account_seed pay = {"pay-old", NULL, BOOKS_ACCOUNT_BANK, 0, BENCH_EUR, ask_lines_bench_day("2025-03-01")};
    if (!ask_lines_bench_start() || ask_lines_bench_account(&pay) != 1) return false;
    ask_lines_bench_files(3);
    return ask_lines_bench_statement(1, "2026-11-01", "2026-11-30") == 1;
}

static void t_counts_past_the_caps_are_read_as_full(ctest_t *test) {
    books_submit_statement request;
    CHECK(test, world());
    ask_lines_bench_book()->n_accounts = UINT32_MAX;
    ask_lines_bench_book()->n_statements = UINT32_MAX;
    ask_lines_bench_files(UINT32_MAX);
    CHECK(test, ask_lines_bench_refused(STATEMENT, "{\"account\":\"16\",\"statement_id\":1024,\"file_id\":8192}",
                              "statement_id: no statement 1024.\n"));
    memset(&request, 0, sizeof request);
    request.statement = 1;
    request.account = 1;
    request.file = 8192;
    CHECK(test, bench_sends_statement("{\"account\":\"1\",\"statement_id\":1,\"file_id\":8192}", &request));
    CHECK(test, ask_lines_bench_refused(SET, "{\"account\":\"17\"}", "account: give an account label or id from accounts.\n"));
}

static void t_a_stored_label_past_its_room_is_cut(ctest_t *test) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_BAD_ARGUMENTS};
    CHECK(test, world());
    ask_lines_bench_book()->accounts[0].label_len = UINT8_MAX;
    memset(ask_lines_bench_book()->accounts[0].label, 'q', BOOKS_LABEL_MAX);
    CHECK(test, ask_lines_bench_answered(LINES, "{\"account\":\"2\",\"statement_id\":1,\"lines\":[]}", &answered,
                               "account: give an account label or id from accounts.\n"));
    ask_lines_bench_book()->accounts[1].account = 2;
    ask_lines_bench_book()->accounts[1].label_len = 3;
    memcpy(ask_lines_bench_book()->accounts[1].label, "two", 3);
    ask_lines_bench_book()->n_accounts = 2;
    CHECK(test, ask_lines_bench_refused(LINES, "{\"account\":\"two\",\"statement_id\":1,\"lines\":[]}",
                              "account: statement 1 belongs to qqqqqqqqqqqqqqqqqqqq.\n"));
}

static void t_a_statement_of_an_unheld_account_is_named_by_number(ctest_t *test) {
    CHECK(test, world());
    ask_lines_bench_book()->statements[0].account = 9;
    CHECK(test, ask_lines_bench_refused(LINES, "{\"account\":\"pay-old\",\"statement_id\":1,\"lines\":[]}",
                              "account: statement 1 belongs to account 9.\n"));
    CHECK(test, ask_lines_bench_refused(STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":2}",
                              "statement_id: no statement 1.\n"));
}

static void t_held_fixed_fields_at_their_extremes_are_compared(ctest_t *test) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_REFUSED, .reason = BOOKS_BANKBOOK_REJECT_FIXED, .subject = 1,
                               .account = 1};
    CHECK(test, world());
    ask_lines_bench_book()->accounts[0].iban_len = UINT8_MAX;
    ask_lines_bench_book()->accounts[0].kind = UINT8_MAX;
    ask_lines_bench_book()->accounts[0].currency = UINT16_MAX;
    CHECK(test, ask_lines_bench_answered(SET, "{\"account\":\"1\",\"label\":\"pay\",\"iban\":\"BG18XMPL91550123456789\"}", &answered,
                               NULL));
    CHECK(test, ask_lines_bench_answered(SET, "{\"account\":\"1\",\"label\":\"pay\",\"kind\":\"bank\"}", &answered, NULL));
    CHECK(test, ask_lines_bench_answered(SET, "{\"account\":\"1\",\"label\":\"pay\",\"currency\":\"EUR\"}", &answered, NULL));
}

CTEST_SUITE("ask_lines_stored", {"counts_past_the_caps_are_read_as_full", t_counts_past_the_caps_are_read_as_full},
            {"a_stored_label_past_its_room_is_cut", t_a_stored_label_past_its_room_is_cut},
            {"a_statement_of_an_unheld_account_is_named_by_number", t_a_statement_of_an_unheld_account_is_named_by_number},
            {"held_fixed_fields_at_their_extremes_are_compared", t_held_fixed_fields_at_their_extremes_are_compared})
