#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const args_field person_field = {.name = "person", .missing = "person is required",
                                        .wrong = "person must be an integer from 1 to 4294967295",
                                        .low = 1, .high = 4294967295};
static const args_field removed_field = {.name = "include_removed",
                                         .wrong = "include_removed must be true or false"};
static const args_field limit_field = {.name = "limit", .wrong = "limit must be an integer from 1 to 50",
                                       .low = 1, .high = 50};
static const args_field offset_field = {.name = "offset", .wrong = "offset: expected an integer of 0 or more",
                                        .low = 0, .high = INT64_MAX};
static const args_field party_field = {.name = "party_size", .missing = "party_size: an integer from 2 to 6",
                                       .wrong = "party_size: an integer from 2 to 6", .low = INT64_MIN,
                                       .high = INT64_MAX};
static const args_field category_field = {.name = "category", .wrong = "category must be a string"};
static const args_field split_field = {.name = "slot", .missing = "slot: required.",
                                       .wrong = "slot: give a number.", .bad = "slot: give 1 to 9.",
                                       .low = 1, .high = 9};
static const args_field signed_split_field = {.name = "delta", .wrong = "delta: give a number.",
                                              .bad = "delta: give -5 to 5.", .low = -5, .high = 5};

static const char *u64_answer(const char *json, const args_field *field, uint64_t *value) {
    args_reader *reader = args_kit_open(json);
    args_rc result = args_u64(reader, field, value);
    if ((result == ARGS_FAILED) != args_failing(reader)) return "kit: result and failing disagree";
    return args_kit_text();
}

static void t_u64_required_person_as_people_reads_it(ctest_t *test) {
    static const char *const wrong[] = {"{\"person\":\"2\"}", "{\"person\":0}", "{\"person\":-1}",
                                        "{\"person\":-0}", "{\"person\":1.0}", "{\"person\":1e2}",
                                        "{\"person\":4294967296}", "{\"person\":18446744073709551616}",
                                        "{\"person\":null}", "{\"person\":true}", "{\"person\":[2]}"};
    uint64_t person = 7;
    CHECK_EQ_STR(test, u64_answer("{}", &person_field, &person), "person is required");
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_STR(test, u64_answer(wrong[index], &person_field, &person),
                     "person must be an integer from 1 to 4294967295");
    }
    CHECK_EQ_U64(test, person, 7);
    CHECK_EQ_STR(test, u64_answer("{\"person\":4294967295}", &person_field, &person), "");
    CHECK_EQ_U64(test, person, 4294967295u);
    CHECK_EQ_STR(test, u64_answer("{\"person\":1}", &person_field, &person), "");
    CHECK_EQ_U64(test, person, 1);
}

static void t_u64_type_and_range_texts_differ_when_bad_is_given(ctest_t *test) {
    uint64_t slot = 0;
    CHECK_EQ_STR(test, u64_answer("{}", &split_field, &slot), "slot: required.");
    CHECK_EQ_STR(test, u64_answer("{\"slot\":\"3\"}", &split_field, &slot), "slot: give a number.");
    CHECK_EQ_STR(test, u64_answer("{\"slot\":10}", &split_field, &slot), "slot: give 1 to 9.");
    CHECK_EQ_STR(test, u64_answer("{\"slot\":2.5}", &split_field, &slot), "slot: give 1 to 9.");
    CHECK_EQ_STR(test, u64_answer("{\"slot\":9}", &split_field, &slot), "");
    CHECK_EQ_U64(test, slot, 9);
}

static void t_u64_with_a_negative_high_accepts_nothing(ctest_t *test) {
    static const args_field never = {.name = "n", .wrong = "n: no.", .low = 0, .high = -1};
    uint64_t value = 3;
    CHECK_EQ_STR(test, u64_answer("{\"n\":0}", &never, &value), "n: no.");
    CHECK_EQ_U64(test, value, 3);
}

static void t_bool_optional_keeps_its_default_when_absent(ctest_t *test) {
    args_reader *reader = args_kit_open("{}");
    bool removed = false;
    CHECK_EQ_U64(test, args_bool(reader, &removed_field, &removed), ARGS_ABSENT);
    CHECK(test, !removed && !args_failing(reader));
    reader = args_kit_open("{\"include_removed\":true}");
    CHECK_EQ_U64(test, args_bool(reader, &removed_field, &removed), ARGS_GIVEN);
    CHECK(test, removed);
    reader = args_kit_open("{\"include_removed\":\"yes\"}");
    CHECK_EQ_U64(test, args_bool(reader, &removed_field, &removed), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "include_removed must be true or false");
    reader = args_kit_open("{\"include_removed\":null}");
    CHECK_EQ_U64(test, args_bool(reader, &removed_field, &removed), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "include_removed must be true or false");
    CHECK(test, removed);
}

static void t_i64_reads_signed_literals_within_the_range(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"offset\":-0,\"limit\":50}");
    int64_t offset = 9;
    int64_t limit = 20;
    CHECK_EQ_U64(test, args_i64(reader, &offset_field, &offset), ARGS_GIVEN);
    CHECK_EQ_I64(test, offset, 0);
    CHECK_EQ_U64(test, args_i64(reader, &limit_field, &limit), ARGS_GIVEN);
    CHECK_EQ_I64(test, limit, 50);
    reader = args_kit_open("{\"offset\":-1}");
    CHECK_EQ_U64(test, args_i64(reader, &offset_field, &offset), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "offset: expected an integer of 0 or more");
    reader = args_kit_open("{\"limit\":51}");
    CHECK_EQ_U64(test, args_i64(reader, &limit_field, &limit), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "limit must be an integer from 1 to 50");
    CHECK_EQ_I64(test, limit, 50);
}

static void t_i64_full_range_takes_any_64_bit_integer(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"party_size\":-9223372036854775808}");
    int64_t party = 0;
    CHECK_EQ_U64(test, args_i64(reader, &party_field, &party), ARGS_GIVEN);
    CHECK_EQ_I64(test, party, INT64_MIN);
    reader = args_kit_open("{\"party_size\":9223372036854775808}");
    CHECK_EQ_U64(test, args_i64(reader, &party_field, &party), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "party_size: an integer from 2 to 6");
    reader = args_kit_open("{}");
    CHECK_EQ_U64(test, args_i64(reader, &party_field, &party), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "party_size: an integer from 2 to 6");
}

static void t_i64_bad_text_for_a_number_outside_the_format(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"delta\":-6}");
    int64_t delta = 0;
    CHECK_EQ_U64(test, args_i64(reader, &signed_split_field, &delta), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "delta: give -5 to 5.");
    reader = args_kit_open("{\"delta\":\"-1\"}");
    CHECK_EQ_U64(test, args_i64(reader, &signed_split_field, &delta), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "delta: give a number.");
    reader = args_kit_open("{\"delta\":-5}");
    CHECK_EQ_U64(test, args_i64(reader, &signed_split_field, &delta), ARGS_GIVEN);
    CHECK_EQ_I64(test, delta, -5);
}

static void t_string_reads_any_string_untrimmed(ctest_t *test) {
    args_reader *reader = args_kit_open("{\"category\":\" Beer \\u0000\"}");
    core_str_t category = {NULL, 0};
    CHECK_EQ_U64(test, args_string(reader, &category_field, &category), ARGS_GIVEN);
    CHECK_EQ_MEM(test, category.ptr, category.len, " Beer \0", 7);
    reader = args_kit_open("{\"category\":\"\"}");
    CHECK_EQ_U64(test, args_string(reader, &category_field, &category), ARGS_GIVEN);
    CHECK_EQ_U64(test, category.len, 0);
    reader = args_kit_open("{\"category\":5}");
    CHECK_EQ_U64(test, args_string(reader, &category_field, &category), ARGS_FAILED);
    CHECK_EQ_STR(test, args_kit_text(), "category must be a string");
}

CTEST_SUITE("args_fields", {"u64_required_person_as_people_reads_it", t_u64_required_person_as_people_reads_it},
            {"u64_type_and_range_texts_differ_when_bad_is_given", t_u64_type_and_range_texts_differ_when_bad_is_given},
            {"u64_with_a_negative_high_accepts_nothing", t_u64_with_a_negative_high_accepts_nothing},
            {"bool_optional_keeps_its_default_when_absent", t_bool_optional_keeps_its_default_when_absent},
            {"i64_reads_signed_literals_within_the_range", t_i64_reads_signed_literals_within_the_range},
            {"i64_full_range_takes_any_64_bit_integer", t_i64_full_range_takes_any_64_bit_integer},
            {"i64_bad_text_for_a_number_outside_the_format", t_i64_bad_text_for_a_number_outside_the_format},
            {"string_reads_any_string_untrimmed", t_string_reads_any_string_untrimmed})
