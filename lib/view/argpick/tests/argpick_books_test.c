#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char account_text[] = "account: give an account label or id from accounts.";
static const char close_text[] = "account: give an account label or id from books accounts.";
static const char device_text[] = "device: give a device label or id from devices.";

static const args_field account_field = {
    .name = "account", .missing = "account: required.", .wrong = account_text, .low = 1, .high = 16};
static const args_field close_field = {.name = "account", .wrong = close_text, .low = 1, .high = 16};
static const args_field device_field = {.name = "device", .wrong = device_text, .low = 1, .high = 8};

static void t_account_reads_all_digits_as_an_id_and_else_a_label(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"account\":\"main\"}", ARGS_GIVEN, "", "name=main"},
        {"{\"account\":\"7\"}", ARGS_GIVEN, "", "number=7"},
        {"{\"account\":\"0007\"}", ARGS_GIVEN, "", "number=7"},
        {"{\"account\":\"16\"}", ARGS_GIVEN, "", "number=16"},
        {"{\"account\":\"00000000000000000016\"}", ARGS_GIVEN, "", "number=16"},
        {"{\"account\":\"7a\"}", ARGS_GIVEN, "", "name=7a"},
        {"{\"account\":\" 7\"}", ARGS_GIVEN, "", "name= 7"},
        {"{\"account\":\"-7\"}", ARGS_GIVEN, "", "name=-7"},
        {"{\"account\":\"Main\"}", ARGS_GIVEN, "", "name=Main"},
        {"{\"account\":\"abcdefghijklmnopqrst\"}", ARGS_GIVEN, "", "name=abcdefghijklmnopqrst"},
        {"{\"account\":\"\\u00e9\"}", ARGS_GIVEN, "", "name=\xc3\xa9"},
        {"{}", ARGS_FAILED, "account: required.", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_account}, &account_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_account_refuses_lengths_ids_outside_and_other_types(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"account\":\"17\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"0\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"000000000000000000016\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"abcdefghijklmnopqrstu\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":7}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":null}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":[\"main\"]}", ARGS_FAILED, account_text, NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_account}, &account_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_account_refuses_an_id_past_2_32_instead_of_wrapping(ctest_t *test) {
    static const args_field any_id = {.name = "account", .wrong = account_text, .low = 0, .high = INT64_MAX};
    static const kit_row rows[] = {
        {"{\"account\":\"4294967295\"}", ARGS_GIVEN, "", "number=4294967295"},
        {"{\"account\":\"4294967296\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"4294967297\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"4294967313\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"18446744073709551617\"}", ARGS_FAILED, account_text, NULL},
        {"{\"account\":\"99999999999999999999\"}", ARGS_FAILED, account_text, NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_account}, &any_id, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    table.field = &account_field;
    CHECK_EQ_STR(test, argpick_kit_run(&table, &rows[2]), "untouched");
    CHECK_EQ_STR(test, argpick_kit_text(), account_text);
}

static void t_close_account_reads_one_to_three_digits_as_an_id(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"account\":\"7\"}", ARGS_GIVEN, "", "number=7"},
        {"{\"account\":\"007\"}", ARGS_GIVEN, "", "number=7"},
        {"{\"account\":\"016\"}", ARGS_GIVEN, "", "number=16"},
        {"{\"account\":\"17\"}", ARGS_FAILED, close_text, NULL},
        {"{\"account\":\"999\"}", ARGS_FAILED, close_text, NULL},
        {"{\"account\":\"0\"}", ARGS_GIVEN, "", "name=0"},
        {"{\"account\":\"000\"}", ARGS_GIVEN, "", "name=000"},
        {"{\"account\":\"0007\"}", ARGS_GIVEN, "", "name=0007"},
        {"{\"account\":\"1000\"}", ARGS_GIVEN, "", "name=1000"},
        {"{\"account\":\"\"}", ARGS_GIVEN, "", "name="},
        {"{\"account\":\"main\"}", ARGS_GIVEN, "", "name=main"},
        {"{\"account\":\"abcdefghijklmnopqrstuvwxyz\"}", ARGS_GIVEN, "", "name=abcdefghijklmnopqrstuvwxyz"},
        {"{\"account\":7}", ARGS_FAILED, close_text, NULL},
        {"{\"account\":false}", ARGS_FAILED, close_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_close_account}, &close_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_device_reads_an_id_up_to_its_range_or_a_label(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"device\":\"8\"}", ARGS_GIVEN, "", "number=8"}, {"{\"device\":\"001\"}", ARGS_GIVEN, "", "number=1"},
        {"{\"device\":\"9\"}", ARGS_FAILED, device_text, NULL}, {"{\"device\":\"bar\"}", ARGS_GIVEN, "", "name=bar"},
        {"{\"device\":\"00\"}", ARGS_GIVEN, "", "name=00"},     {"{\"device\":8}", ARGS_FAILED, device_text, NULL},
    };
    kit_table table = {KIT_REF, {.ref = argpick_device}, &device_field, NULL, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_the_two_account_readers_split_on_leading_zeros(ctest_t *test) {
    static const kit_row books[] = {{"{\"account\":\"0007\"}", ARGS_GIVEN, "", "number=7"}};
    static const kit_row close[] = {{"{\"account\":\"0007\"}", ARGS_GIVEN, "", "name=0007"}};
    kit_table table = {KIT_REF, {.ref = argpick_account}, &account_field, NULL, books, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    table = (kit_table){KIT_REF, {.ref = argpick_close_account}, &close_field, NULL, close, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_books",
            {"account_reads_all_digits_as_an_id_and_else_a_label",
             t_account_reads_all_digits_as_an_id_and_else_a_label},
            {"account_refuses_lengths_ids_outside_and_other_types",
             t_account_refuses_lengths_ids_outside_and_other_types},
            {"account_refuses_an_id_past_2_32_instead_of_wrapping",
             t_account_refuses_an_id_past_2_32_instead_of_wrapping},
            {"close_account_reads_one_to_three_digits_as_an_id", t_close_account_reads_one_to_three_digits_as_an_id},
            {"device_reads_an_id_up_to_its_range_or_a_label", t_device_reads_an_id_up_to_its_range_or_a_label},
            {"the_two_account_readers_split_on_leading_zeros", t_the_two_account_readers_split_on_leading_zeros})
