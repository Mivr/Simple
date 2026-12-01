#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { ARGS_BYTES = 8192, MANY_LINES = 51 };

typedef struct {
    const char *tool;
    const char *arguments;
    const char *expected;
} refusal_row_t;

static const char k_day[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char k_line[] = "{\"booked_date\":\"2026-11-03\",\"amount\":1.5,\"bank_ref\":\"77\",\"seq\":1";

static char g_args[ARGS_BYTES];
static char g_expected[ARGS_BYTES];

static const refusal_row_t k_common_rows[] = {
    {"list_bank_accounts", "[]", "arguments: give a JSON object.\n"},
    {"set_bank_account", "\"x\"", "arguments: give a JSON object.\n"},
    {"submit_bank_statement", "7", "arguments: give a JSON object.\n"},
    {"submit_bank_lines", "[1]", "arguments: give a JSON object.\n"},
    {"list_bank_accounts", "{\"month\":\"2026-11\",\"bogus\":1}", "unknown argument: bogus.\n"},
    {"list_bank_accounts", "{\"action\":\"accounts\"}", "unknown argument: action.\n"},
    {"set_bank_account", "{\"label\":\"new\",\"line\\u0007\":1}", "unknown argument: line?.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"amount\":1,\"note\":2}]}",
     "unknown argument: lines[0].note.\n"},
    {"list_bank_accounts", "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM.\n"},
    {"list_bank_accounts", "{\"month\":\"1999-12\"}", "month: give a month as YYYY-MM.\n"},
    {"list_bank_accounts", "{\"month\":202611}", "month: give a month as YYYY-MM.\n"},
};

static const refusal_row_t k_account_rows[] = {
    {"set_bank_account", "{\"account\":\"nope\"}", "account: give an account label or id from accounts.\n"},
    {"set_bank_account", "{\"account\":\"3\"}", "account: give an account label or id from accounts.\n"},
    {"set_bank_account", "{\"account\":1}", "account: give an account label or id from accounts.\n"},
    {"set_bank_account", "{\"account\":\"\"}", "account: give an account label or id from accounts.\n"},
    {"set_bank_account", "{\"label\":\"Bank\",\"kind\":\"x\"}",
     "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {"set_bank_account", "{\"label\":\"1bank\"}",
     "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {"set_bank_account", "{\"label\":\"abcdefghijklmnopqrstu\"}",
     "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {"set_bank_account", "{\"label\":\"ok\",\"kind\":\"bank account\"}",
     "kind: give bank, payment_institution, acquirer_wallet or other.\n"},
    {"set_bank_account", "{\"currency\":\"eur\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {"set_bank_account", "{\"iban\":\"BG18 XMPL 9155\"}", "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {"set_bank_account", "{\"iban\":\"BG18-XMPL-9155-0123-4567-89\"}",
     "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {"set_bank_account", "{\"iban\":\"BG18XMPL91550123456789012345678901234\"}",
     "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {"set_bank_account", "{\"closed_date\":\"soon\"}", "closed_date: give a date as YYYY-MM-DD between 2000-01-01 and "
                                                         "2099-12-31.\n"},
    {"set_bank_account", "{\"opened_date\":\"2026-02-30\"}",
     "opened_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"set_bank_account", "{\"kind\":\"bank\"}", "label: required.\n"},
    {"set_bank_account", "{\"label\":\"new-bank\"}", "kind: required.\n"},
    {"set_bank_account", "{\"label\":\"new-bank\",\"kind\":\"bank\"}", "currency: required.\n"},
    {"set_bank_account", "{\"label\":\"new-bank\",\"kind\":\"bank\",\"currency\":\"BGN\"}", "opened_date: required.\n"},
    {"set_bank_account", "{\"account\":\"pay-old\"}", "account: give label, opened_date or closed_date to change.\n"},
    {"set_bank_account", "{\"account\":\"pay-old\",\"kind\":\"bank\",\"currency\":\"BGN\"}",
     "account: give label, opened_date or closed_date to change.\n"},
    {"set_bank_account", "{\"account\":\"pay-old\",\"label\":\"pay\",\"kind\":\"bank\"}",
     "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n"},
    {"set_bank_account", "{\"account\":\"1\",\"label\":\"pay\",\"currency\":\"BGN\"}",
     "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n"},
    {"set_bank_account", "{\"account\":\"pay-old\",\"label\":\"pay\",\"iban\":\"LT123500010001234568\"}",
     "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n"},
    {"set_bank_account", "{\"account\":\"wallet-eur\",\"label\":\"pay\",\"iban\":\"BG18XMPL91550123456789\"}",
     "Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.\n"},
    {"set_bank_account", "{\"account\":\"wallet-eur\",\"label\":\"pay-old\"}",
     "Refused: pay-old is already used by account 1; nothing changed.\n"},
    {"set_bank_account",
     "{\"label\":\"wallet-eur\",\"kind\":\"other\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\"}",
     "Refused: wallet-eur is already used by account 2; nothing changed.\n"},
};

static const refusal_row_t k_statement_rows[] = {
    {"submit_bank_statement", "{}", "account: required.\n"},
    {"submit_bank_statement", "{\"account\":\"zzz\",\"statement_id\":0}",
     "account: give an account label or id from accounts.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":0}",
     "statement_id: give a whole number from 1 to 1024.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":1025}",
     "statement_id: give a whole number from 1 to 1024.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":99}", "statement_id: no statement 99.\n"},
    {"submit_bank_statement", "{\"account\":\"wallet-eur\",\"statement_id\":1,\"file_id\":2}",
     "statement_id: no statement 1.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"from_date\":\"2026-11-31\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"to_date\":\"2100-01-01\"}",
     "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"opening\":1.234}",
     "opening: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"closing\":-100000000.01}",
     "closing: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"closing\":1e3}",
     "closing: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"line_count\":8193}",
     "line_count: give a whole number from 0 to 8192.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"line_count\":-1}",
     "line_count: give a whole number from 0 to 8192.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"md5\":\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5g\"}",
     "md5: give 32 hex digits.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"file_id\":0}", "file_id: give a whole number from 1 to 8192.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"file_id\":9}", "file_id: no file 9.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"entered\":\"pdf\"}", "entered: give file or typed.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"source_file_id\":8193}",
     "source_file_id: give a whole number from 1 to 8192.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"source_file_id\":6}", "source_file_id: no file 6.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":1}", "file_id: required.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":2,\"line_count\":0}",
     "statement_id: give only account and file_id with statement_id.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":2,\"entered\":\"typed\"}",
     "statement_id: give only account and file_id with statement_id.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"to_date\":\"2026-11-30\"}", "from_date: required.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\"}", "to_date: required.\n"},
    {"submit_bank_statement", "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}",
     "opening: required.\n"},
    {"submit_bank_statement",
     "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0}",
     "closing: required.\n"},
    {"submit_bank_statement",
     "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0}",
     "line_count: required.\n"},
    {"submit_bank_statement",
     "{\"account\":\"1\",\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0}",
     "to_date: must not be before from_date.\n"},
    {"submit_bank_statement",
     "{\"account\":\"1\",\"from_date\":\"2026-01-01\",\"to_date\":\"2027-02-05\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0}",
     "to_date: give at most 400 days from from_date.\n"},
    {"submit_bank_statement",
     "{\"account\":\"1\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0,\"entered\":\"file\"}",
     "md5: required with entered file.\n"},
    {"submit_bank_statement",
     "{\"account\":\"1\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0,\"entered\":\"typed\",\"md5\":\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5e\"}",
     "md5: not with entered typed.\n"},
};

static const refusal_row_t k_lines_rows[] = {
    {"submit_bank_lines", "{}", "statement_id: required.\n"},
    {"submit_bank_lines", "{\"account\":\"none\"}", "account: give an account label or id from accounts.\n"},
    {"submit_bank_lines", "{\"statement_id\":\"1\"}", "statement_id: give a whole number from 1 to 1024.\n"},
    {"submit_bank_lines", "{\"statement_id\":7}", "statement_id: no statement 7.\n"},
    {"submit_bank_lines", "{\"account\":\"wallet-eur\",\"statement_id\":1,\"lines\":[]}",
     "account: statement 1 belongs to pay-old.\n"},
    {"submit_bank_lines", "{\"statement_id\":1}", "lines: required.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[]}", "lines: give 1 to 50 lines.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":{}}", "lines: give 1 to 50 lines.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[1]}", "lines: give 1 to 50 lines.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"amount\":1}]}", "lines[0].booked_date: required.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"03.11.2026\"}]}",
     "lines[0].booked_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\"}]}",
     "lines[0].amount: required.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":0}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":-0.001}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":1000000.01}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2}]}",
     "lines[0].bank_ref: required.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {"submit_bank_lines",
     "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"a\\tb\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {"submit_bank_lines",
     "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":"
     "\"0123456789012345678901234567890123456\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {"submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"7\"}]}",
     "lines[0].seq: required.\n"},
};

static void check_rows(ctest_t *test, const refusal_row_t *rows, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        CHECK_EQ_STR(test, btfx_error(rows[position].tool, rows[position].arguments), rows[position].expected);
    }
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static bool world(void) {
    return btfx_open(btfx_local("2026-12-01", 10, 0)) &&
           btfx_account("pay-old", BANKBOOK_ACCOUNT_PAYMENT_INSTITUTION, BTFX_EUR, "LT123500010001234567",
                        "2025-03-01") == 1 &&
           btfx_account("wallet-eur", BANKBOOK_ACCOUNT_ACQUIRER_WALLET, BTFX_EUR, NULL, "2025-06-01") == 2 &&
           btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0) == 1 && btfx_files(5) == 5;
}

static const char *line_case(const char *extra) {
    snprintf(g_args, sizeof g_args, "{\"statement_id\":1,\"lines\":[%s%s}]}", k_line, extra);
    return g_args;
}

static const char *second_line_case(const char *extra) {
    snprintf(g_args, sizeof g_args, "{\"statement_id\":1,\"lines\":[%s},%s%s}]}", k_line, k_line, extra);
    return g_args;
}

static const char *expected(const char *field, const char *words) {
    snprintf(g_expected, sizeof g_expected, "lines[0].%s%s", field, words);
    return g_expected;
}

static void t_errors_common_to_every_tool(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, k_common_rows, sizeof k_common_rows / sizeof k_common_rows[0]);
    CHECK_EQ_STR(test,
                 btfx_error("list_bank_accounts", "{\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij"
                                                  "\xc3\xa9\xc3\xa9\":1}"),
                 "unknown argument: abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9.\n");
}

static void t_set_account_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, k_account_rows, sizeof k_account_rows / sizeof k_account_rows[0]);
}

static void t_submit_statement_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, k_statement_rows, sizeof k_statement_rows / sizeof k_statement_rows[0]);
}

static void t_submit_lines_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, k_lines_rows, sizeof k_lines_rows / sizeof k_lines_rows[0]);
}

static void t_line_field_errors_name_the_line(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test,
                 btfx_error("submit_bank_lines", "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\","
                                                 "\"amount\":1.5,\"bank_ref\":\"77\",\"seq\":0}]}"),
                 expected("seq", ": give a whole number from 1 to 65535.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"value_date\":\"x\"")), expected("value_date", k_day));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"balance_after\":1.001")),
                 expected("balance_after", ": give an amount with at most two decimals, at most 100000000 in size.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"kind\":\"card\"")),
                 expected("kind", ": give one of unknown, card_settlement, fee, transfer_in, transfer_out, "
                                  "own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, "
                                  "interest, refund or other.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"subtype\":65536")),
                 expected("subtype", ": give a whole number from 0 to 65535.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"rows\":0")),
                 expected("rows", ": give a whole number from 1 to 65535.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"night\":\"2026-11\"")), expected("night", k_day));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"name\":\"a\\nb\"")),
                 expected("name", ": give text without control characters.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"reference\":7")),
                 expected("reference", ": give text without control characters.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"party_account\":\"BG-12\"")),
                 expected("party_account", ": give 1 to 34 letters and digits; spaces are removed.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"party_account\":\"   \"")),
                 expected("party_account", ": give 1 to 34 letters and digits; spaces are removed.\n"));
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_line_combinations_come_after_the_fields(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"value_date\":\"2026-11-04\",\"night\":\"2026-11-02\"")),
                 expected("night", ": give either value_date or night.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"rows\":3,\"party_account\":\"x-\"")),
                 expected("party_account", ": give 1 to 34 letters and digits; spaces are removed.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"rows\":3")),
                 expected("night", ": required when rows is above 1.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"value_date\":\"2026-11-11\"")),
                 expected("value_date", ": give a day at most 7 days from booked_date.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", line_case(",\"night\":\"2026-10-26\"")),
                 expected("night", ": give a day at most 7 days from booked_date.\n"));
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", second_line_case(",\"rows\":2")),
                 "lines[1].night: required when rows is above 1.\n");
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_more_than_fifty_lines_are_refused(ctest_t *test) {
    size_t position, used;
    CHECK(test, world());
    used = (size_t)snprintf(g_args, sizeof g_args, "{\"statement_id\":1,\"lines\":[");
    for (position = 0; position < MANY_LINES; position++) {
        used += (size_t)snprintf(g_args + used, sizeof g_args - used, "%s%s}", position == 0 ? "" : ",", k_line);
    }
    snprintf(g_args + used, sizeof g_args - used, "]}");
    CHECK_EQ_STR(test, btfx_error("submit_bank_lines", g_args), "lines: give 1 to 50 lines.\n");
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

CTEST_SUITE("booktool_args", {"errors_common_to_every_tool", t_errors_common_to_every_tool},
            {"set_account_argument_errors_in_order", t_set_account_argument_errors_in_order},
            {"submit_statement_argument_errors_in_order", t_submit_statement_argument_errors_in_order},
            {"submit_lines_argument_errors_in_order", t_submit_lines_argument_errors_in_order},
            {"line_field_errors_name_the_line", t_line_field_errors_name_the_line},
            {"line_combinations_come_after_the_fields", t_line_combinations_come_after_the_fields},
            {"more_than_fifty_lines_are_refused", t_more_than_fifty_lines_are_refused})
