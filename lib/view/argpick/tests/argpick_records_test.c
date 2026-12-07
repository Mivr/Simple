#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char lines_text[] = "lines: give 1 to 50 lines.";
static const char *const line_names[] = {"booked_date", "amount", "bank_ref", "seq",  "value_date", "balance_after",
                                         "kind",        "subtype", "rows",    "night", "name",       "reference",
                                         "party_account"};
static const args_keys line_keys = {.names = line_names,
                                    .count = 13,
                                    .echo = ARGS_ECHO_QUESTION,
                                    .before = "unknown argument: ",
                                    .after = "."};
static const argpick_walk lines_walk = {.keys = &line_keys, .least = 1, .most = 50};
static const args_field lines_field = {.name = "lines", .missing = "lines: required.", .wrong = lines_text};

static const char shifts_text[] = "shifts must be a list of at most 12 lines";
static const char *const shift_names[] = {"position", "count", "start_offset_min", "end_offset_min"};
static const args_keys shift_keys = {.names = shift_names, .count = 4};
static const argpick_walk shifts_walk = {
    .keys = &shift_keys,
    .record_text = " must be an object with position, count, start_offset_min and end_offset_min",
    .least = 0,
    .most = 12};
static const args_field shifts_field = {.name = "shifts", .missing = shifts_text, .wrong = shifts_text};

static void t_records_of_lines_are_read_one_by_one_with_a_prefix(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"lines\":[{\"amount\":1},{\"seq\":2}]}", ARGS_GIVEN, "", "2"},
        {"{\"lines\":[{}]}", ARGS_GIVEN, "", "1"},
        {"{\"lines\":[{\"amount\":1},5]}", ARGS_FAILED, lines_text, "1"},
        {"{\"lines\":[{\"note\":1}]}", ARGS_FAILED, "unknown argument: lines[0].note.", "0"},
        {"{\"lines\":[{},{\"x\\u0001\":1}]}", ARGS_FAILED, "unknown argument: lines[1].x?.", "1"},
        {"{\"lines\":[]}", ARGS_FAILED, lines_text, "0"},
        {"{\"lines\":{}}", ARGS_FAILED, lines_text, "0"},
        {"{\"lines\":null}", ARGS_FAILED, lines_text, "0"},
        {"{}", ARGS_FAILED, "lines: required.", "0"},
    };
    kit_table table = {KIT_WALK, {.walk = argpick_records}, &lines_field, &lines_walk, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_records_of_lines_count_fifty_passes_and_fifty_one_fails(ctest_t *test) {
    kit_row row = {kit_long_json("{\"lines\":[", "{\"seq\":1}", 50, "]}"), ARGS_GIVEN, "", "50"};
    kit_table table = {KIT_WALK, {.walk = argpick_records}, &lines_field, &lines_walk, &row, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    row = (kit_row){kit_long_json("{\"lines\":[", "{\"seq\":1}", 51, "]}"), ARGS_FAILED, lines_text, "0"};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_records_cut_a_long_prefixed_key_as_books_does(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"lines\":[{\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\":1}]}",
         ARGS_FAILED, "unknown argument: lines[0].aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.", "0"},
    };
    kit_table table = {KIT_WALK, {.walk = argpick_records}, &lines_field, &lines_walk, rows, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_records_of_shifts_tell_the_index_without_the_key(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"shifts\":[]}", ARGS_GIVEN, "", "0"},
        {"{\"shifts\":[{\"position\":\"Bar\"},{\"count\":2}]}", ARGS_GIVEN, "", "2"},
        {"{\"shifts\":[{\"position\":\"Bar\",\"extra\":1}]}", ARGS_FAILED,
         "shifts[0] must be an object with position, count, start_offset_min and end_offset_min", "0"},
        {"{\"shifts\":[{\"position\":\"Bar\"},7]}", ARGS_FAILED,
         "shifts[1] must be an object with position, count, start_offset_min and end_offset_min", "1"},
        {"{\"shifts\":[1,2,3,4,5,6,7,8,9,10,11,12,13]}", ARGS_FAILED, shifts_text, "0"},
        {"{\"shifts\":\"Bar\"}", ARGS_FAILED, shifts_text, "0"},
        {"{}", ARGS_FAILED, shifts_text, "0"},
    };
    kit_table table = {KIT_WALK, {.walk = argpick_records}, &shifts_field, &shifts_walk, rows, sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_records_stop_after_the_last_and_stay_there(ctest_t *test) {
    argpick_walk walk = lines_walk;
    args_reader *reader = argpick_kit_open("{\"lines\":[{\"seq\":1}]}");
    CHECK_EQ_U64(test, argpick_records(reader, &lines_field, &walk), ARGS_GIVEN);
    CHECK(test, walk.record != NULL && walk.next == 1 && walk.count == 1);
    CHECK_EQ_U64(test, argpick_records(reader, &lines_field, &walk), ARGS_GIVEN);
    CHECK(test, walk.record == NULL && walk.next == 1);
    CHECK_EQ_U64(test, argpick_records(reader, &lines_field, &walk), ARGS_GIVEN);
    CHECK(test, walk.record == NULL && !args_failing(reader));
}

CTEST_SUITE("argpick_records",
            {"records_of_lines_are_read_one_by_one_with_a_prefix", t_records_of_lines_are_read_one_by_one_with_a_prefix},
            {"records_of_lines_count_fifty_passes_and_fifty_one_fails",
             t_records_of_lines_count_fifty_passes_and_fifty_one_fails},
            {"records_cut_a_long_prefixed_key_as_books_does", t_records_cut_a_long_prefixed_key_as_books_does},
            {"records_of_shifts_tell_the_index_without_the_key", t_records_of_shifts_tell_the_index_without_the_key},
            {"records_stop_after_the_last_and_stay_there", t_records_stop_after_the_last_and_stay_there})
