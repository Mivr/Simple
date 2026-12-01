#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);

static const int32_t untouched = 777;
static const int32_t first_day_of_2000 = 10957;
static const int32_t last_day_of_2099 = 47481;

static int32_t parse(const char *text) {
    int32_t month_first = untouched;
    return eutime_month_from_text(core_str_from_cstr(text), &month_first) ? month_first : -untouched;
}

static bool rejected(const char *text) {
    int32_t month_first = untouched;
    bool ok = eutime_month_from_text(core_str_from_cstr(text), &month_first);
    return !ok && month_first == untouched;
}

static void t_real_months_parse_to_their_first_day(ctest_t *t) {
    CHECK_EQ_I64(t, parse("2000-01"), first_day_of_2000);
    CHECK_EQ_I64(t, parse("2000-02"), eufx_day("2000-02-01"));
    CHECK_EQ_I64(t, parse("2000-03"), eufx_day("2000-03-01"));
    CHECK_EQ_I64(t, parse("2023-12"), eufx_day("2023-12-01"));
    CHECK_EQ_I64(t, parse("2024-01"), eufx_day("2024-01-01"));
    CHECK_EQ_I64(t, parse("2024-02"), 19754);
    CHECK_EQ_I64(t, parse("2024-03"), 19783);
    CHECK_EQ_I64(t, parse("2099-12"), eufx_day("2099-12-01"));
}

static void t_months_outside_2000_to_2099_are_rejected(ctest_t *t) {
    CHECK(t, rejected("1999-12"));
    CHECK(t, rejected("2100-01"));
    CHECK(t, rejected("1970-01"));
    CHECK(t, rejected("2199-12"));
    CHECK(t, rejected("0000-01"));
    CHECK(t, rejected("9999-12"));
    CHECK(t, !rejected("2000-01"));
    CHECK(t, !rejected("2099-12"));
}

static void t_month_numbers_outside_1_to_12_are_rejected(ctest_t *t) {
    CHECK(t, rejected("2024-00"));
    CHECK(t, rejected("2024-13"));
    CHECK(t, rejected("2024-99"));
    CHECK(t, !rejected("2024-12"));
}

static void t_anything_but_exactly_yyyy_mm_is_rejected(ctest_t *t) {
    core_str_t null_ptr = {NULL, 7};
    int32_t month_first = untouched;
    CHECK(t, rejected(""));
    CHECK(t, rejected("2024-3"));
    CHECK(t, rejected("2024-031"));
    CHECK(t, rejected("2024-03-01"));
    CHECK(t, rejected(" 2024-03"));
    CHECK(t, rejected("2024/03"));
    CHECK(t, rejected("2024 03"));
    CHECK(t, rejected("+024-03"));
    CHECK(t, rejected("2024-0a"));
    CHECK(t, rejected("2024-:1"));
    CHECK(t, rejected("2/24-03"));
    CHECK(t, rejected("2024-03\n"));
    CHECK(t, !eutime_month_from_text(null_ptr, &month_first));
    CHECK_EQ_I64(t, month_first, untouched);
    CHECK(t, !eutime_month_from_text(core_str_from_cstr("2024-03"), NULL));
}

static void t_month_text_is_read_only_within_its_length(ctest_t *t) {
    const char bytes[] = "2024-03-ignored";
    core_str_t view = {bytes, 7};
    int32_t month_first = untouched;
    CHECK(t, eutime_month_from_text(view, &month_first));
    CHECK_EQ_I64(t, month_first, 19783);
}

static void check_text(ctest_t *t, int32_t day, const char *expected) {
    char out[9];
    memset(out, '#', sizeof out);
    CHECK_EQ_U64(t, eutime_month_to_text(day, out, sizeof out), 7);
    CHECK_EQ_MEM(t, out, 7, expected, strlen(expected));
    CHECK_EQ_I64(t, out[7], '#');
}

static void t_months_print_as_seven_bytes_without_nul(ctest_t *t) {
    check_text(t, first_day_of_2000, "2000-01");
    check_text(t, eufx_day("2000-02-29"), "2000-02");
    check_text(t, eufx_day("2023-12-31"), "2023-12");
    check_text(t, eufx_day("2024-01-01"), "2024-01");
    check_text(t, 19754, "2024-02");
    check_text(t, 19782, "2024-02");
    check_text(t, eufx_day("2099-12-01"), "2099-12");
    check_text(t, last_day_of_2099, "2099-12");
}

static void t_printing_needs_seven_bytes_and_a_day_from_2000_to_2099(ctest_t *t) {
    char out[7];
    memset(out, '#', sizeof out);
    CHECK_EQ_U64(t, eutime_month_to_text(19754, out, 6), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(19754, out, 0), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(first_day_of_2000 - 1, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(last_day_of_2099 + 1, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(0, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(-1, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(INT32_MIN, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(INT32_MAX, out, sizeof out), 0);
    CHECK_EQ_U64(t, eutime_month_to_text(19754, NULL, 7), 0);
    CHECK_EQ_MEM(t, out, 7, "#######", 7);
    CHECK_EQ_U64(t, eutime_month_to_text(19754, out, sizeof out), 7);
    CHECK_EQ_MEM(t, out, 7, "2024-02", 7);
}

static int64_t month_round_trip_errors(void) {
    char prev[7] = {0};
    char out[7];
    int64_t wrong = 0;
    int32_t month = first_day_of_2000;
    int32_t count = 0;
    while (month <= last_day_of_2099 && count < 2000) {
        int32_t back = -1;
        core_str_t view = {out, sizeof out};
        wrong += eutime_month_to_text(month, out, sizeof out) != 7;
        wrong += !eutime_month_from_text(view, &back) || back != month;
        wrong += memcmp(out, prev, sizeof out) <= 0;
        memcpy(prev, out, sizeof out);
        month = eutime_month_next(month);
        count++;
    }
    return wrong + (count != 1200);
}

static void t_every_month_prints_and_parses_back_in_order(ctest_t *t) {
    CHECK_EQ_I64(t, month_round_trip_errors(), 0);
}

CTEST_SUITE("eutime_month_text",
    {"real_months_parse_to_their_first_day", t_real_months_parse_to_their_first_day},
    {"months_outside_2000_to_2099_are_rejected", t_months_outside_2000_to_2099_are_rejected},
    {"month_numbers_outside_1_to_12_are_rejected", t_month_numbers_outside_1_to_12_are_rejected},
    {"anything_but_exactly_yyyy_mm_is_rejected", t_anything_but_exactly_yyyy_mm_is_rejected},
    {"month_text_is_read_only_within_its_length", t_month_text_is_read_only_within_its_length},
    {"months_print_as_seven_bytes_without_nul", t_months_print_as_seven_bytes_without_nul},
    {"printing_needs_seven_bytes_and_a_day_from_2000_to_2099",
        t_printing_needs_seven_bytes_and_a_day_from_2000_to_2099},
    {"every_month_prints_and_parses_back_in_order", t_every_month_prints_and_parses_back_in_order})
