#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

static const int32_t untouched = 777;

static int32_t parse(const char *text) {
    int32_t day = untouched;
    return eutime_day_from_text(core_str_from_cstr(text), &day) ? day : -untouched;
}

static bool rejected(const char *text) {
    int32_t day = untouched;
    bool ok = eutime_day_from_text(core_str_from_cstr(text), &day);
    return !ok && day == untouched;
}

static void t_real_dates_parse_to_days_since_1970(ctest_t *t) {
    CHECK_EQ_I64(t, EUTIME_DAY_TEXT_BYTES, 10);
    CHECK_EQ_I64(t, parse("1970-01-01"), 0);
    CHECK_EQ_I64(t, parse("1970-01-02"), 1);
    CHECK_EQ_I64(t, parse("1970-12-31"), 364);
    CHECK_EQ_I64(t, parse("2000-02-29"), 11016);
    CHECK_EQ_I64(t, parse("2000-03-01"), 11017);
    CHECK_EQ_I64(t, parse("2000-12-31"), 11322);
    CHECK_EQ_I64(t, parse("2001-01-01"), 11323);
    CHECK_EQ_I64(t, parse("2024-02-29"), 19782);
    CHECK_EQ_I64(t, parse("2024-03-31"), 19813);
    CHECK_EQ_I64(t, parse("2100-02-28"), 47540);
    CHECK_EQ_I64(t, parse("2100-03-01"), 47541);
    CHECK_EQ_I64(t, parse("2199-01-01"), 83641);
    CHECK_EQ_I64(t, parse("2199-12-31"), 84005);
}

static void t_impossible_dates_are_rejected(ctest_t *t) {
    CHECK(t, rejected("2100-02-29"));
    CHECK(t, rejected("2023-02-29"));
    CHECK(t, rejected("2000-02-30"));
    CHECK(t, rejected("2024-04-31"));
    CHECK(t, rejected("2024-01-32"));
    CHECK(t, rejected("2024-01-00"));
    CHECK(t, rejected("2024-00-10"));
    CHECK(t, rejected("2024-13-01"));
    CHECK(t, !rejected("2024-12-31"));
    CHECK(t, !rejected("2024-01-31"));
}

static void t_years_outside_1970_to_2199_are_rejected(ctest_t *t) {
    CHECK(t, rejected("1969-12-31"));
    CHECK(t, rejected("2200-01-01"));
    CHECK(t, rejected("0000-01-01"));
    CHECK(t, rejected("9999-12-31"));
}

static void t_anything_but_exactly_yyyy_mm_dd_is_rejected(ctest_t *t) {
    core_str_t null_ptr = {NULL, 10};
    int32_t day = untouched;
    CHECK(t, rejected(""));
    CHECK(t, rejected("2024-03-0"));
    CHECK(t, rejected("2024-03-011"));
    CHECK(t, rejected(" 2024-03-01"));
    CHECK(t, rejected("2024/03/01"));
    CHECK(t, rejected("2024-03/01"));
    CHECK(t, rejected("2024-3-011"));
    CHECK(t, rejected("+024-03-01"));
    CHECK(t, rejected("2024-03-0a"));
    CHECK(t, rejected("2024-0:-01"));
    CHECK(t, rejected("2/24-03-01"));
    CHECK(t, rejected("2024-03-01\n"));
    CHECK(t, !eutime_day_from_text(null_ptr, &day));
    CHECK_EQ_I64(t, day, untouched);
    CHECK(t, !eutime_day_from_text(core_str_from_cstr("2024-03-01"), NULL));
}

static void t_text_is_read_only_within_its_length(ctest_t *t) {
    const char bytes[] = "2024-03-01-ignored";
    core_str_t view = {bytes, 10};
    int32_t day = untouched;
    CHECK(t, eutime_day_from_text(view, &day));
    CHECK_EQ_I64(t, day, 19783);
}

static void check_text(ctest_t *t, int32_t day, const char *expected) {
    char out[12];
    memset(out, '#', sizeof out);
    CHECK_EQ_U64(t, eutime_day_to_text(day, out, sizeof out), 10);
    CHECK_EQ_MEM(t, out, 10, expected, strlen(expected));
    CHECK_EQ_I64(t, out[10], '#');
}

static void t_days_print_as_ten_bytes_without_nul(ctest_t *t) {
    check_text(t, 0, "1970-01-01");
    check_text(t, 364, "1970-12-31");
    check_text(t, 11016, "2000-02-29");
    check_text(t, 11017, "2000-03-01");
    check_text(t, 19813, "2024-03-31");
    check_text(t, 47540, "2100-02-28");
    check_text(t, 47541, "2100-03-01");
    check_text(t, 84005, "2199-12-31");
}

static void t_printing_needs_ten_bytes_and_a_supported_day(ctest_t *t) {
    char out[10];
    memset(out, '#', sizeof out);
    CHECK_EQ_U64(t, eutime_day_to_text(19813, out, 9), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(19813, out, 0), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(-1, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(84006, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(INT32_MIN, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(INT32_MAX, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_day_to_text(19813, NULL, 10), 0);
    CHECK_EQ_MEM(t, out, 10, "##########", 10);
    CHECK_EQ_U64(t, eutime_day_to_text(19813, out, sizeof out), 10);
    CHECK_EQ_MEM(t, out, 10, "2024-03-31", 10);
}

static int64_t round_trip_errors(void) {
    char prev[10] = {0};
    char out[10];
    int64_t wrong = 0;
    int32_t day;
    for (day = 0; day <= 84005; day++) {
        int32_t back = -1;
        core_str_t view = {out, sizeof out};
        wrong += eutime_day_to_text(day, out, sizeof out) != 10;
        wrong += !eutime_day_from_text(view, &back) || back != day;
        wrong += memcmp(out, prev, sizeof out) <= 0;
        memcpy(prev, out, sizeof out);
    }
    return wrong;
}

static void t_every_supported_day_prints_and_parses_back_in_order(ctest_t *t) {
    CHECK_EQ_I64(t, round_trip_errors(), 0);
}

CTEST_SUITE("eutime_text",
    {"real_dates_parse_to_days_since_1970", t_real_dates_parse_to_days_since_1970},
    {"impossible_dates_are_rejected", t_impossible_dates_are_rejected},
    {"years_outside_1970_to_2199_are_rejected", t_years_outside_1970_to_2199_are_rejected},
    {"anything_but_exactly_yyyy_mm_dd_is_rejected", t_anything_but_exactly_yyyy_mm_dd_is_rejected},
    {"text_is_read_only_within_its_length", t_text_is_read_only_within_its_length},
    {"days_print_as_ten_bytes_without_nul", t_days_print_as_ten_bytes_without_nul},
    {"printing_needs_ten_bytes_and_a_supported_day", t_printing_needs_ten_bytes_and_a_supported_day},
    {"every_supported_day_prints_and_parses_back_in_order", t_every_supported_day_prints_and_parses_back_in_order})
