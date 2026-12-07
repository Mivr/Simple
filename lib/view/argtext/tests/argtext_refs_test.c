#include "ctest/ctest.h"
#include "lib/view/argtext/argtext.h"
#include "lib/view/argtext/tests/kit.h"

static const char wallet_bad[] = "beneficiary_id: give a beneficiary_id from get_wallet.";
static const char ref_bad[] = "lines[0].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.";

static const args_field wallet_field = {.name = "beneficiary_id", .wrong = wallet_bad};
static const args_field ref_field = {.name = "bank_ref", .missing = "lines[0].bank_ref: required.", .wrong = ref_bad};

static void t_wallet_id_takes_a_uuid_32_hex_digits_or_a_decimal(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"beneficiary_id\":\"6F1C2D3E-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}", ARGS_GIVEN, "",
         "6F1C2D3E-4a5b-4c6d-8e7f-0a1b2c3d4e5f", 0},
        {"{\"beneficiary_id\":\"6f1c2d3e4A5B4c6d8e7f0a1b2c3d4e5f\"}", ARGS_GIVEN, "", "6f1c2d3e4A5B4c6d8e7f0a1b2c3d4e5f",
         0},
        {"{\"beneficiary_id\":\"00000000000000000000000000000000\"}", ARGS_GIVEN, "",
         "00000000000000000000000000000000", 0},
        {"{\"beneficiary_id\":\"7\"}", ARGS_GIVEN, "", "7", 0},
        {"{\"beneficiary_id\":\"9999999999999999999\"}", ARGS_GIVEN, "", "9999999999999999999", 0},
        {"{}", ARGS_ABSENT, "", NULL, 0},
    };
    static const kit_table table = {argtext_wallet_id, &wallet_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_wallet_id_refuses_zero_lead_long_decimals_and_bad_hex(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"beneficiary_id\":\"0\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"07\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"10000000000000000000\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5g\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"6f1c2d3e4a5b4c6d8e7f0a1b2c3d4e5\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"6f1c2d3e-4a5b-4c6d-8e7f_0a1b2c3d4e5f\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\" 7\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":\"\"}", ARGS_FAILED, wallet_bad, NULL, 0},
        {"{\"beneficiary_id\":7}", ARGS_FAILED, wallet_bad, NULL, 0},
    };
    static const kit_table table = {argtext_wallet_id, &wallet_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_wallet_id_valid_checks_a_plain_text(ctest_t *test) {
    CHECK(test, argtext_wallet_id_valid(core_str_from_cstr("1234567890123456789")));
    CHECK(test, argtext_wallet_id_valid(core_str_from_cstr("abcdefABCDEF00000000000000000000")));
    CHECK(test, !argtext_wallet_id_valid(core_str_from_cstr("01")));
    CHECK(test, !argtext_wallet_id_valid(core_str_from_cstr("12345678901234567890")));
    CHECK(test, !argtext_wallet_id_valid((core_str_t){NULL, 3}));
    CHECK(test, !argtext_wallet_id_valid((core_str_t){"1", 0}));
    CHECK(test, !argtext_wallet_id_valid((core_str_t){"1\0", 2}));
}

static void t_bank_ref_takes_any_printable_text_of_1_to_36_bytes(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"bank_ref\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}", ARGS_GIVEN, "",
         "6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f", 0},
        {"{\"bank_ref\":\"0\"}", ARGS_GIVEN, "", "0", 0},
        {"{\"bank_ref\":\" Statement 4 / line \\u00e9 \"}", ARGS_GIVEN, "", " Statement 4 / line \xc3\xa9 ", 0},
        {"{\"bank_ref\":\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"}", ARGS_GIVEN, "", "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
         0},
        {"{\"bank_ref\":\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"}", ARGS_FAILED, ref_bad, NULL, 0},
        {"{\"bank_ref\":\"\"}", ARGS_FAILED, ref_bad, NULL, 0},
        {"{\"bank_ref\":\"a\\tb\"}", ARGS_FAILED, ref_bad, NULL, 0},
        {"{\"bank_ref\":\"a\\u007f\"}", ARGS_FAILED, ref_bad, NULL, 0},
        {"{\"bank_ref\":12}", ARGS_FAILED, ref_bad, NULL, 0},
        {"{}", ARGS_FAILED, "lines[0].bank_ref: required.", NULL, 0},
    };
    static const kit_table table = {argtext_bank_ref, &ref_field, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, argtext_kit_rows(&table), "");
}

static void t_wallet_id_and_bank_ref_differ_on_free_text(ctest_t *test) {
    static const args_field wallet_as_ref = {.name = "bank_ref", .wrong = wallet_bad};
    static const kit_row wallet_rows[] = {{"{\"bank_ref\":\"0\"}", ARGS_FAILED, wallet_bad, NULL, 0},
                                          {"{\"bank_ref\":\"Ref 1\"}", ARGS_FAILED, wallet_bad, NULL, 0}};
    static const kit_row ref_rows[] = {{"{\"bank_ref\":\"Ref 1\"}", ARGS_GIVEN, "", "Ref 1", 0}};
    static const kit_table wallet_table = {argtext_wallet_id, &wallet_as_ref, wallet_rows, 2};
    static const kit_table ref_table = {argtext_bank_ref, &ref_field, ref_rows, 1};
    CHECK_EQ_STR(test, argtext_kit_rows(&wallet_table), "");
    CHECK_EQ_STR(test, argtext_kit_rows(&ref_table), "");
}

CTEST_SUITE("argtext_refs",
            {"wallet_id_takes_a_uuid_32_hex_digits_or_a_decimal", t_wallet_id_takes_a_uuid_32_hex_digits_or_a_decimal},
            {"wallet_id_refuses_zero_lead_long_decimals_and_bad_hex",
             t_wallet_id_refuses_zero_lead_long_decimals_and_bad_hex},
            {"wallet_id_valid_checks_a_plain_text", t_wallet_id_valid_checks_a_plain_text},
            {"bank_ref_takes_any_printable_text_of_1_to_36_bytes", t_bank_ref_takes_any_printable_text_of_1_to_36_bytes},
            {"wallet_id_and_bank_ref_differ_on_free_text", t_wallet_id_and_bank_ref_differ_on_free_text})
