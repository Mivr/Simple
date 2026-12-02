#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argday/tests/kit.h"

enum { CLOCK_TEXT_BYTES = 5, NOT_READ = 7777 };

static const args_field shift_start = {.name = "start_time", .wrong = "start_time must be a local time HH:MM"};
static const args_field arrival = {.name = "arrival", .missing = "arrival: expected HH:MM from 00:00 to 23:59",
                                   .wrong = "arrival: expected HH:MM from 00:00 to 23:59"};
static const args_field split_time = {.name = "start_time", .wrong = "start_time: a string.",
                                      .bad = "start_time: no such time."};

static const char *const misspelled[] = {
    "",       "9:30",   "09:3",    "09:300",  " 09:30",  "09:30 ", "09.30",   "0a:30",  "-1:30", "09:-1",
    "09:3a",  "0930",   "09::30",  "09:30:00", "+9:30",  "09h30",  "12:60",   "12:99",  "00:60", "99:60",
    "09:30\\n", "\\u000009:30", "09\\u003a30x", "0\\u00009:30", "\xef\xbc\x90\xef\xbc\x99:30", "09:\xd9\xa3\xd9\xa0",
};

static const char *const wrong_types[] = {"{\"start_time\":930}", "{\"start_time\":null}", "{\"start_time\":true}",
                                          "{\"start_time\":[\"09:30\"]}", "{\"start_time\":{}}", "{\"start_time\":9.30}"};

static void clock_text(uint16_t hours, uint16_t minutes, char text[CLOCK_TEXT_BYTES + 1]) {
    text[0] = (char)('0' + hours / 10);
    text[1] = (char)('0' + hours % 10);
    text[2] = ':';
    text[3] = (char)('0' + minutes / 10);
    text[4] = (char)('0' + minutes % 10);
    text[5] = '\0';
}

static uint16_t minutes_given(kit_minutes_reader read, const char *text, const args_field *field) {
    uint16_t value = NOT_READ;
    if (kit_minutes(read, kit_member(field->name, text), field, &value)[0] != '\0') return NOT_READ;
    return value;
}

static uint32_t clock_answers(kit_minutes_reader read, const args_field *field, uint16_t hours_below) {
    char text[CLOCK_TEXT_BYTES + 1];
    uint32_t matching = 0;
    for (uint16_t hours = 0; hours < 100; hours++) {
        for (uint16_t minutes = 0; minutes < 100; minutes++) {
            uint16_t expected = hours < hours_below && minutes < 60 ? (uint16_t)(hours * 60 + minutes) : NOT_READ;
            clock_text(hours, minutes, text);
            matching += minutes_given(read, text, field) == expected ? 1u : 0u;
        }
    }
    return matching;
}

static void t_clock_hm_reads_00_00_to_23_59_and_no_other_digit_pair(ctest_t *test) {
    CHECK_EQ_U64(test, clock_answers(argday_clock_hm, &shift_start, 24), 10000);
    CHECK_EQ_U64(test, minutes_given(argday_clock_hm, "00:00", &shift_start), 0);
    CHECK_EQ_U64(test, minutes_given(argday_clock_hm, "23:59", &shift_start), ARGDAY_CLOCK_HM_LAST);
    CHECK_EQ_U64(test, minutes_given(argday_clock_hm, "09:30", &shift_start), 570);
}

static void t_arrival_reads_00_00_to_99_59_as_today(ctest_t *test) {
    CHECK_EQ_U64(test, clock_answers(argday_arrival, &arrival, 100), 10000);
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "00:00", &arrival), 0);
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "99:59", &arrival), ARGDAY_ARRIVAL_LAST);
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "23:15", &arrival), 1395);
}

static void t_arrival_takes_24_00_and_25_00_that_clock_hm_refuses(ctest_t *test) {
    uint16_t value = NOT_READ;
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "24:00", &arrival), 1440);
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "25:00", &arrival), 1500);
    CHECK_EQ_STR(test, kit_minutes(argday_clock_hm, kit_member("start_time", "24:00"), &shift_start, &value),
                 "start_time must be a local time HH:MM");
    CHECK_EQ_STR(test, kit_minutes(argday_clock_hm, kit_member("start_time", "25:00"), &shift_start, &value),
                 "start_time must be a local time HH:MM");
    CHECK_EQ_U64(test, value, NOT_READ);
}

static void t_clocks_refuse_every_other_spelling(ctest_t *test) {
    uint16_t value = NOT_READ;
    for (size_t index = 0; index < sizeof misspelled / sizeof misspelled[0]; index++) {
        CHECK_EQ_STR(test, kit_minutes(argday_clock_hm, kit_member("start_time", misspelled[index]), &shift_start, &value),
                     "start_time must be a local time HH:MM");
        CHECK_EQ_STR(test, kit_minutes(argday_arrival, kit_member("arrival", misspelled[index]), &arrival, &value),
                     "arrival: expected HH:MM from 00:00 to 23:59");
        CHECK_EQ_STR(test, kit_minutes(argday_arrival, kit_member("start_time", misspelled[index]), &split_time, &value),
                     "start_time: no such time.");
    }
    CHECK_EQ_U64(test, value, NOT_READ);
}

static void t_clocks_read_the_decoded_string(ctest_t *test) {
    CHECK_EQ_U64(test, minutes_given(argday_clock_hm, "09\\u003a30", &shift_start), 570);
    CHECK_EQ_U64(test, minutes_given(argday_arrival, "\\u00323:15", &arrival), 1395);
}

static void t_clocks_refuse_other_json_types_with_the_wrong_text(ctest_t *test) {
    uint16_t value = NOT_READ;
    for (size_t index = 0; index < sizeof wrong_types / sizeof wrong_types[0]; index++) {
        CHECK_EQ_STR(test, kit_minutes(argday_clock_hm, wrong_types[index], &shift_start, &value),
                     "start_time must be a local time HH:MM");
        CHECK_EQ_STR(test, kit_minutes(argday_arrival, wrong_types[index], &split_time, &value), "start_time: a string.");
    }
    CHECK_EQ_U64(test, value, NOT_READ);
}

static void t_clocks_absent_are_optional_or_missing(ctest_t *test) {
    uint16_t value = NOT_READ;
    CHECK_EQ_STR(test, kit_minutes(argday_clock_hm, "{}", &shift_start, &value), "");
    CHECK_EQ_U64(test, kit_last(), ARGS_ABSENT);
    CHECK_EQ_STR(test, kit_minutes(argday_arrival, "{}", &arrival, &value), "arrival: expected HH:MM from 00:00 to 23:59");
    CHECK_EQ_U64(test, kit_last(), ARGS_FAILED);
    CHECK_EQ_U64(test, value, NOT_READ);
}

CTEST_SUITE("argday_clock",
            {"clock_hm_reads_00_00_to_23_59_and_no_other_digit_pair",
             t_clock_hm_reads_00_00_to_23_59_and_no_other_digit_pair},
            {"arrival_reads_00_00_to_99_59_as_today", t_arrival_reads_00_00_to_99_59_as_today},
            {"arrival_takes_24_00_and_25_00_that_clock_hm_refuses", t_arrival_takes_24_00_and_25_00_that_clock_hm_refuses},
            {"clocks_refuse_every_other_spelling", t_clocks_refuse_every_other_spelling},
            {"clocks_read_the_decoded_string", t_clocks_read_the_decoded_string},
            {"clocks_refuse_other_json_types_with_the_wrong_text", t_clocks_refuse_other_json_types_with_the_wrong_text},
            {"clocks_absent_are_optional_or_missing", t_clocks_absent_are_optional_or_missing})
