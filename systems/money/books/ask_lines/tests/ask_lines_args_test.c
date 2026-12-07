#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

enum { ARGS_BYTES = 8192, MANY_LINES = 51 };

enum {
    ACCOUNTS = ASK_LINES_TOOL_ACCOUNTS,
    SET = ASK_LINES_TOOL_SET_ACCOUNT,
    STATEMENT = ASK_LINES_TOOL_SUBMIT_STATEMENT,
    LINES = ASK_LINES_TOOL_SUBMIT_LINES
};

typedef struct refusal_row {
    uint16_t tool;
    const char *arguments;
    const char *expected;
} refusal_row;

static const char day_words[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char first_line[] = "{\"booked_date\":\"2026-11-03\",\"amount\":1.5,\"bank_ref\":\"77\",\"seq\":1";

static char built[ARGS_BYTES];
static char wanted[ARGS_BYTES];

static const refusal_row common_rows[] = {
    {ACCOUNTS, "[]", NULL},
    {SET, "\"x\"", NULL},
    {STATEMENT, "7", NULL},
    {LINES, "[1]", NULL},
    {ACCOUNTS, "{\"month\":\"2026-11\",\"bogus\":1}", "unknown argument: bogus.\n"},
    {ACCOUNTS, "{\"action\":\"accounts\"}", "unknown argument: action.\n"},
    {SET, "{\"label\":\"new\",\"line\\u0007\":1}", "unknown argument: line?.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"amount\":1,\"note\":2}]}", "unknown argument: lines[0].note.\n"},
    {ACCOUNTS, "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM.\n"},
    {ACCOUNTS, "{\"month\":\"1999-12\"}", "month: give a month as YYYY-MM.\n"},
    {ACCOUNTS, "{\"month\":202611}", "month: give a month as YYYY-MM.\n"},
};

static const refusal_row account_rows[] = {
    {SET, "{\"account\":\"nope\"}", "account: give an account label or id from accounts.\n"},
    {SET, "{\"account\":\"3\"}", "account: give an account label or id from accounts.\n"},
    {SET, "{\"account\":1}", "account: give an account label or id from accounts.\n"},
    {SET, "{\"account\":\"\"}", "account: give an account label or id from accounts.\n"},
    {SET, "{\"label\":\"Bank\",\"kind\":\"x\"}",
     "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {SET, "{\"label\":\"1bank\"}", "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {SET, "{\"label\":\"abcdefghijklmnopqrstu\"}",
     "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.\n"},
    {SET, "{\"label\":\"ok\",\"kind\":\"bank account\"}", "kind: give bank, payment_institution, acquirer_wallet or other.\n"},
    {SET, "{\"currency\":\"eur\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {SET, "{\"iban\":\"BG18 XMPL 9155\"}", "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {SET, "{\"iban\":\"BG18-XMPL-9155-0123-4567-89\"}", "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {SET, "{\"iban\":\"BG18XMPL91550123456789012345678901234\"}",
     "iban: give 15 to 34 letters and digits; spaces are removed.\n"},
    {SET, "{\"closed_date\":\"soon\"}", "closed_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {SET, "{\"opened_date\":\"2026-02-30\"}", "opened_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {SET, "{\"kind\":\"bank\"}", "label: required.\n"},
    {SET, "{\"label\":\"new-bank\"}", "kind: required.\n"},
    {SET, "{\"label\":\"new-bank\",\"kind\":\"bank\"}", "currency: required.\n"},
    {SET, "{\"label\":\"new-bank\",\"kind\":\"bank\",\"currency\":\"BGN\"}", "opened_date: required.\n"},
    {SET, "{\"account\":\"pay-old\"}", "account: give label, opened_date or closed_date to change.\n"},
    {SET, "{\"account\":\"pay-old\",\"kind\":\"bank\",\"currency\":\"BGN\"}",
     "account: give label, opened_date or closed_date to change.\n"},
};

static const refusal_row statement_rows[] = {
    {STATEMENT, "{}", "account: required.\n"},
    {STATEMENT, "{\"account\":\"zzz\",\"statement_id\":0}", "account: give an account label or id from accounts.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":0}", "statement_id: give a whole number from 1 to 1024.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":1025}", "statement_id: give a whole number from 1 to 1024.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":99}", "statement_id: no statement 99.\n"},
    {STATEMENT, "{\"account\":\"wallet-eur\",\"statement_id\":1,\"file_id\":2}", "statement_id: no statement 1.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"from_date\":\"2026-11-31\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"to_date\":\"2100-01-01\"}",
     "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"opening\":1.234}",
     "opening: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"closing\":-100000000.01}",
     "closing: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"closing\":1e3}",
     "closing: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"line_count\":8193}", "line_count: give a whole number from 0 to 8192.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"line_count\":-1}", "line_count: give a whole number from 0 to 8192.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"md5\":\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5g\"}", "md5: give 32 hex digits.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"file_id\":0}", "file_id: give a whole number from 1 to 8192.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"file_id\":9}", "file_id: no file 9.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"entered\":\"pdf\"}", "entered: give file or typed.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"source_file_id\":8193}", "source_file_id: give a whole number from 1 to 8192.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"source_file_id\":6}", "source_file_id: no file 6.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":1}", "file_id: required.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":2,\"line_count\":0}",
     "statement_id: give only account and file_id with statement_id.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"statement_id\":1,\"file_id\":2,\"entered\":\"typed\"}",
     "statement_id: give only account and file_id with statement_id.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"to_date\":\"2026-11-30\"}", "from_date: required.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\"}", "to_date: required.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\"}", "opening: required.\n"},
    {STATEMENT, "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0}",
     "closing: required.\n"},
    {STATEMENT,
     "{\"account\":\"pay-old\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0}",
     "line_count: required.\n"},
    {STATEMENT,
     "{\"account\":\"1\",\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0}",
     "to_date: must not be before from_date.\n"},
    {STATEMENT,
     "{\"account\":\"1\",\"from_date\":\"2026-01-01\",\"to_date\":\"2027-02-05\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0}",
     "to_date: give at most 400 days from from_date.\n"},
    {STATEMENT,
     "{\"account\":\"1\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0,\"entered\":\"file\"}",
     "md5: required with entered file.\n"},
    {STATEMENT,
     "{\"account\":\"1\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"closing\":0,"
     "\"line_count\":0,\"entered\":\"typed\",\"md5\":\"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5e\"}",
     "md5: not with entered typed.\n"},
};

static const refusal_row lines_rows[] = {
    {LINES, "{}", "statement_id: required.\n"},
    {LINES, "{\"account\":\"none\"}", "account: give an account label or id from accounts.\n"},
    {LINES, "{\"statement_id\":\"1\"}", "statement_id: give a whole number from 1 to 1024.\n"},
    {LINES, "{\"statement_id\":7}", "statement_id: no statement 7.\n"},
    {LINES, "{\"account\":\"wallet-eur\",\"statement_id\":1,\"lines\":[]}", "account: statement 1 belongs to pay-old.\n"},
    {LINES, "{\"statement_id\":1}", "lines: required.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[]}", "lines: give 1 to 50 lines.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":{}}", "lines: give 1 to 50 lines.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[1]}", "lines: give 1 to 50 lines.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"amount\":1}]}", "lines[0].booked_date: required.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"03.11.2026\"}]}",
     "lines[0].booked_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\"}]}", "lines[0].amount: required.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":0}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":-0.001}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":1000000.01}]}",
     "lines[0].amount: give an amount with at most two decimals, not 0, at most 1000000 in size.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2}]}", "lines[0].bank_ref: required.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"a\\tb\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {LINES,
     "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":"
     "\"0123456789012345678901234567890123456\"}]}",
     "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.\n"},
    {LINES, "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":2,\"bank_ref\":\"7\"}]}",
     "lines[0].seq: required.\n"},
};

typedef struct state_refusal_row {
    const char *arguments;
    uint8_t reason;
    uint8_t refusal;
    uint8_t subject;
    uint8_t account;
    const char *label;
} state_refusal_row;

static const state_refusal_row state_refusal_rows[] = {
    {"{\"account\":\"pay-old\",\"label\":\"pay\",\"kind\":\"bank\"}", BOOKS_BANKBOOK_REJECT_FIXED, 0, 1, 1, NULL},
    {"{\"account\":\"1\",\"label\":\"pay\",\"currency\":\"BGN\"}", BOOKS_BANKBOOK_REJECT_FIXED, 0, 1, 1, NULL},
    {"{\"account\":\"pay-old\",\"label\":\"pay\",\"iban\":\"LT123500010001234568\"}", BOOKS_BANKBOOK_REJECT_FIXED, 0,
     1, 1, NULL},
    {"{\"account\":\"wallet-eur\",\"label\":\"pay\",\"iban\":\"BG18XMPL91550123456789\"}", BOOKS_BANKBOOK_REJECT_FIXED,
     0, 2, 2, NULL},
    {"{\"account\":\"wallet-eur\",\"label\":\"pay-old\"}", 0, ASK_LINES_REFUSAL_LABEL_TAKEN, 1, 2, "pay-old"},
    {"{\"label\":\"wallet-eur\",\"kind\":\"other\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\"}", 0,
     ASK_LINES_REFUSAL_LABEL_TAKEN, 2, 0, "wallet-eur"},
};

static bool state_refusal_holds(const state_refusal_row *row) {
    books_answered answered = {.outcome = BOOKS_OUTCOME_REFUSED, .reason = row->reason, .refusal = row->refusal,
                               .subject = row->subject, .account = row->account,
                               .added = (uint8_t)(row->account == 0u ? 1u : 0u)};
    return ask_lines_bench_answered(SET, row->arguments, &answered, row->label);
}

static bool world(void) {
    bench_account_seed pay = {"pay-old", "LT123500010001234567", BOOKS_ACCOUNT_PAYMENT_INSTITUTION, 0, BENCH_EUR,
                              ask_lines_bench_day("2025-03-01")};
    bench_account_seed wallet = {"wallet-eur", NULL, BOOKS_ACCOUNT_ACQUIRER_WALLET, 0, BENCH_EUR, ask_lines_bench_day("2025-06-01")};
    if (!ask_lines_bench_start() || ask_lines_bench_account(&pay) != 1 || ask_lines_bench_account(&wallet) != 2) return false;
    ask_lines_bench_files(5);
    return ask_lines_bench_statement(1, "2026-11-01", "2026-11-30") == 1;
}

static void check_rows(ctest_t *test, const refusal_row *rows, size_t count) {
    for (size_t position = 0; position < count; position++) {
        const refusal_row *row = &rows[position];
        bool held = row->expected == NULL ? ask_lines_bench_broken(row->tool, row->arguments)
                                          : ask_lines_bench_refused(row->tool, row->arguments, row->expected);
        if (!held) fprintf(stderr, "row %zu: %s\n", position, row->arguments);
        CHECK(test, held);
    }
}

static bool line_refused(const char *extra, const char *field, const char *words) {
    snprintf(built, sizeof built, "{\"statement_id\":1,\"lines\":[%s%s}]}", first_line, extra);
    snprintf(wanted, sizeof wanted, "lines[0].%s%s", field, words);
    return ask_lines_bench_refused(LINES, built, wanted);
}

static void t_errors_common_to_every_tool(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, common_rows, sizeof common_rows / sizeof common_rows[0]);
    CHECK(test, ask_lines_bench_refused(ACCOUNTS,
                              "{\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9\xc3\xa9\":1}",
                              "unknown argument: abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9.\n"));
}

static void t_set_account_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, account_rows, sizeof account_rows / sizeof account_rows[0]);
    for (size_t position = 0; position < sizeof state_refusal_rows / sizeof state_refusal_rows[0]; position++) {
        CHECK(test, state_refusal_holds(&state_refusal_rows[position]));
    }
}

static void t_submit_statement_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, statement_rows, sizeof statement_rows / sizeof statement_rows[0]);
}

static void t_submit_lines_argument_errors_in_order(ctest_t *test) {
    CHECK(test, world());
    check_rows(test, lines_rows, sizeof lines_rows / sizeof lines_rows[0]);
}

static void check_late_line_fields(ctest_t *test) {
    CHECK(test, line_refused(",\"kind\":\"card\"", "kind",
                             ": give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, "
                             "payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or "
                             "other.\n"));
    CHECK(test, line_refused(",\"subtype\":65536", "subtype", ": give a whole number from 0 to 65535.\n"));
    CHECK(test, line_refused(",\"rows\":0", "rows", ": give a whole number from 1 to 65535.\n"));
    CHECK(test, line_refused(",\"night\":\"2026-11\"", "night", day_words));
    CHECK(test, line_refused(",\"name\":\"a\\nb\"", "name", ": give text without control characters.\n"));
    CHECK(test, line_refused(",\"reference\":7", "reference", ": give text without control characters.\n"));
    CHECK(test, line_refused(",\"party_account\":\"BG-12\"", "party_account",
                             ": give 1 to 34 letters and digits; spaces are removed.\n"));
    CHECK(test, line_refused(",\"party_account\":\"   \"", "party_account",
                             ": give 1 to 34 letters and digits; spaces are removed.\n"));
}

static void t_line_field_errors_name_the_line(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ask_lines_bench_refused(LINES,
                              "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"amount\":1.5,"
                              "\"bank_ref\":\"77\",\"seq\":0}]}",
                              "lines[0].seq: give a whole number from 1 to 65535.\n"));
    CHECK(test, line_refused(",\"value_date\":\"x\"", "value_date", day_words));
    CHECK(test, line_refused(",\"balance_after\":1.001", "balance_after",
                             ": give an amount with at most two decimals, at most 100000000 in size.\n"));
    check_late_line_fields(test);
}

static void t_line_combinations_come_after_the_fields(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, line_refused(",\"value_date\":\"2026-11-04\",\"night\":\"2026-11-02\"", "night",
                             ": give either value_date or night.\n"));
    CHECK(test, line_refused(",\"rows\":3,\"party_account\":\"x-\"", "party_account",
                             ": give 1 to 34 letters and digits; spaces are removed.\n"));
    CHECK(test, line_refused(",\"rows\":3", "night", ": required when rows is above 1.\n"));
    CHECK(test, line_refused(",\"value_date\":\"2026-11-11\"", "value_date", ": give a day at most 7 days from booked_date.\n"));
    CHECK(test, line_refused(",\"night\":\"2026-10-26\"", "night", ": give a day at most 7 days from booked_date.\n"));
    snprintf(built, sizeof built, "{\"statement_id\":1,\"lines\":[%s},%s,\"rows\":2}]}", first_line, first_line);
    CHECK(test, ask_lines_bench_refused(LINES, built, "lines[1].night: required when rows is above 1.\n"));
}

static void t_more_than_fifty_lines_are_refused(ctest_t *test) {
    size_t used = 0;
    CHECK(test, world());
    used = (size_t)snprintf(built, sizeof built, "{\"statement_id\":1,\"lines\":[");
    for (size_t position = 0; position < MANY_LINES; position++) {
        used += (size_t)snprintf(built + used, sizeof built - used, "%s%s}", position == 0 ? "" : ",", first_line);
    }
    snprintf(built + used, sizeof built - used, "]}");
    CHECK(test, ask_lines_bench_refused(LINES, built, "lines: give 1 to 50 lines.\n"));
}

CTEST_SUITE("ask_lines_args", {"errors_common_to_every_tool", t_errors_common_to_every_tool},
            {"set_account_argument_errors_in_order", t_set_account_argument_errors_in_order},
            {"submit_statement_argument_errors_in_order", t_submit_statement_argument_errors_in_order},
            {"submit_lines_argument_errors_in_order", t_submit_lines_argument_errors_in_order},
            {"line_field_errors_name_the_line", t_line_field_errors_name_the_line},
            {"line_combinations_come_after_the_fields", t_line_combinations_come_after_the_fields},
            {"more_than_fifty_lines_are_refused", t_more_than_fifty_lines_are_refused})
