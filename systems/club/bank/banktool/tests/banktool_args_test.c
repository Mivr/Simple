#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

static const char *const all_tools[] = {"get_card_income",       "get_wallet",        "request_payment",
                                        "list_payment_requests", "mark_payment_paid", "cancel_payment_request"};

static const char date_rule[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n";
static const char either_payee[] = "give either beneficiary_id or iban.\n";
static const char payee_rule[] = "beneficiary_id: give a beneficiary_id from get_wallet.\n";
static const char iban_rule[] =
    "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.\n";
static const char amount_rule[] = "amount: give euro from 0.01 to 100000 with at most two decimals.\n";
static const char reason_rule[] =
    "reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).\n";
static const char due_rule[] = "due_date: give a date from today to 2027-12-01.\n";
static const char ids_rule[] = "invoice_ids: give 1 to 16 different invoice ids.\n";
static const char request_rule[] = "request_id: give a whole number from 1 to 2048.\n";

static char g_args[1024];
static char g_expected[256];

static bool opened(void) {
    if (!bkfx_open(bkfx_local("2026-11-30", 14, 30))) return false;
    if (!bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false)) return false;
    return bkfx_unread_invoice(1) == 1;
}

static const char *expect(const char *name, const char *rule) {
    strcpy(g_expected, name);
    strcat(g_expected, rule);
    return g_expected;
}

static const char *request_with(const char *pairs) {
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":12,\"reason\":\"Ice\",\"due_date\":\"2026-12-05\"");
    strcat(g_args, pairs);
    strcat(g_args, "}");
    return g_args;
}

static void t_every_tool_refuses_a_non_object_and_an_unknown_argument(ctest_t *t) {
    size_t position;
    CHECK(t, opened());
    for (position = 0; position < sizeof all_tools / sizeof all_tools[0]; position++) {
        CHECK_EQ_STR(t, bkfx_error(all_tools[position], "[]"), "arguments: give a JSON object.\n");
        CHECK_EQ_STR(t, bkfx_error(all_tools[position], "\"x\""), "arguments: give a JSON object.\n");
        CHECK_EQ_STR(t, bkfx_error(all_tools[position], "{\"action\":\"x\"}"), "unknown argument: action.\n");
        CHECK_EQ_STR(t, bkfx_error(all_tools[position], "{\"nights\":1,\"date\":5}"), "unknown argument: nights.\n");
    }
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_an_unknown_name_is_cut_to_64_bytes_on_a_character_boundary(ctest_t *t) {
    CHECK(t, opened());
    strcpy(g_args, "{\"");
    memset(g_args + 2, 'a', 63);
    strcpy(g_args + 65, "\xd0\x96tail\":1}");
    strcpy(g_expected, "unknown argument: ");
    memset(g_expected + 18, 'a', 63);
    strcpy(g_expected + 81, ".\n");
    CHECK_EQ_STR(t, bkfx_error("get_wallet", g_args), g_expected);
}

static void t_card_income_checks_dates_then_the_range_then_offset(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"date\":\"2026-13-01\",\"offset\":-1}"), expect("date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"date\":\"1999-12-31\"}"), expect("date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"from_date\":5}"), expect("from_date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"to_date\":\"2100-01-01\"}"), expect("to_date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"date\":\"2026-11-28\",\"to_date\":\"2026-11-29\"}"),
                 "date: give either date or from_date and to_date.\n");
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"from_date\":\"2026-11-10\",\"to_date\":\"2026-11-09\"}"),
                 "to_date: must not be before from_date.\n");
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-04\"}"),
                 "to_date: give at most 62 nights from from_date.\n");
    CHECK(t, strncmp(bkfx_ok("get_card_income", "{\"from_date\":\"2026-01-01\",\"to_date\":\"2026-03-03\"}"),
                     "No card income from 2026-01-01 to 2026-03-03.", 44) == 0);
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"date\":\"2026-11-28\",\"offset\":1025}"),
                 "offset: give a whole number from 0 to 1024.\n");
    CHECK_EQ_STR(t, bkfx_error("get_card_income", "{\"offset\":1.5}"), "offset: give a whole number from 0 to 1024.\n");
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_wallet_checks_the_flag_and_the_dates(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_STR(t, bkfx_error("get_wallet", "{\"include_archived\":\"yes\"}"), "include_archived: give true or false.\n");
    CHECK_EQ_STR(t, bkfx_error("get_wallet", "{\"include_archived\":1}"), "include_archived: give true or false.\n");
    CHECK_EQ_STR(t, bkfx_error("get_wallet", "{\"from_date\":\"30.11.2026\"}"), expect("from_date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("get_wallet", "{\"from_date\":\"2026-11-10\",\"to_date\":\"2026-11-01\"}"),
                 "to_date: must not be before from_date.\n");
}

static void t_request_payment_checks_the_beneficiary_first(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{}"), either_payee);
    CHECK_EQ_STR(t, bkfx_error("request_payment", NULL), either_payee);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"amount\":-1}"), either_payee);
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_with(",\"beneficiary_id\":\"x\"")), either_payee);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"beneficiary_id\":\"not an id\"}"), payee_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"beneficiary_id\":\"9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f\"}"),
                 payee_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"beneficiary_id\":7}"), payee_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"BG95EXMP12341012345679\"}"), iban_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"BG95EXMP1234101234567812345678901234\"}"), iban_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"bg95 exmp 1234 1012 3456 78\"}"), "amount: required.\n");
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"beneficiary_id\":\"3B1F0C2E8A474D55B0C12E3F4A5B6C7D\"}"),
                 "amount: required.\n");
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_request_payment_checks_amount_reason_and_due_date(ctest_t *t) {
    static const char *const bad_amounts[] = {"0", "0.001", "100000.01", "\"12\"", "-5", "1e2", "true"};
    size_t position;
    CHECK(t, opened());
    for (position = 0; position < sizeof bad_amounts / sizeof bad_amounts[0]; position++) {
        strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":");
        strcat(g_args, bad_amounts[position]);
        strcat(g_args, "}");
        CHECK_EQ_STR(t, bkfx_error("request_payment", g_args), amount_rule);
    }
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":100000}"),
                 "reason: required.\n");
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"\"}"),
                 reason_rule);
    CHECK_EQ_STR(t,
                 bkfx_error("request_payment", "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\\nb\"}"),
                 reason_rule);
    CHECK_EQ_STR(t, bkfx_error("request_payment", "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\"}"),
                 "due_date: required.\n");
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_reason_length_is_counted_in_bytes(ctest_t *t) {
    char reason[160];
    CHECK(t, opened());
    memset(reason, 'r', 141);
    reason[141] = 0;
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"due_date\":\"2026-12-05\",\"reason\":\"");
    strcat(g_args, reason);
    strcat(g_args, "\"}");
    CHECK_EQ_STR(t, bkfx_error("request_payment", g_args), reason_rule);
    reason[140] = 0;
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"due_date\":\"2026-12-05\",\"reason\":\"");
    strcat(g_args, reason);
    strcat(g_args, "\"}");
    CHECK(t, strncmp(bkfx_ok("request_payment", g_args), "Requested payment 1;", 20) == 0);
}

static void t_due_date_runs_from_today_to_a_year_ahead(ctest_t *t) {
    CHECK(t, opened());
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"2026-11-29\"}");
    CHECK_EQ_STR(t, bkfx_error("request_payment", g_args), due_rule);
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"2027-12-02\"}");
    CHECK_EQ_STR(t, bkfx_error("request_payment", g_args), due_rule);
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"tomorrow\"}");
    CHECK_EQ_STR(t, bkfx_error("request_payment", g_args), expect("due_date", date_rule));
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"2027-12-01\"}");
    CHECK(t, strncmp(bkfx_ok("request_payment", g_args), "Requested payment 1;", 20) == 0);
    strcpy(g_args, "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":1,\"reason\":\"a\",\"due_date\":\"2026-11-30\"}");
    CHECK(t, strncmp(bkfx_ok("request_payment", g_args), "Requested payment 2;", 20) == 0);
}

static void t_invoice_ids_are_one_to_sixteen_different_existing_ids(ctest_t *t) {
    static const char *const bad_lists[] = {
        ",\"invoice_ids\":[]",      ",\"invoice_ids\":[0]",   ",\"invoice_ids\":[1,1]",
        ",\"invoice_ids\":\"1\"",   ",\"invoice_ids\":[1.5]", ",\"invoice_ids\":[-1]",
        ",\"invoice_ids\":[\"1\"]", ",\"invoice_ids\":[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17]"};
    size_t position;
    CHECK(t, opened());
    for (position = 0; position < sizeof bad_lists / sizeof bad_lists[0]; position++) {
        CHECK_EQ_STR(t, bkfx_error("request_payment", request_with(bad_lists[position])), ids_rule);
    }
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_with(",\"invoice_ids\":[1,99]")),
                 "invoice_ids: no invoice 99.\n");
    CHECK_EQ_STR(t, bkfx_error("request_payment", request_with(",\"invoice_ids\":[1234567890]")), ids_rule);
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

static void t_list_checks_status_request_and_offset(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"status\":\"closed\"}"),
                 "status: give open, paid, cancelled or all.\n");
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"status\":1}"), "status: give open, paid, cancelled or all.\n");
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"request_id\":0}"), request_rule);
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"request_id\":2049}"), request_rule);
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"request_id\":\"1\"}"), request_rule);
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"request_id\":5}"), "request_id: no request 5.\n");
    CHECK_EQ_STR(t, bkfx_error("list_payment_requests", "{\"offset\":2049}"),
                 "offset: give a whole number from 0 to 2048.\n");
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{\"offset\":2048}"), "No open payment requests.\n");
}

static void t_mark_and_cancel_check_the_request_then_the_date(ctest_t *t) {
    CHECK(t, opened());
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{}"), "request_id: required.\n");
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"paid_date\":\"x\"}"), "request_id: required.\n");
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1}"), "request_id: no request 1.\n");
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{}"), "request_id: required.\n");
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":-3}"), request_rule);
    CHECK_EQ_STR(t, bkfx_error("cancel_payment_request", "{\"request_id\":1,\"paid_date\":\"2026-11-30\"}"),
                 "unknown argument: paid_date.\n");
    CHECK(t, strncmp(bkfx_ok("request_payment", request_with("")), "Requested payment 1;", 20) == 0);
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1,\"paid_date\":\"x\"}"),
                 expect("paid_date", date_rule));
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1,\"paid_date\":\"2026-12-01\"}"),
                 "paid_date: give a date from 2025-11-29 to today.\n");
    CHECK_EQ_STR(t, bkfx_error("mark_payment_paid", "{\"request_id\":1,\"paid_date\":\"2025-11-28\"}"),
                 "paid_date: give a date from 2025-11-29 to today.\n");
    CHECK(t, strncmp(bkfx_ok("mark_payment_paid", "{\"request_id\":1,\"paid_date\":\"2025-11-29\"}"),
                     "Marked request 1 paid on 2025-11-29.\n", 36) == 0);
}

static void t_every_tool_says_when_a_slice_is_missing(ctest_t *t) {
    static const uint8_t slices[] = {CARDPAY_SLICE, WALLET_SLICE, PAYREQ_SLICE,  PAYREQ_TEXTS_SLICE,
                                     SALES_SLICE,   CLUB_SLICE_PEOPLE, INVOICES_SLICE, LEDGER_SLICE};
    size_t slice, tool;
    CHECK(t, opened());
    for (slice = 0; slice < sizeof slices; slice++) {
        CHECK(t, bkfx_bind_without(slices[slice]));
        for (tool = 0; tool < sizeof all_tools / sizeof all_tools[0]; tool++) {
            CHECK_EQ_STR(t, bkfx_error(all_tools[tool], "{}"), "the bank tools are not available.\n");
        }
    }
    CHECK(t, bkfx_rebind());
    CHECK_EQ_STR(t, bkfx_ok("list_payment_requests", "{}"), "No open payment requests.\n");
    CHECK_EQ_U64(t, bkfx_submits(), 0);
}

CTEST_SUITE("banktool_args",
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
