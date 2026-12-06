#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/words/tests/kit.h"

static const char *time_of(int64_t utc, int32_t base_offset_s) {
    words_put_time(kit_begin(), KIT_KEY, utc, base_offset_s);
    return kit_end();
}

static const char *clock_of(int64_t utc, int32_t base_offset_s) {
    words_put_clock(kit_begin(), KIT_KEY, utc, base_offset_s);
    return kit_end();
}

static void t_a_time_is_the_local_date_and_clock(ctest_t *test) {
    CHECK_EQ_STR(test, time_of(0, KIT_BASE_OFFSET_S), "1970-01-01 02:00");
    CHECK_EQ_STR(test, time_of(1705357800, KIT_BASE_OFFSET_S), "2024-01-16 00:30");
    CHECK_EQ_STR(test, time_of(1719792000, KIT_BASE_OFFSET_S), "2024-07-01 03:00");
    CHECK_EQ_STR(test, time_of(1719792000, 0), "2024-07-01 01:00");
}

static void t_a_time_follows_the_summer_time_switches(ctest_t *test) {
    CHECK_EQ_STR(test, time_of(1711846799, KIT_BASE_OFFSET_S), "2024-03-31 02:59");
    CHECK_EQ_STR(test, time_of(1711846800, KIT_BASE_OFFSET_S), "2024-03-31 04:00");
    CHECK_EQ_STR(test, time_of(1729990799, KIT_BASE_OFFSET_S), "2024-10-27 03:59");
    CHECK_EQ_STR(test, time_of(1729990800, KIT_BASE_OFFSET_S), "2024-10-27 03:00");
}

static void t_a_time_is_held_inside_1970_to_2199_local(ctest_t *test) {
    CHECK_EQ_STR(test, time_of(-1, KIT_BASE_OFFSET_S), "1970-01-01 02:00");
    CHECK_EQ_STR(test, time_of(INT64_MIN, KIT_BASE_OFFSET_S), "1970-01-01 02:00");
    CHECK_EQ_STR(test, time_of(7258111199, KIT_BASE_OFFSET_S), "2199-12-31 23:59");
    CHECK_EQ_STR(test, time_of(7258111200, KIT_BASE_OFFSET_S), "2199-12-31 23:59");
    CHECK_EQ_STR(test, time_of(INT64_MAX, KIT_BASE_OFFSET_S), "2199-12-31 23:59");
}

static void t_a_time_west_of_utc_starts_at_local_midnight_1970(ctest_t *test) {
    CHECK_EQ_STR(test, time_of(0, -18000), "1970-01-01 00:00");
    CHECK_EQ_STR(test, time_of(INT64_MAX, -18000), "2199-12-31 23:59");
    CHECK_EQ_STR(test, time_of(INT64_MIN, INT32_MIN), "1970-01-01 00:00");
}

static void t_a_clock_is_the_local_hour_and_minute(ctest_t *test) {
    CHECK_EQ_STR(test, clock_of(0, KIT_BASE_OFFSET_S), "02:00");
    CHECK_EQ_STR(test, clock_of(1705357800, KIT_BASE_OFFSET_S), "00:30");
    CHECK_EQ_STR(test, clock_of(1719792000, KIT_BASE_OFFSET_S), "03:00");
    CHECK_EQ_STR(test, clock_of(1711846799, KIT_BASE_OFFSET_S), "02:59");
    CHECK_EQ_STR(test, clock_of(1711846800, KIT_BASE_OFFSET_S), "04:00");
}

static void t_a_clock_is_held_inside_1970_to_2199_utc(ctest_t *test) {
    CHECK_EQ_STR(test, clock_of(-1, KIT_BASE_OFFSET_S), "02:00");
    CHECK_EQ_STR(test, clock_of(INT64_MIN, KIT_BASE_OFFSET_S), "02:00");
    CHECK_EQ_STR(test, clock_of(7258118399, KIT_BASE_OFFSET_S), "01:59");
    CHECK_EQ_STR(test, clock_of(INT64_MAX, KIT_BASE_OFFSET_S), "01:59");
    CHECK_EQ_STR(test, clock_of(0, -18000), "19:00");
}

static const char *hours_of(int64_t minutes) {
    words_put_hours_minutes(kit_begin(), KIT_KEY, minutes);
    return kit_end();
}

static void t_hours_and_minutes_are_signed_with_two_minute_digits(ctest_t *test) {
    CHECK_EQ_STR(test, hours_of(0), "0:00");
    CHECK_EQ_STR(test, hours_of(59), "0:59");
    CHECK_EQ_STR(test, hours_of(61), "1:01");
    CHECK_EQ_STR(test, hours_of(605), "10:05");
    CHECK_EQ_STR(test, hours_of(-90), "-1:30");
    CHECK_EQ_STR(test, hours_of(INT64_MIN), "-153722867280912930:08");
}

static void t_the_time_and_clock_texts_need_their_bytes(ctest_t *test) {
    char shown[WORDS_TIME_BYTES];
    CHECK_EQ_U64(test, words_time_text(0, KIT_BASE_OFFSET_S, shown, WORDS_TIME_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_time_text(0, KIT_BASE_OFFSET_S, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, words_time_text(0, KIT_BASE_OFFSET_S, shown, sizeof shown), WORDS_TIME_BYTES);
    CHECK_EQ_U64(test, words_clock_text(0, KIT_BASE_OFFSET_S, shown, WORDS_CLOCK_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_clock_text(0, KIT_BASE_OFFSET_S, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, words_clock_text(0, KIT_BASE_OFFSET_S, shown, WORDS_CLOCK_BYTES), WORDS_CLOCK_BYTES);
    CHECK_EQ_MEM(test, shown, WORDS_CLOCK_BYTES, "02:00", WORDS_CLOCK_BYTES);
}

CTEST_SUITE("words_time",
    {"a_time_is_the_local_date_and_clock", t_a_time_is_the_local_date_and_clock},
    {"a_time_follows_the_summer_time_switches", t_a_time_follows_the_summer_time_switches},
    {"a_time_is_held_inside_1970_to_2199_local", t_a_time_is_held_inside_1970_to_2199_local},
    {"a_time_west_of_utc_starts_at_local_midnight_1970", t_a_time_west_of_utc_starts_at_local_midnight_1970},
    {"a_clock_is_the_local_hour_and_minute", t_a_clock_is_the_local_hour_and_minute},
    {"a_clock_is_held_inside_1970_to_2199_utc", t_a_clock_is_held_inside_1970_to_2199_utc},
    {"hours_and_minutes_are_signed_with_two_minute_digits", t_hours_and_minutes_are_signed_with_two_minute_digits},
    {"the_time_and_clock_texts_need_their_bytes", t_the_time_and_clock_texts_need_their_bytes})
