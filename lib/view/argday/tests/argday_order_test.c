#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argday/tests/kit.h"

static const char *const valid = "{\"date\":\"2026-11-15\",\"month\":\"2026-11\",\"time\":\"21:30\"}";

static const args_field date_field = {.name = "date", .missing = "date: required.", .wrong = "date: wrong."};
static const args_field month_field = {.name = "month", .missing = "month: required.", .wrong = "month: wrong."};
static const args_field time_field = {.name = "time", .missing = "time: required.", .wrong = "time: wrong."};

static const kit_day_reader day_readers[] = {argday_day_1970, argday_day_2000};
static const kit_day_reader month_readers[] = {argday_month, argday_month_started};
static const kit_minutes_reader minute_readers[] = {argday_clock_hm, argday_arrival};

static bool day_reader_stays_silent(kit_day_reader read, const args_field *field, bool fail_first) {
    args_reader *reader = argday_kit_open(valid);
    int32_t value = 5;
    if (reader == NULL) return false;
    reader->today = 20772;
    if (fail_first) args_fail(reader, "first");
    if (read(reader, field, fail_first ? &value : NULL) != ARGS_FAILED || value != 5) return false;
    if (read(reader, field, &value) != ARGS_FAILED || value != 5) return false;
    return args_failing(reader);
}

static bool minute_reader_stays_silent(kit_minutes_reader read, bool fail_first) {
    args_reader *reader = argday_kit_open(valid);
    uint16_t value = 5;
    if (reader == NULL) return false;
    if (fail_first) args_fail(reader, "first");
    if (read(reader, &time_field, fail_first ? &value : NULL) != ARGS_FAILED || value != 5) return false;
    if (read(reader, &time_field, &value) != ARGS_FAILED || value != 5) return false;
    return args_failing(reader);
}

static void t_every_reader_does_nothing_once_the_reader_failed(ctest_t *test) {
    for (size_t index = 0; index < 2; index++) {
        CHECK(test, day_reader_stays_silent(day_readers[index], &date_field, true));
        CHECK_EQ_STR(test, argday_kit_text(), "first");
        CHECK(test, day_reader_stays_silent(month_readers[index], &month_field, true));
        CHECK_EQ_STR(test, argday_kit_text(), "first");
        CHECK(test, minute_reader_stays_silent(minute_readers[index], true));
        CHECK_EQ_STR(test, argday_kit_text(), "first");
    }
}

static void t_a_missing_value_pointer_fails_with_no_text(ctest_t *test) {
    for (size_t index = 0; index < 2; index++) {
        CHECK(test, day_reader_stays_silent(day_readers[index], &date_field, false));
        CHECK_EQ_STR(test, argday_kit_text(), "");
        CHECK(test, day_reader_stays_silent(month_readers[index], &month_field, false));
        CHECK_EQ_STR(test, argday_kit_text(), "");
        CHECK(test, minute_reader_stays_silent(minute_readers[index], false));
        CHECK_EQ_STR(test, argday_kit_text(), "");
    }
}

static void t_a_missing_field_or_reader_fails_with_no_text(ctest_t *test) {
    static const args_field nameless = {.wrong = "nameless: wrong."};
    int32_t day = 5;
    uint16_t minutes = 5;
    for (size_t index = 0; index < 2; index++) {
        CHECK_EQ_STR(test, kit_day(day_readers[index], valid, NULL, &day), "");
        CHECK_EQ_STR(test, kit_day(month_readers[index], valid, &nameless, &day), "");
        CHECK_EQ_STR(test, kit_minutes(minute_readers[index], valid, NULL, &minutes), "");
        CHECK_EQ_U64(test, kit_last(), ARGS_FAILED);
        CHECK_EQ_U64(test, day_readers[index](NULL, &date_field, &day), ARGS_FAILED);
        CHECK_EQ_U64(test, month_readers[index](NULL, &month_field, &day), ARGS_FAILED);
        CHECK_EQ_U64(test, minute_readers[index](NULL, &time_field, &minutes), ARGS_FAILED);
    }
    CHECK_EQ_I64(test, day, 5);
    CHECK_EQ_U64(test, minutes, 5);
}

static void t_readers_in_sequence_keep_the_first_failure(ctest_t *test) {
    args_reader *reader = argday_kit_open("{\"date\":\"2026-02-30\",\"month\":\"2026-13\",\"time\":\"24:00\"}");
    int32_t day = 5;
    uint16_t minutes = 5;
    CHECK_EQ_U64(test, argday_clock_hm(reader, &time_field, &minutes), ARGS_FAILED);
    CHECK_EQ_U64(test, argday_day_1970(reader, &date_field, &day), ARGS_FAILED);
    CHECK_EQ_U64(test, argday_month(reader, &month_field, &day), ARGS_FAILED);
    CHECK_EQ_STR(test, argday_kit_text(), "time: wrong.");
    reader = argday_kit_open(valid);
    CHECK_EQ_U64(test, argday_day_2000(reader, &date_field, &day), ARGS_GIVEN);
    CHECK_EQ_U64(test, argday_month(reader, &month_field, &day), ARGS_GIVEN);
    CHECK_EQ_U64(test, argday_arrival(reader, &time_field, &minutes), ARGS_GIVEN);
    CHECK_EQ_U64(test, argday_month_started(reader, &month_field, &day), ARGS_FAILED);
    CHECK_EQ_STR(test, argday_kit_text(), "month: wrong.");
    CHECK_EQ_I64(test, day, 20758);
    CHECK_EQ_U64(test, minutes, 1290);
}

CTEST_SUITE("argday_order",
            {"every_reader_does_nothing_once_the_reader_failed", t_every_reader_does_nothing_once_the_reader_failed},
            {"a_missing_value_pointer_fails_with_no_text", t_a_missing_value_pointer_fails_with_no_text},
            {"a_missing_field_or_reader_fails_with_no_text", t_a_missing_field_or_reader_fails_with_no_text},
            {"readers_in_sequence_keep_the_first_failure", t_readers_in_sequence_keep_the_first_failure})
