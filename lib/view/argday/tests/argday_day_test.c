#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argday/tests/kit.h"

static const args_field calendar_date = {.name = "date", .wrong = "date must be a date as YYYY-MM-DD"};
static const args_field reservation_date = {.name = "date", .missing = "date: expected YYYY-MM-DD",
                                            .wrong = "date: expected YYYY-MM-DD"};
static const args_field shift_date = {.name = "from_date", .wrong = "from_date must be a date YYYY-MM-DD"};
static const args_field night_date = {.name = "date", .missing = "date: required.",
                                      .wrong = "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
static const args_field bank_date = {.name = "due_date",
                                     .wrong = "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
static const args_field split_date = {.name = "date", .wrong = "date: give a string.", .bad = "date: no such day."};

static const char *const misspelled[] = {
    "",           "2024-03-0",   "2024-03-011", " 2024-03-01", "2024-03-01 ", "2024/03/01",  "2024-03/01",
    "2024-3-011", "+024-03-01",  "2024-03-0a",  "2024-0:-01",  "2/24-03-01",  "20240301",    "2024-03-01\\n",
    "2024_03_01", "-024-03-01",  "2024--03-01", "02024-03-01", "2024-03-1 ",  "\\u00002024-03-01",
    "2024-03-0\\u0000", "\xef\xbc\x92\xef\xbc\x90\xef\xbc\x92\xef\xbc\x94-03-01", "2024-03-01T00:00",
};

static const char *const impossible[] = {"2100-02-29", "2023-02-29", "2000-02-30", "2024-04-31", "2024-01-32",
                                         "2024-01-00", "2024-00-10", "2024-13-01", "2024-99-99", "0000-01-01",
                                         "9999-12-31", "1969-12-31", "2200-01-01"};

static const char *const wrong_types[] = {"{\"date\":20240301}", "{\"date\":null}", "{\"date\":true}",
                                          "{\"date\":[\"2024-03-01\"]}", "{\"date\":{\"day\":\"2024-03-01\"}}",
                                          "{\"date\":2024.0301}"};

static bool every_day_reads_back(kit_day_reader read, const args_field *field, int32_t first, int32_t last) {
    char text[EUTIME_DAY_TEXT_BYTES + 1] = {0};
    for (int32_t day = first; day <= last; day++) {
        int32_t value = -1;
        if (eutime_day_to_text(day, text, sizeof text) != EUTIME_DAY_TEXT_BYTES) return false;
        if (kit_day(read, kit_member(field->name, text), field, &value)[0] != '\0' || value != day) return false;
        if (kit_last() != ARGS_GIVEN) return false;
    }
    return true;
}

static int32_t day_given(kit_day_reader read, const char *text, const args_field *field) {
    int32_t value = -1;
    if (kit_day(read, kit_member(field->name, text), field, &value)[0] != '\0') return -2;
    return value;
}

static void t_day_1970_reads_every_day_from_1970_01_01_to_2199_12_31(ctest_t *test) {
    CHECK(test, every_day_reads_back(argday_day_1970, &calendar_date, ARGDAY_DAY_1970_FIRST, ARGDAY_DAY_1970_LAST));
    CHECK_EQ_I64(test, day_given(argday_day_1970, "1970-01-01", &calendar_date), 0);
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2000-02-29", &calendar_date), 11016);
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2024-02-29", &calendar_date), 19782);
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2100-02-28", &calendar_date), 47540);
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2199-12-31", &calendar_date), 84005);
}

static void t_day_2000_reads_every_day_from_2000_01_01_to_2099_12_31(ctest_t *test) {
    CHECK(test, every_day_reads_back(argday_day_2000, &night_date, ARGDAY_DAY_2000_FIRST, ARGDAY_DAY_2000_LAST));
    CHECK_EQ_I64(test, day_given(argday_day_2000, "2000-01-01", &night_date), 10957);
    CHECK_EQ_I64(test, day_given(argday_day_2000, "2000-02-29", &night_date), 11016);
    CHECK_EQ_I64(test, day_given(argday_day_2000, "2099-12-31", &night_date), 47481);
}

static void t_day_1970_refuses_one_past_each_end_and_impossible_days(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof impossible / sizeof impossible[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_day_1970, kit_member("date", impossible[index]), &calendar_date, &value),
                     "date must be a date as YYYY-MM-DD");
        CHECK_EQ_U64(test, kit_last(), ARGS_FAILED);
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_day_2000_refuses_1999_12_31_and_2100_01_01_which_day_1970_takes(ctest_t *test) {
    static const char *const outside[] = {"1999-12-31", "2100-01-01", "1970-01-01", "2199-12-31", "2100-02-28"};
    int32_t value = 5;
    for (size_t index = 0; index < sizeof outside / sizeof outside[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_day_2000, kit_member("date", outside[index]), &night_date, &value),
                     "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
        CHECK_EQ_STR(test, kit_day(argday_day_1970, kit_member("date", outside[index]), &calendar_date, &value), "");
    }
    CHECK_EQ_I64(test, day_given(argday_day_1970, "1999-12-31", &calendar_date), 10956);
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2100-01-01", &calendar_date), 47482);
}

static void t_day_2000_refuses_impossible_days(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof impossible / sizeof impossible[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_day_2000, kit_member("due_date", impossible[index]), &bank_date, &value),
                     "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_days_refuse_every_other_spelling(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof misspelled / sizeof misspelled[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_day_1970, kit_member("date", misspelled[index]), &calendar_date, &value),
                     "date must be a date as YYYY-MM-DD");
        CHECK_EQ_STR(test, kit_day(argday_day_2000, kit_member("date", misspelled[index]), &night_date, &value),
                     "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_days_read_the_decoded_string(ctest_t *test) {
    CHECK_EQ_I64(test, day_given(argday_day_1970, "2024\\u002d03-01", &calendar_date), 19783);
    CHECK_EQ_I64(test, day_given(argday_day_2000, "\\u0032024-03-01", &night_date), 19783);
}

static void t_days_refuse_other_json_types_with_the_wrong_text(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof wrong_types / sizeof wrong_types[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_day_1970, wrong_types[index], &reservation_date, &value),
                     "date: expected YYYY-MM-DD");
        CHECK_EQ_STR(test, kit_day(argday_day_2000, wrong_types[index], &night_date, &value),
                     "date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
        CHECK_EQ_STR(test, kit_day(argday_day_1970, wrong_types[index], &split_date, &value), "date: give a string.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_days_give_the_bad_text_for_a_string_outside_the_format(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, kit_day(argday_day_1970, kit_member("date", "2024-02-30"), &split_date, &value),
                 "date: no such day.");
    CHECK_EQ_STR(test, kit_day(argday_day_2000, kit_member("date", "1999-12-31"), &split_date, &value),
                 "date: no such day.");
    CHECK_EQ_STR(test, kit_day(argday_day_2000, kit_member("date", "2024-02-29"), &split_date, &value), "");
    CHECK_EQ_I64(test, value, 19782);
}

static void t_days_absent_are_optional_or_missing(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, kit_day(argday_day_1970, "{}", &calendar_date, &value), "");
    CHECK_EQ_U64(test, kit_last(), ARGS_ABSENT);
    CHECK_EQ_STR(test, kit_day(argday_day_1970, "{\"from_date\":\"2024-01-01\"}", &shift_date, &value), "");
    CHECK_EQ_U64(test, kit_last(), ARGS_GIVEN);
    CHECK_EQ_STR(test, kit_day(argday_day_1970, "{\"Date\":\"2024-01-01\"}", &reservation_date, &value),
                 "date: expected YYYY-MM-DD");
    CHECK_EQ_STR(test, kit_day(argday_day_2000, "{}", &night_date, &value), "date: required.");
    CHECK_EQ_U64(test, kit_last(), ARGS_FAILED);
    CHECK_EQ_STR(test, kit_day(argday_day_2000, "{}", &bank_date, &value), "");
    CHECK_EQ_U64(test, kit_last(), ARGS_ABSENT);
    CHECK_EQ_I64(test, value, 19723);
}

static void t_day_2000_refuses_the_empty_string_a_clearing_ask_checks(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, kit_day(argday_day_2000, "{\"due_date\":\"\"}", &bank_date, &value),
                 "due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.");
    CHECK_EQ_I64(test, value, 5);
}

CTEST_SUITE("argday_day",
            {"day_1970_reads_every_day_from_1970_01_01_to_2199_12_31", t_day_1970_reads_every_day_from_1970_01_01_to_2199_12_31},
            {"day_2000_reads_every_day_from_2000_01_01_to_2099_12_31", t_day_2000_reads_every_day_from_2000_01_01_to_2099_12_31},
            {"day_1970_refuses_one_past_each_end_and_impossible_days", t_day_1970_refuses_one_past_each_end_and_impossible_days},
            {"day_2000_refuses_1999_12_31_and_2100_01_01_which_day_1970_takes",
             t_day_2000_refuses_1999_12_31_and_2100_01_01_which_day_1970_takes},
            {"day_2000_refuses_impossible_days", t_day_2000_refuses_impossible_days},
            {"days_refuse_every_other_spelling", t_days_refuse_every_other_spelling},
            {"days_read_the_decoded_string", t_days_read_the_decoded_string},
            {"days_refuse_other_json_types_with_the_wrong_text", t_days_refuse_other_json_types_with_the_wrong_text},
            {"days_give_the_bad_text_for_a_string_outside_the_format", t_days_give_the_bad_text_for_a_string_outside_the_format},
            {"days_absent_are_optional_or_missing", t_days_absent_are_optional_or_missing},
            {"day_2000_refuses_the_empty_string_a_clearing_ask_checks",
             t_day_2000_refuses_the_empty_string_a_clearing_ask_checks})
