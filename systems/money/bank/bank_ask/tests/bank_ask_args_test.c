#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"

enum {
    CARD = BANK_ASK_TOOL_CARD_INCOME,
    WALLET = BANK_ASK_TOOL_WALLET,
    REQUEST = BANK_ASK_TOOL_REQUEST_PAYMENT,
    LIST = BANK_ASK_TOOL_LIST_REQUESTS,
    MARK = BANK_ASK_TOOL_MARK_PAID,
    CANCEL = BANK_ASK_TOOL_CANCEL_REQUEST
};

static const char date_rule[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";
static const char either_payee[] = "give either beneficiary_id or iban.";
static const char payee_rule[] = "beneficiary_id: give a beneficiary_id from get_wallet.";
static const char iban_rule[] =
    "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.";
static const char amount_rule[] = "amount: give euro from 0.01 to 100000 with at most two decimals.";
static const char reason_rule[] =
    "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).";
static const char due_rule[] = "due_date: give a date from today to 2027-12-01.";
static const char ids_rule[] = "invoice_ids: give 1 to 16 different invoice ids.";
static const char request_rule[] = "request_id: give a whole number from 1 to 2048.";

static char arguments[1024];
static char wanted[256];

static bool opened(void) {
    if (!bank_ask_bench_reset() || !bank_ask_bench_payee(bench_ice_id, bench_ice_iban, 0)) return false;
    bench_unread(1);
    return bank_ask_bench_preset();
}

static const char *expect(const char *name, const char *rule) {
    strcpy(wanted, name);
    strcat(wanted, rule);
    return wanted;
}

static const char *request_with(const char *pairs) {
    strcpy(arguments, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":12,\"reason\":\"Ice\",\"due_date\":\"2026-12-05\"");
    strcat(arguments, pairs);
    strcat(arguments, "}");
    return arguments;
}

static const char *reason_of(size_t bytes) {
    strcpy(arguments, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"due_date\":\"2026-12-05\",\"reason\":\"");
    size_t start = strlen(arguments);
    memset(arguments + start, 'r', bytes);
    arguments[start + bytes] = 0;
    strcat(arguments, "\"}");
    return arguments;
}

static bool says_unavailable(const bench_book *book, uint16_t tool) {
    static const char text[] = "the bank tools are not available.";
    size_t fixed = tool < REQUEST ? sizeof(bank_answered_card) : sizeof(bank_answered_requests);
    if (book->reserved_bytes != fixed + sizeof text - 1u) return false;
    return memcmp(book->bytes + fixed, text, sizeof text - 1u) == 0;
}

static bool sent_request(void) {
    return bank_ask_bench_outputs() == 1u && bank_ask_bench_output_kind(0) == BANK_PAYREQ_REQUEST;
}

static void t_every_tool_refuses_a_non_object_and_an_unknown_argument(ctest_t *test) {
    CHECK(test, opened());
    for (uint16_t tool = 0; tool < BANK_TOOLS; tool++) {
        CHECK(test, bank_ask_bench_broken(tool, "[]"));
        CHECK(test, bank_ask_bench_broken(tool, "\"x\""));
        CHECK(test, bank_ask_bench_refused(tool, "{\"action\":\"x\"}", "unknown argument: action."));
        CHECK(test, bank_ask_bench_refused(tool, "{\"nights\":1,\"date\":5}", "unknown argument: nights."));
    }
}

static void t_an_unknown_name_is_cut_to_64_bytes_on_a_character_boundary(ctest_t *test) {
    CHECK(test, opened());
    strcpy(arguments, "{\"");
    memset(arguments + 2, 'a', 63);
    strcpy(arguments + 65, "\xd0\x96tail\":1}");
    strcpy(wanted, "unknown argument: ");
    memset(wanted + 18, 'a', 63);
    strcpy(wanted + 81, ".");
    CHECK(test, bank_ask_bench_refused(WALLET, arguments, wanted));
}

static void card_range_then_offset(ctest_t *test) {
    bank_answered_card read = {.outcome = BANK_OUTCOME_READ};
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":\"2026-11-28\",\"to_date\":\"2026-11-29\"}",
                              "date: give either date or from_date and to_date."));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"from_date\":\"2026-11-10\",\"to_date\":\"2026-11-09\"}",
                              "to_date: must not be before from_date."));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}",
                              "to_date: give at most 62 nights from from_date."));
    read.from_day = bank_ask_bench_day("2026-01-01");
    read.to_day = bank_ask_bench_day("2026-03-03");
    CHECK(test, bench_card_is(CARD, "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}", &read));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":\"2026-11-28\",\"offset\":1025}",
                              "offset: give a whole number from 0 to 1024."));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"offset\":1.5}", "offset: give a whole number from 0 to 1024."));
}

static void t_card_income_checks_dates_then_the_range_then_offset(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":\"2026-13-01\",\"offset\":-1}", expect("date", date_rule)));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"date\":\"1999-12-31\"}", expect("date", date_rule)));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"from_date\":5}", expect("from_date", date_rule)));
    CHECK(test, bank_ask_bench_refused(CARD, "{\"to_date\":\"2100-01-01\"}", expect("to_date", date_rule)));
    card_range_then_offset(test);
}

static void t_wallet_checks_the_flag_and_the_dates(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(WALLET, "{\"include_archived\":\"yes\"}", "include_archived: give true or false."));
    CHECK(test, bank_ask_bench_refused(WALLET, "{\"include_archived\":1}", "include_archived: give true or false."));
    CHECK(test, bank_ask_bench_refused(WALLET, "{\"from_date\":\"30.11.2026\"}", expect("from_date", date_rule)));
    CHECK(test, bank_ask_bench_refused(WALLET, "{\"from_date\":\"2026-11-10\",\"to_date\":\"2026-11-01\"}",
                              "to_date: must not be before from_date."));
}

static void request_iban_checks(ctest_t *test) {
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345679\"}", iban_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP1234101234567812345678901234\"}", iban_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"bg95 exmp 1234 1012 3456 78\"}", "amount: required."));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"beneficiary_id\":\"3B1F0C2E8A474D55B0C12E3F4A5B6C7D\"}",
                              "amount: required."));
}

static void t_request_payment_checks_the_beneficiary_first(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(REQUEST, "{}", either_payee));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"amount\":-1}", either_payee));
    CHECK(test, bank_ask_bench_refused(REQUEST, request_with(",\"beneficiary_id\":\"x\""), either_payee));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"beneficiary_id\":\"not an id\"}", payee_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"beneficiary_id\":\"9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f\"}", payee_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"beneficiary_id\":7}", payee_rule));
    request_iban_checks(test);
}

static void t_request_payment_checks_amount_reason_and_due_date(ctest_t *test) {
    static const char *const bad_amounts[] = {"0", "0.001", "100000.01", "\"12\"", "-5", "1e2", "true"};
    CHECK(test, opened());
    for (size_t index = 0; index < sizeof bad_amounts / sizeof bad_amounts[0]; index++) {
        strcpy(arguments, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":");
        strcat(arguments, bad_amounts[index]);
        strcat(arguments, "}");
        CHECK(test, bank_ask_bench_refused(REQUEST, arguments, amount_rule));
    }
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":100000}", "reason: required."));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"\"}", reason_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\\nb\"}",
                              reason_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\"}",
                              "due_date: required."));
}

static void t_reason_length_is_counted_in_bytes(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(REQUEST, reason_of(141), reason_rule));
    CHECK_EQ_U64(test, bank_ask_bench_ask(REQUEST, reason_of(140)), EVTEST_OK);
    CHECK(test, sent_request());
}

static void t_due_date_runs_from_today_to_a_year_ahead(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2026-11-29\"}", due_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"2027-12-02\"}", due_rule));
    CHECK(test, bank_ask_bench_refused(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                       "\"due_date\":\"tomorrow\"}", expect("due_date", date_rule)));
    CHECK_EQ_U64(test, bank_ask_bench_ask(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                          "\"due_date\":\"2027-12-01\"}"), EVTEST_OK);
    CHECK(test, sent_request());
    CHECK_EQ_U64(test, bank_ask_bench_ask(REQUEST, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\","
                                          "\"due_date\":\"2026-11-30\"}"), EVTEST_OK);
    CHECK(test, sent_request());
}

static void t_invoice_ids_are_one_to_sixteen_different_existing_ids(ctest_t *test) {
    static const char *const bad_lists[] = {
        ",\"invoice_ids\":[]",      ",\"invoice_ids\":[0]",   ",\"invoice_ids\":[1,1]",
        ",\"invoice_ids\":\"1\"",   ",\"invoice_ids\":[1.5]", ",\"invoice_ids\":[-1]",
        ",\"invoice_ids\":[\"1\"]", ",\"invoice_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]"};
    CHECK(test, opened());
    for (size_t index = 0; index < sizeof bad_lists / sizeof bad_lists[0]; index++) {
        CHECK(test, bank_ask_bench_refused(REQUEST, request_with(bad_lists[index]), ids_rule));
    }
    CHECK(test, bank_ask_bench_refused(REQUEST, request_with(",\"invoice_ids\":[1,99]"), "invoice_ids: no invoice 99."));
    CHECK(test, bank_ask_bench_refused(REQUEST, request_with(",\"invoice_ids\":[1234567890]"), ids_rule));
}

static void t_list_checks_status_request_and_offset(ctest_t *test) {
    bank_answered_requests read = {.outcome = BANK_OUTCOME_READ, .status = BANK_LIST_OPEN, .offset = 2048};
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(LIST, "{\"status\":\"closed\"}", "status: give open, paid, cancelled or all."));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"status\":1}", "status: give open, paid, cancelled or all."));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":0}", request_rule));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":2049}", request_rule));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":\"1\"}", request_rule));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"request_id\":5}", "request_id: no request 5."));
    CHECK(test, bank_ask_bench_refused(LIST, "{\"offset\":2049}", "offset: give a whole number from 0 to 2048."));
    CHECK(test, bench_requests_is(LIST, "{\"offset\":2048}", &read, ""));
}

static void mark_paid_date_checks(ctest_t *test) {
    bank_ask_bench_request(1, MONEY_BANK_REQUESTED, 0);
    CHECK(test, bank_ask_bench_preset());
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"x\"}", expect("paid_date", date_rule)));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"2026-12-01\"}",
                              "paid_date: give a date from 2025-11-29 to today."));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1,\"paid_date\":\"2025-11-28\"}",
                              "paid_date: give a date from 2025-11-29 to today."));
    CHECK(test, bench_mark_is("{\"request_id\":1,\"paid_date\":\"2025-11-29\"}", 1, bank_ask_bench_day("2025-11-29")));
}

static void t_mark_and_cancel_check_the_request_then_the_date(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, bank_ask_bench_refused(MARK, "{}", "request_id: required."));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"paid_date\":\"x\"}", "request_id: required."));
    CHECK(test, bank_ask_bench_refused(MARK, "{\"request_id\":1}", "request_id: no request 1."));
    CHECK(test, bank_ask_bench_refused(CANCEL, "{}", "request_id: required."));
    CHECK(test, bank_ask_bench_refused(CANCEL, "{\"request_id\":-3}", request_rule));
    CHECK(test, bank_ask_bench_refused(CANCEL, "{\"request_id\":1,\"paid_date\":\"2026-11-30\"}", "unknown argument: paid_date."));
    mark_paid_date_checks(test);
}

static void t_every_tool_says_when_a_slice_is_missing(ctest_t *test) {
    static bench_book book;
    call_request call;
    bench_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2, .scratch_bytes = sizeof(bank_ask_scratch),
                         .time_us = bank_ask_bench_now()};
    CHECK(test, opened());
    for (uint16_t tool = 0; tool < BANK_TOOLS; tool++) {
        call = bank_ask_bench_call(tool, 2);
        book.without_state = true;
        bank_ask_bench_direct(&scene, &call, &book);
        CHECK_EQ_U64(test, book.commits, 1);
        CHECK_EQ_U64(test, book.reserved_kind, tool < REQUEST ? BANK_ANSWERED_CARD : BANK_ANSWERED_REQUESTS);
        CHECK(test, says_unavailable(&book, tool));
    }
    book.without_state = false;
    call = bank_ask_bench_call(LIST, 2);
    bank_ask_bench_direct(&scene, &call, &book);
    CHECK_EQ_U64(test, book.commits, 1);
    CHECK(test, !says_unavailable(&book, LIST));
}

CTEST_SUITE("bank_ask_args",
            {"every_tool_refuses_a_non_object_and_an_unknown_argument",
             t_every_tool_refuses_a_non_object_and_an_unknown_argument},
            {"an_unknown_name_is_cut_to_64_bytes_on_a_character_boundary",
             t_an_unknown_name_is_cut_to_64_bytes_on_a_character_boundary},
            {"card_income_checks_dates_then_the_range_then_offset", t_card_income_checks_dates_then_the_range_then_offset},
            {"wallet_checks_the_flag_and_the_dates", t_wallet_checks_the_flag_and_the_dates},
            {"request_payment_checks_the_beneficiary_first", t_request_payment_checks_the_beneficiary_first},
            {"request_payment_checks_amount_reason_and_due_date", t_request_payment_checks_amount_reason_and_due_date},
            {"reason_length_is_counted_in_bytes", t_reason_length_is_counted_in_bytes},
            {"due_date_runs_from_today_to_a_year_ahead", t_due_date_runs_from_today_to_a_year_ahead},
            {"invoice_ids_are_one_to_sixteen_different_existing_ids",
             t_invoice_ids_are_one_to_sixteen_different_existing_ids},
            {"list_checks_status_request_and_offset", t_list_checks_status_request_and_offset},
            {"mark_and_cancel_check_the_request_then_the_date", t_mark_and_cancel_check_the_request_then_the_date},
            {"every_tool_says_when_a_slice_is_missing", t_every_tool_says_when_a_slice_is_missing})
