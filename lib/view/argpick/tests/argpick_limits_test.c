#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char *const amount_words[] = {"reason", "line:"};
static const args_keys amount_keys = {.names = amount_words, .count = 2};
static const char *const words[] = {"one", "two"};
static const args_keys word_keys = {.names = words, .count = 2};
static const args_field cents_field = {.name = "v", .wrong = "w", .bad = "b", .low = INT64_MIN, .high = INT64_MAX};
static const args_field ids_field = {.name = "v", .wrong = "w", .bad = "b", .low = 1, .high = 999999999};
static const args_field text_field = {.name = "v", .wrong = "w", .bad = "b"};

static void t_a_full_arena_fails_without_text_only_for_a_valid_value(ctest_t *test) {
    argpick_map map = {.keys = &amount_keys};
    argpick_ids ids = {.least = 0, .most = 16};
    argpick_list list = {.words = &word_keys, .most = 16};
    args_ref ref = {0};
    CHECK_EQ_U64(test, argpick_amounts(kit_open_full("{\"v\":{\"line:1\":1}}"), &cents_field, &map), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "");
    CHECK_EQ_U64(test, argpick_amounts(kit_open_full("{\"v\":{\"line:0\":1}}"), &cents_field, &map), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "b");
    CHECK_EQ_U64(test, argpick_amounts(kit_open_full("{\"v\":{}}"), &cents_field, &map), ARGS_GIVEN);
    CHECK_EQ_U64(test, argpick_distinct_ids(kit_open_full("{\"v\":[1]}"), &ids_field, &ids), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "");
    CHECK_EQ_U64(test, argpick_distinct_ids(kit_open_full("{\"v\":[1,1]}"), &ids_field, &ids), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "b");
    CHECK_EQ_U64(test, argpick_names(kit_open_full("{\"v\":[\"one\"]}"), &text_field, &list), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "");
    CHECK_EQ_U64(test, argpick_names(kit_open_full("{\"v\":[]}"), &text_field, &list), ARGS_GIVEN);
    CHECK_EQ_U64(test, argpick_series(kit_open_full("{\"v\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"}"), &text_field,
                                      &ref), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "");
    CHECK_EQ_U64(test, argpick_series(kit_open_full("{\"v\":\"Friday\"}"), &text_field, &ref), ARGS_GIVEN);
}

static void t_a_map_of_a_thousand_items_keeps_every_pair(ctest_t *test) {
    static char json[80000];
    core_buf_t text;
    argpick_map map = {.keys = &amount_keys};
    CHECK(test, core_buf_init(&text, json, sizeof json));
    core_buf_put_str(&text, core_str_from_cstr("{\"v\":{"));
    for (uint64_t index = 1; index <= 1000; index++) {
        core_buf_put_str(&text, core_str_from_cstr(index == 1 ? "\"line:" : ",\"line:"));
        core_buf_put_u64(&text, index);
        core_buf_put_str(&text, core_str_from_cstr("\":0.01"));
    }
    core_buf_put_str(&text, core_str_from_cstr("}}"));
    CHECK_EQ_U64(test, argpick_amounts(argpick_kit_open(core_buf_cstr(&text)), &cents_field, &map), ARGS_GIVEN);
    CHECK_EQ_U64(test, map.used, 1000);
    CHECK(test, map.used == 1000 && map.pairs[999].number == 1000 && map.pairs[999].amount == 1);
    CHECK(test, map.used == 1000 && map.pairs[0].index == 1 && map.pairs[0].number == 1);
}

static void t_long_arrays_are_read_whole_when_the_count_allows(ctest_t *test) {
    argpick_list list = {.words = &word_keys, .most = UINT32_MAX};
    argpick_walk walk = {.keys = &word_keys, .most = UINT32_MAX};
    argpick_ids ids = {.least = 0, .most = 1000};
    args_reader *reader = argpick_kit_open(kit_long_json("{\"v\":[", "\"two\"", 1000, "]}"));
    CHECK_EQ_U64(test, argpick_names(reader, &text_field, &list), ARGS_GIVEN);
    CHECK(test, list.used == 1000 && list.chosen[999] == 1);
    reader = argpick_kit_open(kit_long_json("{\"v\":[", "{\"one\":1}", 500, "]}"));
    while (argpick_records(reader, &text_field, &walk) == ARGS_GIVEN && walk.record != NULL) continue;
    CHECK(test, reader != NULL && walk.next == 500 && !args_failing(reader));
    reader = argpick_kit_open(kit_long_json("{\"v\":[", "7", 1000, "]}"));
    CHECK_EQ_U64(test, argpick_distinct_ids(reader, &ids_field, &ids), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "b");
}

static void t_cents_take_nine_unit_digits_at_both_signs(ctest_t *test) {
    argpick_map map = {.keys = &amount_keys};
    CHECK_EQ_U64(test, argpick_amounts(argpick_kit_open("{\"v\":{\"reason\":-999999999.99}}"), &cents_field, &map), ARGS_GIVEN);
    CHECK(test, map.used == 1 && map.pairs[0].amount == -99999999999);
    CHECK_EQ_U64(test, argpick_amounts(argpick_kit_open("{\"v\":{\"reason\":999999999.9}}"), &cents_field, &map), ARGS_GIVEN);
    CHECK(test, map.used == 1 && map.pairs[0].amount == 99999999990);
    CHECK_EQ_U64(test, argpick_amounts(argpick_kit_open("{\"v\":{\"reason\":1000000000}}"), &cents_field, &map), ARGS_FAILED);
    CHECK_EQ_STR(test, argpick_kit_text(), "b");
    CHECK_EQ_U64(test, argpick_amounts(argpick_kit_open("{\"v\":{\"reason\":1.234}}"), &cents_field, &map), ARGS_FAILED);
}

static void t_digits_never_wrap_at_two_to_the_64(ctest_t *test) {
    static const args_field any = {.name = "v", .wrong = "w", .bad = "b", .low = 0, .high = INT64_MAX};
    args_ref ref = {0};
    argpick_map map = {.keys = &word_keys};
    CHECK_EQ_U64(test, argpick_account(argpick_kit_open("{\"v\":\"18446744073709551616\"}"), &any, &ref), ARGS_FAILED);
    CHECK_EQ_U64(test, argpick_account(argpick_kit_open("{\"v\":\"18446744073709551615\"}"), &any, &ref), ARGS_FAILED);
    CHECK_EQ_U64(test, argpick_category(argpick_kit_open("{\"v\":\"9999999999\"}"), &any, &ref), ARGS_GIVEN);
    CHECK(test, ref.number == 0 && ref.by_name == 1);
    CHECK_EQ_U64(test, argpick_confidence(argpick_kit_open("{\"v\":{\"one\":9999999999999999999}}"), &any, &map), ARGS_FAILED);
    CHECK_EQ_U64(test, argpick_confidence(argpick_kit_open("{\"v\":{\"one\":18446744073709551616}}"), &any, &map), ARGS_FAILED);
    CHECK_EQ_U64(test, argpick_confidence(argpick_kit_open("{\"v\":{\"one\":999999999999999999}}"), &any, &map), ARGS_GIVEN);
    CHECK_EQ_U64(test, argpick_shift_person(argpick_kit_open("{\"v\":18446744073709551615}"), &any, &ref), ARGS_FAILED);
}

CTEST_SUITE("argpick_limits",
            {"a_full_arena_fails_without_text_only_for_a_valid_value",
             t_a_full_arena_fails_without_text_only_for_a_valid_value},
            {"a_map_of_a_thousand_items_keeps_every_pair", t_a_map_of_a_thousand_items_keeps_every_pair},
            {"long_arrays_are_read_whole_when_the_count_allows", t_long_arrays_are_read_whole_when_the_count_allows},
            {"cents_take_nine_unit_digits_at_both_signs", t_cents_take_nine_unit_digits_at_both_signs},
            {"digits_never_wrap_at_two_to_the_64", t_digits_never_wrap_at_two_to_the_64})
