#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "lib/view/argcode/tests/kit.h"

enum { SPACES = 20000, LONG_JSON = SPACES + 64 };

static const char bank_text[] =
    "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.";
static const args_field iban_field = {.name = "iban", .wrong = bank_text};
static char long_json[LONG_JSON];

static void t_iban_valid_takes_34_and_refuses_35_whatever_the_check(ctest_t *test) {
    static const char filled[64] = "QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123";
    CHECK(test, argcode_iban_valid(core_str_from_cstr("QZ84ABCDEFGHIJKLMNOPQRSTUVWXYZ0123")));
    CHECK(test, argcode_iban_valid(core_str_from_cstr("ZZ59ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ")));
    CHECK(test, argcode_iban_valid(core_str_from_cstr("QQ40999999999999999999999999999999")));
    CHECK(test, argcode_iban_valid(core_str_from_cstr("AA7500000000000")));
    CHECK(test, !argcode_iban_valid(core_str_from_cstr("QZ65AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA")));
    CHECK(test, !argcode_iban_valid(core_str_from_cstr("AA750000000000")));
    CHECK(test, !argcode_iban_valid((core_str_t){filled, SIZE_MAX}));
    CHECK(test, !argcode_iban_valid((core_str_t){filled, ARGCODE_IBAN_MAX + 1}));
}

static void t_eik_valid_takes_only_9_and_13_digits_of_any_value(ctest_t *test) {
    static const char filled[64] = "99999999999999999999";
    CHECK(test, !argcode_eik_valid((core_str_t){filled, 8}));
    CHECK(test, !argcode_eik_valid((core_str_t){filled, 10}));
    CHECK(test, !argcode_eik_valid((core_str_t){filled, 12}));
    CHECK(test, !argcode_eik_valid((core_str_t){filled, 14}));
    CHECK(test, !argcode_eik_valid((core_str_t){filled, SIZE_MAX}));
}

static void t_eik_valid_sums_the_largest_digits_without_overflow(ctest_t *test) {
    CHECK(test, argcode_eik_valid(core_str_from_cstr("999999999")) == false);
    CHECK(test, argcode_eik_valid(core_str_from_cstr("999999995")));
    CHECK(test, argcode_eik_valid(core_str_from_cstr("9999999959992")));
    CHECK(test, argcode_eik_valid(core_str_from_cstr("000000000")));
    CHECK(test, argcode_eik_valid(core_str_from_cstr("0000000000000")));
}

static void t_iban_checked_reads_a_long_text_of_spaces(ctest_t *test) {
    core_str_t value = {NULL, 0};
    size_t used = 0;
    memcpy(long_json, "{\"iban\":\"", 9);
    used = 9;
    memset(long_json + used, ' ', SPACES);
    used += SPACES;
    memcpy(long_json + used, "de89370400440532013000\"}", 25);
    CHECK_EQ_U64(test, argcode_iban_checked(argcode_kit_open(long_json), &iban_field, &value), ARGS_GIVEN);
    CHECK_EQ_MEM(test, value.ptr, value.len, "DE89370400440532013000", 22);
    long_json[used] = '1';
    CHECK_EQ_U64(test, argcode_iban_checked(argcode_kit_open(long_json), &iban_field, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, argcode_kit_text(), bank_text);
}

static void t_a_full_arena_fails_without_text_only_when_a_copy_is_needed(ctest_t *test) {
    static const args_field serial = {.name = "serial", .wrong = "w", .low = 1};
    core_str_t value = {NULL, 0};
    args_reader *reader = argcode_kit_open_full("{\"iban\":\"de89370400440532013000\"}");
    CHECK(test, reader != NULL);
    CHECK_EQ_U64(test, argcode_iban_checked(reader, &iban_field, &value), ARGS_FAILED);
    CHECK(test, args_failing(reader) && strcmp(argcode_kit_text(), "") == 0);
    reader = argcode_kit_open_full("{\"iban\":\"DE89370400440532013000\"}");
    CHECK_EQ_U64(test, argcode_iban_checked(reader, &iban_field, &value), ARGS_GIVEN);
    reader = argcode_kit_open_full("{\"serial\":\"dt1\"}");
    CHECK_EQ_U64(test, argcode_device_code(reader, &serial, &value), ARGS_FAILED);
    CHECK_EQ_STR(test, argcode_kit_text(), "");
}

static void t_a_compacted_value_lives_in_the_reader_arena(ctest_t *test) {
    core_str_t first = {NULL, 0};
    core_str_t second = {NULL, 0};
    args_reader *reader = argcode_kit_open("{\"iban\":\"de89370400440532013000\",\"other\":\"NO9386011117947\"}");
    static const args_field other = {.name = "other", .wrong = bank_text};
    CHECK_EQ_U64(test, argcode_iban_checked(reader, &iban_field, &first), ARGS_GIVEN);
    CHECK_EQ_U64(test, argcode_iban_checked(reader, &other, &second), ARGS_GIVEN);
    CHECK_EQ_MEM(test, first.ptr, first.len, "DE89370400440532013000", 22);
    CHECK_EQ_MEM(test, second.ptr, second.len, "NO9386011117947", 15);
}

CTEST_SUITE("argcode_limits",
            {"iban_valid_takes_34_and_refuses_35_whatever_the_check", t_iban_valid_takes_34_and_refuses_35_whatever_the_check},
            {"eik_valid_takes_only_9_and_13_digits_of_any_value", t_eik_valid_takes_only_9_and_13_digits_of_any_value},
            {"eik_valid_sums_the_largest_digits_without_overflow", t_eik_valid_sums_the_largest_digits_without_overflow},
            {"iban_checked_reads_a_long_text_of_spaces", t_iban_checked_reads_a_long_text_of_spaces},
            {"a_full_arena_fails_without_text_only_when_a_copy_is_needed",
             t_a_full_arena_fails_without_text_only_when_a_copy_is_needed},
            {"a_compacted_value_lives_in_the_reader_arena", t_a_compacted_value_lives_in_the_reader_arena})
