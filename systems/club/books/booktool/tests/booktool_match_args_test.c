#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

typedef struct {
    const char *tool;
    const char *arguments;
    const char *expected;
} refusal_case_t;

static const refusal_case_t k_lines_cases[] = {
    {"list_bank_lines", "[]", "arguments: give a JSON object.\n"},
    {"list_bank_lines", "{\"action\":\"lines\"}", "unknown argument: action.\n"},
    {"list_bank_lines", "{\"month\":\"2026-13\",\"from_date\":\"x\"}", "month: give a month as YYYY-MM.\n"},
    {"list_bank_lines", "{\"from_date\":\"2026-02-30\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"list_bank_lines", "{\"from_date\":\"2026-11-01\",\"to_date\":1}",
     "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"list_bank_lines", "{\"account\":\"nobody-here\"}", "account: give an account label or id from accounts.\n"},
    {"list_bank_lines", "{\"source\":\"till\"}", "source: give bank or cash.\n"},
    {"list_bank_lines", "{\"status\":\"open\"}", "status: give unmatched, matched or all.\n"},
    {"list_bank_lines", "{\"offset\":16385}", "offset: give a whole number from 0 to 16384.\n"},
    {"list_bank_lines", "{\"month\":\"2026-11\",\"to_date\":\"2026-11-30\"}",
     "month: give either month or from_date and to_date.\n"},
    {"list_bank_lines", "{\"from_date\":\"2026-11-01\"}", "to_date: required with from_date.\n"},
    {"list_bank_lines", "{\"to_date\":\"2026-11-01\"}", "from_date: required with to_date.\n"},
    {"list_bank_lines", "{\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\"}",
     "to_date: must not be before from_date.\n"},
    {"list_bank_lines", "{\"from_date\":\"2026-10-01\",\"to_date\":\"2026-12-02\"}",
     "to_date: give at most 62 days from from_date.\n"},
    {"list_bank_lines", "{\"account\":\"bank-main\",\"source\":\"cash\"}", "account: not with source cash.\n"},
    {"suggest_matches", "{\"status\":\"all\"}", "unknown argument: status.\n"},
    {"suggest_matches", "{\"source\":1}", "source: give bank or cash.\n"},
    {"apply_certain_matches", "{\"account\":\"bank-main\"}", "month: required.\n"},
    {"apply_certain_matches", "{\"month\":\"2026-11\",\"offset\":1}", "unknown argument: offset.\n"},
};

static const refusal_case_t k_match_cases[] = {
    {"match_money", "7", "arguments: give a JSON object.\n"},
    {"match_money", "{\"line_ids\":[1],\"month\":\"2026-11\"}", "unknown argument: month.\n"},
    {"match_money", "{\"line_ids\":[1,1]}", "line_ids: give at most 16 different ids.\n"},
    {"match_money", "{\"line_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]}",
     "line_ids: give at most 16 different ids.\n"},
    {"match_money", "{\"cash_ids\":[0]}", "cash_ids: give at most 16 different ids.\n"},
    {"match_money", "{\"request_ids\":[1,2,3,4,5]}", "request_ids: give at most 4 different ids.\n"},
    {"match_money", "{\"amounts\":{\"line:01\":1}}",
     "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
     "invoice:<id>, request:<id> or reason.\n"},
    {"match_money", "{\"amounts\":{\"reason\":0.001}}",
     "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
     "invoice:<id>, request:<id> or reason.\n"},
    {"match_money", "{\"reason\":\"gift\"}",
     "reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, "
     "other_tax or count_difference.\n"},
    {"match_money", "{\"class\":\"all\"}", "class: give shift_pay, purchase or other.\n"},
    {"match_money", "{\"night\":\"tonight\"}",
     "night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"match_money", "{\"payee\":\"nobody@example.test\"}", "payee: give a person id or email from people.\n"},
    {"match_money", "{\"payee\":77}", "payee: give a person id or email from people.\n"},
    {"match_money", "{\"note\":\"two\\nlines\"}", "note: give 1 to 160 bytes of text without line breaks.\n"},
    {"match_money", "{\"each\":\"yes\"}", "each: give true or false.\n"},
    {"match_money", "{\"invoice_ids\":[1]}", "line_ids: give line_ids or cash_ids.\n"},
    {"match_money", "{\"line_ids\":[9]}", "line_ids: no line 9.\n"},
    {"match_money", "{\"line_ids\":[1],\"cash_ids\":[4]}", "cash_ids: no cash entry 4.\n"},
    {"match_money", "{\"line_ids\":[1],\"invoice_ids\":[40]}", "invoice_ids: no invoice 40.\n"},
    {"match_money", "{\"line_ids\":[1],\"request_ids\":[3]}", "request_ids: no request 3.\n"},
    {"match_money", "{\"line_ids\":[1],\"class\":\"purchase\",\"reason\":\"fee\"}",
     "class: only with reason undocumented.\n"},
    {"match_money", "{\"line_ids\":[1],\"reason\":\"undocumented\"}", "class: required with reason undocumented.\n"},
    {"match_money", "{\"line_ids\":[1],\"reason\":\"fee\",\"night\":\"2026-11-03\"}",
     "night: only with card_income or shift_pay.\n"},
    {"match_money", "{\"line_ids\":[1],\"reason\":\"fee\",\"payee\":1}", "payee: only with shift_pay or salary.\n"},
    {"match_money", "{\"line_ids\":[1],\"reason\":\"fee\",\"note\":\"why\"}", "note: not with reason fee.\n"},
    {"match_money", "{\"line_ids\":[1],\"note\":\"why\"}", "note: not without a reason.\n"},
    {"match_money", "{\"line_ids\":[1],\"each\":true}", "each: give a reason and no invoice or request with each.\n"},
    {"match_money", "{\"line_ids\":[1],\"invoice_ids\":[1],\"reason\":\"fee\",\"each\":true}",
     "each: give a reason and no invoice or request with each.\n"},
    {"match_money", "{\"line_ids\":[1],\"amounts\":{\"line:2\":1}}", "amounts: line:2 is not an item of this match.\n"},
    {"match_money", "{\"line_ids\":[1],\"amounts\":{\"reason\":1}}", "amounts: reason is not an item of this match.\n"},
};

static const refusal_case_t k_change_cases[] = {
    {"dissolve_match", "{\"why\":\"x\"}", "match_id: required.\n"},
    {"dissolve_match", "{\"match_id\":0,\"why\":\"x\"}", "match_id: give a whole number from 1 to 16384.\n"},
    {"dissolve_match", "{\"match_id\":5,\"why\":\"x\"}", "match_id: no match 5.\n"},
    {"dissolve_match", "{\"match_id\":1}", "why: required.\n"},
    {"dissolve_match", "{\"match_id\":1,\"why\":\"\"}", "why: give 1 to 160 bytes of text without line breaks.\n"},
    {"void_bank_entry", "{\"line_id\":0,\"void_reason\":\"other\"}", "line_id: give a whole number from 1 to 16384.\n"},
    {"void_bank_entry", "{\"statement_id\":1025,\"void_reason\":\"other\"}",
     "statement_id: give a whole number from 1 to 1024.\n"},
    {"void_bank_entry", "{\"line_id\":1}", "void_reason: required.\n"},
    {"void_bank_entry", "{\"line_id\":1,\"void_reason\":\"typo\"}", "void_reason: give duplicate, wrong_import or other.\n"},
    {"void_bank_entry", "{\"void_reason\":\"other\"}", "give either line_id or statement_id.\n"},
    {"void_bank_entry", "{\"line_id\":1,\"statement_id\":1,\"void_reason\":\"other\"}",
     "give either line_id or statement_id.\n"},
    {"void_bank_entry", "{\"line_id\":99,\"void_reason\":\"other\"}", "line_id: no line 99.\n"},
    {"void_bank_entry", "{\"statement_id\":99,\"void_reason\":\"other\"}", "statement_id: no statement 99.\n"},
};

static bool small_world(void) {
    if (!btfx_match_world()) return false;
    if (btfx_line(1, "2026-11-03", -2000, 1) != 1 || btfx_line(1, "2026-11-04", -3000, 2) != 2) return false;
    if (btfx_cash("2026-11-05", 1500, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_OPERATIONS, "Shop") != 1) {
        return false;
    }
    if (btfx_invoice(2000, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ltd", "77", NULL) != 1) return false;
    return btfx_request(2000, "BG51EXMP96611020345678", "2026-11-01") == 1 && btfx_settle(1, RECON_REASON_FEE) == 1;
}

static void check_cases(ctest_t *test, const refusal_case_t *cases, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        CHECK_EQ_STR(test, btfx_error(cases[position].tool, cases[position].arguments), cases[position].expected);
    }
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_lines_suggest_and_apply_check_arguments_in_order(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, k_lines_cases, sizeof k_lines_cases / sizeof k_lines_cases[0]);
}

static void t_match_checks_arguments_then_their_combinations(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, k_match_cases, sizeof k_match_cases / sizeof k_match_cases[0]);
}

static void t_unmatch_and_void_check_arguments(ctest_t *test) {
    CHECK(test, small_world());
    check_cases(test, k_change_cases, sizeof k_change_cases / sizeof k_change_cases[0]);
}

static void t_without_recon_matching_is_not_available(ctest_t *test) {
    static const char *const tools[] = {"suggest_matches", "apply_certain_matches", "match_money", "dissolve_match"};
    size_t position;
    CHECK(test, small_world());
    CHECK(test, btfx_bind_without(RECON_SLICE));
    for (position = 0; position < sizeof tools / sizeof tools[0]; position++) {
        CHECK_EQ_STR(test, btfx_error(tools[position], "{\"bogus\":1}"), "matching is not available yet.\n");
    }
    CHECK_EQ_STR(test, btfx_ok("list_bank_lines", "{\"month\":\"2026-11\"}"),
                 "Bank lines 2026-11: 2 lines, in 0.00 EUR, out -50.00 EUR.\n"
                 "Line 1 | 2026-11-03 | bank-main | -20.00 EUR | fee | match state not available\n"
                 "Line 2 | 2026-11-04 | bank-main | -30.00 EUR | fee | match state not available\n");
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

CTEST_SUITE("booktool_match_args",
            {"lines_suggest_and_apply_check_arguments_in_order", t_lines_suggest_and_apply_check_arguments_in_order},
            {"match_checks_arguments_then_their_combinations", t_match_checks_arguments_then_their_combinations},
            {"unmatch_and_void_check_arguments", t_unmatch_and_void_check_arguments},
            {"without_recon_matching_is_not_available", t_without_recon_matching_is_not_available})
