#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argnum/tests/kit.h"

enum { AMOUNT_READERS = 5, SMALL_READERS = 2 };

static const kit_amount_reader amount_readers[AMOUNT_READERS] = {argnum_euro_7, argnum_euro_9, argnum_amount_12,
                                                                 argnum_cents_9, argnum_pos_price};
static const kit_small_reader small_readers[SMALL_READERS] = {argnum_vat_rate, argnum_daily_hours};

static const args_field any_field = {.name = "v", .missing = "m", .wrong = "w", .bad = "b", .low = 0, .high = 4000};
static const args_field optional_field = {.name = "v", .wrong = "w", .low = 0, .high = 4000};

static const char amount_json[] = "{\"v\":4,\"s\":\"4.00\"}";

static args_reader *failed_reader(void) {
    args_reader *reader = argnum_kit_open(amount_json);
    args_fail(reader, "first");
    return reader;
}

static void t_every_reader_does_nothing_once_the_reader_failed(ctest_t *test) {
    for (size_t index = 0; index < AMOUNT_READERS; index++) {
        int64_t value = 5;
        CHECK_EQ_U64(test, amount_readers[index](failed_reader(), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_I64(test, value, 5);
        CHECK_EQ_STR(test, argnum_kit_text(), "first");
    }
    for (size_t index = 0; index < SMALL_READERS; index++) {
        uint16_t value = 5;
        CHECK_EQ_U64(test, small_readers[index](failed_reader(), &any_field, &value), ARGS_FAILED);
        CHECK_EQ_U64(test, value, 5);
        CHECK_EQ_STR(test, argnum_kit_text(), "first");
    }
}

static void t_amount_readers_fail_without_text_for_a_missing_pointer(ctest_t *test) {
    for (size_t index = 0; index < AMOUNT_READERS; index++) {
        int64_t value = 5;
        args_reader *reader = argnum_kit_open(amount_json);
        CHECK_EQ_U64(test, amount_readers[index](reader, &any_field, NULL), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argnum_kit_text(), "") == 0);
        reader = argnum_kit_open(amount_json);
        CHECK_EQ_U64(test, amount_readers[index](reader, NULL, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argnum_kit_text(), "") == 0);
        reader = argnum_kit_open(amount_json);
        CHECK_EQ_U64(test, amount_readers[index](reader, &(args_field){.wrong = "w"}, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argnum_kit_text(), "") == 0);
        CHECK_EQ_U64(test, amount_readers[index](NULL, &any_field, &value), ARGS_FAILED);
        CHECK_EQ_I64(test, value, 5);
    }
}

static void t_small_readers_fail_without_text_for_a_missing_pointer(ctest_t *test) {
    for (size_t index = 0; index < SMALL_READERS; index++) {
        uint16_t value = 5;
        args_reader *reader = argnum_kit_open(amount_json);
        CHECK_EQ_U64(test, small_readers[index](reader, &any_field, NULL), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argnum_kit_text(), "") == 0);
        reader = argnum_kit_open(amount_json);
        CHECK_EQ_U64(test, small_readers[index](reader, NULL, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader) && strcmp(argnum_kit_text(), "") == 0);
        CHECK_EQ_U64(test, small_readers[index](NULL, &any_field, &value), ARGS_FAILED);
        CHECK_EQ_U64(test, value, 5);
    }
}

static void t_an_absent_amount_is_absent_or_missing(ctest_t *test) {
    for (size_t index = 0; index < AMOUNT_READERS; index++) {
        int64_t value = 5;
        args_reader *reader = argnum_kit_open("{}");
        CHECK_EQ_U64(test, amount_readers[index](reader, &optional_field, &value), ARGS_ABSENT);
        CHECK(test, !args_failing(reader));
        CHECK_EQ_STR(test, argnum_kit_text(), "");
        reader = argnum_kit_open("{}");
        CHECK_EQ_U64(test, amount_readers[index](reader, &any_field, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader));
        CHECK_EQ_STR(test, argnum_kit_text(), "m");
        CHECK_EQ_I64(test, value, 5);
    }
}

static void t_an_absent_rate_or_hours_is_absent_or_missing(ctest_t *test) {
    for (size_t index = 0; index < SMALL_READERS; index++) {
        uint16_t value = 5;
        args_reader *reader = argnum_kit_open("{}");
        CHECK_EQ_U64(test, small_readers[index](reader, &optional_field, &value), ARGS_ABSENT);
        CHECK(test, !args_failing(reader));
        CHECK_EQ_STR(test, argnum_kit_text(), "");
        reader = argnum_kit_open("{}");
        CHECK_EQ_U64(test, small_readers[index](reader, &any_field, &value), ARGS_FAILED);
        CHECK(test, args_failing(reader));
        CHECK_EQ_STR(test, argnum_kit_text(), "m");
        CHECK_EQ_U64(test, value, 5);
    }
}

static void t_a_wrong_type_writes_wrong_and_a_bad_value_writes_bad(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"v\":true}", ARGS_FAILED, "w", 0}, {"{\"v\":null}", ARGS_FAILED, "w", 0},
        {"{\"v\":[4]}", ARGS_FAILED, "w", 0},  {"{\"v\":{}}", ARGS_FAILED, "w", 0},
        {"{\"v\":4.001}", ARGS_FAILED, "b", 0}, {"{\"v\":41}", ARGS_FAILED, "b", 0},
        {"{\"v\":4}", ARGS_GIVEN, "", 400},
    };
    static const kit_row unsplit_rows[] = {{"{\"v\":4.001}", ARGS_FAILED, "w", 0}, {"{\"v\":41}", ARGS_FAILED, "w", 0}};
    for (size_t index = 0; index < AMOUNT_READERS; index++) {
        kit_amount_table table = {amount_readers[index], &any_field, rows, sizeof rows / sizeof rows[0]};
        kit_amount_table unsplit = {amount_readers[index], &optional_field, unsplit_rows, 2};
        CHECK_EQ_STR(test, kit_amount_rows(&table), "");
        CHECK_EQ_STR(test, kit_amount_rows(&unsplit), "");
    }
}

static void t_the_rate_readers_split_wrong_and_bad_too(ctest_t *test) {
    static const kit_row rate_rows[] = {{"{\"v\":4.00}", ARGS_FAILED, "w", 0}, {"{\"v\":\"4.0\"}", ARGS_FAILED, "b", 0},
                                        {"{\"v\":\"99.99\"}", ARGS_FAILED, "b", 0}, {"{\"v\":\"4.00\"}", ARGS_GIVEN, "", 400}};
    static const kit_row daily_rows[] = {{"{\"v\":\"4\"}", ARGS_FAILED, "w", 0}, {"{\"v\":4.1}", ARGS_FAILED, "b", 0},
                                         {"{\"v\":4.25}", ARGS_GIVEN, "", 17}, {"{\"v\":null}", ARGS_FAILED, "w", 0}};
    static const kit_small_table rate = {argnum_vat_rate, &any_field, rate_rows, 4};
    static const kit_small_table daily = {argnum_daily_hours, &any_field, daily_rows, 4};
    CHECK_EQ_STR(test, kit_small_rows(&rate), "");
    CHECK_EQ_STR(test, kit_small_rows(&daily), "");
}

static void t_the_first_failure_wins_and_a_pass_writes_nothing(ctest_t *test) {
    args_reader *reader = argnum_kit_open("{\"a\":1.5,\"b\":\"x\",\"c\":2}");
    int64_t first = 0;
    int64_t later = 0;
    CHECK_EQ_U64(test, argnum_euro_7(reader, &(args_field){.name = "a", .wrong = "a!", .high = 1000}, &first), ARGS_GIVEN);
    CHECK_EQ_STR(test, argnum_kit_text(), "");
    CHECK_EQ_U64(test, argnum_cents_9(reader, &(args_field){.name = "b", .wrong = "b!", .high = 1000}, &later), ARGS_FAILED);
    CHECK_EQ_U64(test, argnum_euro_9(reader, &(args_field){.name = "c", .wrong = "c!", .high = 1000}, &later), ARGS_FAILED);
    CHECK_EQ_STR(test, argnum_kit_text(), "b!");
    CHECK_EQ_I64(test, first, 150);
    CHECK_EQ_I64(test, later, 0);
}

CTEST_SUITE("argnum_order",
            {"every_reader_does_nothing_once_the_reader_failed", t_every_reader_does_nothing_once_the_reader_failed},
            {"amount_readers_fail_without_text_for_a_missing_pointer",
             t_amount_readers_fail_without_text_for_a_missing_pointer},
            {"small_readers_fail_without_text_for_a_missing_pointer", t_small_readers_fail_without_text_for_a_missing_pointer},
            {"an_absent_amount_is_absent_or_missing", t_an_absent_amount_is_absent_or_missing},
            {"an_absent_rate_or_hours_is_absent_or_missing", t_an_absent_rate_or_hours_is_absent_or_missing},
            {"a_wrong_type_writes_wrong_and_a_bad_value_writes_bad", t_a_wrong_type_writes_wrong_and_a_bad_value_writes_bad},
            {"the_rate_readers_split_wrong_and_bad_too", t_the_rate_readers_split_wrong_and_bad_too},
            {"the_first_failure_wins_and_a_pass_writes_nothing", t_the_first_failure_wins_and_a_pass_writes_nothing})
