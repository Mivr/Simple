#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_match/tests/ask_match_bench.h"

enum { ARGS_BYTES = 2048, BOOKS_FULL_LINES = 16, BOOKS_FULL_INVOICES = 32 };

static const char invoice_words[] = "invoice_ids: give at most 16 different ids.";
static const char full_words[] = "line_ids: a match holds at most 32 items.";

typedef struct refusal_case {
    uint16_t tool;
    const char *arguments;
    const char *expected;
} refusal_case;

static const refusal_case range_cases[] = {
    {ASK_MATCH_SUGGEST, "{\"status\":\"all\"}", "unknown argument: status."},
    {ASK_MATCH_SUGGEST, "{\"from_date\":\"2026-11-01\"}", "unknown argument: from_date."},
    {ASK_MATCH_SUGGEST, "{\"source\":1}", "source: give bank or cash."},
    {ASK_MATCH_SUGGEST, "{\"source\":\"till\"}", "source: give bank or cash."},
    {ASK_MATCH_SUGGEST, "{\"month\":\"2026-13\",\"source\":\"x\"}", "month: give a month as YYYY-MM."},
    {ASK_MATCH_SUGGEST, "{\"month\":\"1999-12\"}", "month: give a month as YYYY-MM."},
    {ASK_MATCH_SUGGEST, "{\"month\":202611}", "month: give a month as YYYY-MM."},
    {ASK_MATCH_SUGGEST, "{\"account\":\"nobody-here\"}", "account: give an account label or id from accounts."},
    {ASK_MATCH_SUGGEST, "{\"account\":\"2\"}", "account: give an account label or id from accounts."},
    {ASK_MATCH_SUGGEST, "{\"account\":\"4294967297\"}", "account: give an account label or id from accounts."},
    {ASK_MATCH_SUGGEST, "{\"account\":1}", "account: give an account label or id from accounts."},
    {ASK_MATCH_SUGGEST, "{\"account\":\"\"}", "account: give an account label or id from accounts."},
    {ASK_MATCH_SUGGEST, "{\"offset\":16385}", "offset: give a whole number from 0 to 16384."},
    {ASK_MATCH_SUGGEST, "{\"offset\":-1}", "offset: give a whole number from 0 to 16384."},
    {ASK_MATCH_SUGGEST, "{\"account\":\"bank-main\",\"source\":\"cash\"}", "account: not with source cash."},
    {ASK_MATCH_APPLY, "{\"account\":\"bank-main\"}", "month: required."},
    {ASK_MATCH_APPLY, "{\"month\":\"2026-11\",\"offset\":1}", "unknown argument: offset."},
    {ASK_MATCH_APPLY, "{\"month\":\"2026-1\"}", "month: give a month as YYYY-MM."},
    {ASK_MATCH_APPLY, "{\"month\":\"2026-11\",\"account\":\"17\"}",
     "account: give an account label or id from accounts."},
};

static const refusal_case match_cases[] = {
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"month\":\"2026-11\"}", "unknown argument: month."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1,1]}", "line_ids: give at most 16 different ids."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]}",
     "line_ids: give at most 16 different ids."},
    {ASK_MATCH_MATCH, "{\"cash_ids\":[0]}", "cash_ids: give at most 16 different ids."},
    {ASK_MATCH_MATCH, "{\"request_ids\":[1,2,3,4,5]}", "request_ids: give at most 4 different ids."},
    {ASK_MATCH_MATCH, "{\"amounts\":{\"line:01\":1}}",
     "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
     "invoice:<id>, request:<id> or reason."},
    {ASK_MATCH_MATCH, "{\"amounts\":{\"reason\":0.001}}",
     "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
     "invoice:<id>, request:<id> or reason."},
    {ASK_MATCH_MATCH, "{\"reason\":\"gift\"}",
     "reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, "
     "other_tax or count_difference."},
    {ASK_MATCH_MATCH, "{\"class\":\"all\"}", "class: give shift_pay, purchase or other."},
    {ASK_MATCH_MATCH, "{\"night\":\"tonight\"}", "night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {ASK_MATCH_MATCH, "{\"payee\":\"nobody@example.test\"}", "payee: give a person id or email from people."},
    {ASK_MATCH_MATCH, "{\"payee\":77}", "payee: give a person id or email from people."},
    {ASK_MATCH_MATCH, "{\"note\":\"two\\nlines\"}", "note: give 1 to 160 bytes of text without line breaks."},
    {ASK_MATCH_MATCH, "{\"each\":\"yes\"}", "each: give true or false."},
    {ASK_MATCH_MATCH, "{\"invoice_ids\":[1]}", "line_ids: give line_ids or cash_ids."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[9]}", "line_ids: no line 9."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"cash_ids\":[4]}", "cash_ids: no cash entry 4."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":[40]}", "invoice_ids: no invoice 40."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"request_ids\":[3]}", "request_ids: no request 3."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"class\":\"purchase\",\"reason\":\"fee\"}",
     "class: only with reason undocumented."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"reason\":\"undocumented\"}", "class: required with reason undocumented."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"reason\":\"fee\",\"night\":\"2026-11-03\"}",
     "night: only with card_income or shift_pay."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"reason\":\"fee\",\"payee\":1}", "payee: only with shift_pay or salary."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"reason\":\"fee\",\"note\":\"why\"}", "note: not with reason fee."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"note\":\"why\"}", "note: not without a reason."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"each\":true}", "each: give a reason and no invoice or request with each."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":[1],\"reason\":\"fee\",\"each\":true}",
     "each: give a reason and no invoice or request with each."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"amounts\":{\"line:2\":1}}", "amounts: line:2 is not an item of this match."},
    {ASK_MATCH_MATCH, "{\"line_ids\":[1],\"amounts\":{\"reason\":1}}", "amounts: reason is not an item of this match."},
};

static const refusal_case change_cases[] = {
    {ASK_MATCH_UNMATCH, "{\"why\":\"x\"}", "match_id: required."},
    {ASK_MATCH_UNMATCH, "{\"match_id\":0,\"why\":\"x\"}", "match_id: give a whole number from 1 to 16384."},
    {ASK_MATCH_UNMATCH, "{\"match_id\":5,\"why\":\"x\"}", "match_id: no match 5."},
    {ASK_MATCH_UNMATCH, "{\"match_id\":1}", "why: required."},
    {ASK_MATCH_UNMATCH, "{\"match_id\":1,\"why\":\"\"}", "why: give 1 to 160 bytes of text without line breaks."},
    {ASK_MATCH_UNMATCH, "{\"match_id\":1,\"why\":\"x\",\"note\":1}", "unknown argument: note."},
    {ASK_MATCH_VOID, "{\"line_id\":0,\"void_reason\":\"other\"}", "line_id: give a whole number from 1 to 16384."},
    {ASK_MATCH_VOID, "{\"statement_id\":1025,\"void_reason\":\"other\"}",
     "statement_id: give a whole number from 1 to 1024."},
    {ASK_MATCH_VOID, "{\"line_id\":1}", "void_reason: required."},
    {ASK_MATCH_VOID, "{\"line_id\":1,\"void_reason\":\"typo\"}", "void_reason: give duplicate, wrong_import or other."},
    {ASK_MATCH_VOID, "{\"void_reason\":\"other\"}", "give either line_id or statement_id."},
    {ASK_MATCH_VOID, "{\"line_id\":1,\"statement_id\":1,\"void_reason\":\"other\"}",
     "give either line_id or statement_id."},
    {ASK_MATCH_VOID, "{\"line_id\":99,\"void_reason\":\"other\"}", "line_id: no line 99."},
    {ASK_MATCH_VOID, "{\"statement_id\":99,\"void_reason\":\"other\"}", "statement_id: no statement 99."},
};

static bool small_world(void) {
    if (!ask_match_ask_bench_start()) return false;
    ask_bench_account(1, "bank-main");
    ask_bench_counts(2, 1, 1, 1);
    ask_bench_requests(1, 1);
    ask_bench_person(1, "pay@example.test", true);
    return true;
}

static void check_cases(ctest_t *test, const refusal_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, ask_match_ask_bench_refused(cases[index].tool, cases[index].arguments, cases[index].expected));
    }
}

static void t_lines_suggest_and_apply_check_arguments_in_order(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, range_cases, sizeof range_cases / sizeof range_cases[0]);
}

static void t_match_checks_arguments_then_their_combinations(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, match_cases, sizeof match_cases / sizeof match_cases[0]);
}

static void t_unmatch_and_void_check_arguments(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, change_cases, sizeof change_cases / sizeof change_cases[0]);
}

static void t_unknown_keys_are_cut_and_control_bytes_shown(ctest_t *test) {
    CHECK(test, small_world());
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_VOID, "{\"line\\u0007\":1}", "unknown argument: line?."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_SUGGEST,
                                  "{\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9\xc3\xa9\":1}",
                                  "unknown argument: abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij"
                                  "\xc3\xa9."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"amounts\":{\"cash:7\":1,\"x\":2}}",
                                  "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys "
                                  "line:<id>, cash:<id>, invoice:<id>, request:<id> or reason."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"amounts\":{\"invoice:123456789\":1}}",
                                  "amounts: invoice:123456789 is not an item of this match."));
}

static void t_the_first_unknown_key_wins_before_any_value(ctest_t *test) {
    CHECK(test, small_world());
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1,1],\"bogus\":1}", "unknown argument: bogus."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_APPLY, "{\"zz\":1,\"month\":\"x\"}", "unknown argument: zz."));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_UNMATCH, "{\"match_id\":99,\"a\":1}", "unknown argument: a."));
}

static char built[ARGS_BYTES];

static const char *id_list(const char *name, uint32_t first, uint32_t count) {
    int used = snprintf(built, sizeof built, "{\"%s\":[", name);
    for (uint32_t index = 0; index < count && used > 0 && (size_t)used < sizeof built; index++) {
        used += snprintf(built + used, sizeof built - (size_t)used, "%s%u", index == 0u ? "" : ",", first + index);
    }
    if (used > 0 && (size_t)used < sizeof built) (void)snprintf(built + used, sizeof built - (size_t)used, "]}");
    return built;
}

static const char *full_match(const char *extra) {
    (void)snprintf(built, sizeof built,
                   "{\"line_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16],"
                   "\"cash_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16]%s}",
                   extra);
    return built;
}

static bool full_world(void) {
    if (!ask_match_ask_bench_start()) return false;
    ask_bench_account(1, "bank-main");
    ask_bench_counts(BOOKS_FULL_LINES, 1, BOOKS_FULL_LINES, BOOKS_FULL_INVOICES);
    ask_bench_requests(2, 1);
    for (uint32_t invoice = 1; invoice <= BOOKS_FULL_INVOICES; invoice++) ask_bench_link(invoice, 2);
    ask_bench_link(1, 1);
    return true;
}

static void t_invoice_ids_take_at_most_sixteen_different_ids(ctest_t *test) {
    CHECK(test, full_world());
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, id_list("invoice_ids", 1, 17), invoice_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":[3,3]}", invoice_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":[0]}", invoice_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":[8193]}", invoice_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"invoice_ids\":\"1\"}", invoice_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, id_list("invoice_ids", 1, 16), "line_ids: give line_ids or cash_ids."));
}

static void t_a_match_holds_at_most_thirty_two_items(ctest_t *test) {
    CHECK(test, full_world());
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, full_match(",\"reason\":\"other\""), full_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, full_match(",\"invoice_ids\":[1]"), full_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, "{\"line_ids\":[1],\"request_ids\":[2]}", full_words));
    CHECK(test, ask_match_ask_bench_refused(ASK_MATCH_MATCH, full_match(",\"request_ids\":[1]"), full_words));
    CHECK(test, ask_match_ask_bench_outputs() == 1u);
}

CTEST_SUITE("ask_match_args",
            {"lines_suggest_and_apply_check_arguments_in_order", t_lines_suggest_and_apply_check_arguments_in_order},
            {"match_checks_arguments_then_their_combinations", t_match_checks_arguments_then_their_combinations},
            {"unmatch_and_void_check_arguments", t_unmatch_and_void_check_arguments},
            {"unknown_keys_are_cut_and_control_bytes_shown", t_unknown_keys_are_cut_and_control_bytes_shown},
            {"the_first_unknown_key_wins_before_any_value", t_the_first_unknown_key_wins_before_any_value},
            {"invoice_ids_take_at_most_sixteen_different_ids", t_invoice_ids_take_at_most_sixteen_different_ids},
            {"a_match_holds_at_most_thirty_two_items", t_a_match_holds_at_most_thirty_two_items})
