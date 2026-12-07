#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argday/tests/kit.h"

enum { MONTH_TEXT_BYTES = 7, DAY_2026_11_01 = 20758, DAY_2026_11_15 = 20772, DAY_2026_11_30 = 20787 };

static const args_field books_month = {.name = "month", .wrong = "month: give a month as YYYY-MM."};
static const args_field labour_month = {.name = "to_month", .missing = "to_month: required.",
                                        .wrong = "to_month: give a month as YYYY-MM."};
static const args_field monthend_month = {.name = "month", .missing = "month: required.",
                                          .wrong = "month: give a month as YYYY-MM.",
                                          .bad = "month: give a month that has started."};
static const args_field split_month = {.name = "month", .wrong = "month: a string.", .bad = "month: no such month."};

static const char *const malformed[] = {
    "",        "2026-1",   "2026-011",   "2026/11",   "2026-11-01", " 2026-11", "2026-11 ", "202611",
    "2026_11", "26-11",    "+026-11",    "2026-1a",   "2026--1",    "2026-00",  "2026-13",  "1999-12",
    "2100-01", "0000-01",  "9999-12",    "2026-99",   "2026-11\\n", "\\u00002026-11", "2026-\\u00001",
    "2026-\xef\xbc\x91\xef\xbc\x91",
};

static const char *const wrong_types[] = {"{\"month\":202611}", "{\"month\":null}", "{\"month\":false}",
                                          "{\"month\":[\"2026-11\"]}", "{\"month\":{}}", "{\"month\":2026.11}"};

static int32_t month_given(kit_day_reader read, const char *text, const args_field *field) {
    int32_t value = -1;
    if (kit_day(read, kit_member(field->name, text), field, &value)[0] != '\0') return -2;
    return value;
}

static bool every_month_reads_back(kit_day_reader read, const args_field *field) {
    char text[MONTH_TEXT_BYTES + 1] = {0};
    for (int32_t first = ARGDAY_DAY_2000_FIRST; first <= ARGDAY_DAY_2000_LAST; first = eutime_month_next(first)) {
        if (eutime_month_to_text(first, text, sizeof text) != MONTH_TEXT_BYTES) return false;
        if (month_given(read, text, field) != first) return false;
    }
    return true;
}

static void t_month_reads_every_month_from_2000_01_to_2099_12_as_its_first_day(ctest_t *test) {
    CHECK(test, every_month_reads_back(argday_month, &books_month));
    CHECK_EQ_I64(test, month_given(argday_month, "2000-01", &books_month), 10957);
    CHECK_EQ_I64(test, month_given(argday_month, "2026-11", &books_month), DAY_2026_11_01);
    CHECK_EQ_I64(test, month_given(argday_month, "2099-12", &books_month), 47451);
}

static void t_month_refuses_every_other_spelling_and_range(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof malformed / sizeof malformed[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_month, kit_member("month", malformed[index]), &books_month, &value),
                     "month: give a month as YYYY-MM.");
        CHECK_EQ_STR(test, kit_day(argday_month, kit_member("month", malformed[index]), &split_month, &value),
                     "month: no such month.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_month_refuses_other_json_types_with_the_wrong_text(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof wrong_types / sizeof wrong_types[0]; index++) {
        CHECK_EQ_STR(test, kit_day(argday_month, wrong_types[index], &books_month, &value),
                     "month: give a month as YYYY-MM.");
        CHECK_EQ_STR(test, kit_day(argday_month, wrong_types[index], &split_month, &value), "month: a string.");
        CHECK_EQ_STR(test, kit_day(argday_month_started, wrong_types[index], &monthend_month, &value),
                     "month: give a month as YYYY-MM.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_month_absent_is_optional_or_missing(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, kit_day(argday_month, "{}", &books_month, &value), "");
    CHECK_EQ_U64(test, kit_last(), ARGS_ABSENT);
    CHECK_EQ_STR(test, kit_day(argday_month, "{\"month\":\"2026-11\"}", &labour_month, &value), "to_month: required.");
    CHECK_EQ_U64(test, kit_last(), ARGS_FAILED);
    CHECK_EQ_STR(test, kit_day(argday_month_started, "{}", &monthend_month, &value), "month: required.");
    CHECK_EQ_I64(test, value, 5);
}

static const char *started_answer(int32_t today, const char *text, int32_t *value) {
    args_reader *reader = argday_kit_open(kit_member("month", text));
    if (reader == NULL) return "kit: the arguments did not open";
    reader->today = today;
    if ((argday_month_started(reader, &monthend_month, value) == ARGS_FAILED) != args_failing(reader)) {
        return "kit: result and failing disagree";
    }
    return argday_kit_text();
}

static void t_month_started_takes_this_month_and_earlier_ones(ctest_t *test) {
    static const int32_t days[] = {DAY_2026_11_01, DAY_2026_11_15, DAY_2026_11_30};
    int32_t value = 5;
    for (size_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        CHECK_EQ_STR(test, started_answer(days[index], "2026-11", &value), "");
        CHECK_EQ_I64(test, value, DAY_2026_11_01);
        CHECK_EQ_STR(test, started_answer(days[index], "2000-01", &value), "");
        CHECK_EQ_I64(test, value, 10957);
        CHECK_EQ_STR(test, started_answer(days[index], "2026-12", &value), "month: give a month that has started.");
        CHECK_EQ_STR(test, started_answer(days[index], "2027-01", &value), "month: give a month that has started.");
    }
    CHECK_EQ_STR(test, started_answer(DAY_2026_11_01 - 1, "2026-11", &value), "month: give a month that has started.");
    CHECK_EQ_STR(test, started_answer(DAY_2026_11_30 + 1, "2026-12", &value), "");
    CHECK_EQ_STR(test, started_answer(ARGDAY_DAY_2000_LAST, "2099-12", &value), "");
    CHECK_EQ_STR(test, started_answer(ARGDAY_DAY_2000_FIRST, "2000-01", &value), "");
    CHECK_EQ_STR(test, started_answer(ARGDAY_DAY_2000_FIRST, "2000-02", &value), "month: give a month that has started.");
}

static void t_month_started_refuses_all_when_today_is_unset_or_not_2000_2099(ctest_t *test) {
    static const int32_t days[] = {0, -1, INT32_MIN, INT32_MAX, ARGDAY_DAY_2000_FIRST - 1, ARGDAY_DAY_2000_LAST + 1,
                                   ARGDAY_DAY_1970_LAST};
    int32_t value = 5;
    for (size_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        CHECK_EQ_STR(test, started_answer(days[index], "2000-01", &value), "month: give a month that has started.");
        CHECK_EQ_STR(test, started_answer(days[index], "2099-12", &value), "month: give a month that has started.");
        CHECK_EQ_STR(test, started_answer(days[index], "2026-13", &value), "month: give a month as YYYY-MM.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_month_started_gives_the_format_text_before_the_clock(ctest_t *test) {
    int32_t value = 5;
    for (size_t index = 0; index < sizeof malformed / sizeof malformed[0]; index++) {
        CHECK_EQ_STR(test, started_answer(DAY_2026_11_15, malformed[index], &value), "month: give a month as YYYY-MM.");
    }
    CHECK_EQ_I64(test, value, 5);
}

static void t_month_started_refuses_a_future_month_that_month_takes(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, started_answer(DAY_2026_11_15, "2030-01", &value), "month: give a month that has started.");
    CHECK_EQ_I64(test, value, 5);
    CHECK_EQ_I64(test, month_given(argday_month, "2030-01", &books_month), 21915);
}

static void t_month_started_reads_today_from_a_fresh_reader_as_unset(ctest_t *test) {
    int32_t value = 5;
    CHECK_EQ_STR(test, kit_day(argday_month_started, "{\"month\":\"2026-11\"}", &monthend_month, &value),
                 "month: give a month that has started.");
    CHECK_EQ_I64(test, value, 5);
}

CTEST_SUITE("argday_month",
            {"month_reads_every_month_from_2000_01_to_2099_12_as_its_first_day",
             t_month_reads_every_month_from_2000_01_to_2099_12_as_its_first_day},
            {"month_refuses_every_other_spelling_and_range", t_month_refuses_every_other_spelling_and_range},
            {"month_refuses_other_json_types_with_the_wrong_text", t_month_refuses_other_json_types_with_the_wrong_text},
            {"month_absent_is_optional_or_missing", t_month_absent_is_optional_or_missing},
            {"month_started_takes_this_month_and_earlier_ones", t_month_started_takes_this_month_and_earlier_ones},
            {"month_started_refuses_all_when_today_is_unset_or_not_2000_2099",
             t_month_started_refuses_all_when_today_is_unset_or_not_2000_2099},
            {"month_started_gives_the_format_text_before_the_clock", t_month_started_gives_the_format_text_before_the_clock},
            {"month_started_refuses_a_future_month_that_month_takes", t_month_started_refuses_a_future_month_that_month_takes},
            {"month_started_reads_today_from_a_fresh_reader_as_unset", t_month_started_reads_today_from_a_fresh_reader_as_unset})
