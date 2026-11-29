#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/d1wire.h"

static const int64_t ms_2026_12_05_19h = 1796497200000;
static const int64_t ms_last_of_2199 = 7258118399999;

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool time_is(const char *text, int64_t want) {
    int64_t millis = -1;
    return d1wire_time_ms(view(text), &millis) && millis == want;
}

static bool time_refused(const char *text) {
    int64_t millis = 12345;
    return !d1wire_time_ms(view(text), &millis) && millis == 12345;
}

static void t_time_accepts_whole_seconds_with_z_and_with_offset(ctest_t *t) {
    CHECK(t, time_is("2026-12-05T19:00:00Z", ms_2026_12_05_19h));
    CHECK(t, time_is("2026-12-05T19:00:00+00:00", ms_2026_12_05_19h));
}

static void t_time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds(ctest_t *t) {
    CHECK(t, time_is("2026-12-05T19:00:00.5Z", ms_2026_12_05_19h + 500));
    CHECK(t, time_is("2026-12-05T19:00:00.12Z", ms_2026_12_05_19h + 120));
    CHECK(t, time_is("2026-12-05T19:00:00.123Z", ms_2026_12_05_19h + 123));
    CHECK(t, time_is("2026-12-05T19:00:00.1239Z", ms_2026_12_05_19h + 123));
    CHECK(t, time_is("2026-12-05T19:00:00.999999+00:00", ms_2026_12_05_19h + 999));
    CHECK(t, time_is("2026-12-05T19:00:00.000Z", ms_2026_12_05_19h));
}

static void t_time_refuses_every_listed_shape(ctest_t *t) {
    CHECK(t, time_refused("2026-12-05t19:00:00Z"));
    CHECK(t, time_refused("2026-12-05T19:00:00z"));
    CHECK(t, time_refused("2026-12-05 19:00:00Z"));
    CHECK(t, time_refused("2026-12-05T19:00Z"));
    CHECK(t, time_refused("2026-12-05T24:00:00Z"));
    CHECK(t, time_refused("2026-12-05T19:00:60Z"));
    CHECK(t, time_refused("2026-12-05T19:60:00Z"));
    CHECK(t, time_refused("2026-12-05T19:00:00.Z"));
    CHECK(t, time_refused("2026-12-05T19:00:00.1234567Z"));
    CHECK(t, time_refused("2026-12-05T19:00:00+02:00"));
    CHECK(t, time_refused("2026-12-05T19:00:00-00:00"));
    CHECK(t, time_refused("2026-12-05T19:00:00+0000"));
    CHECK(t, time_refused(" 2026-12-05T19:00:00Z"));
    CHECK(t, time_refused("2026-12-05T19:00:00Z "));
    CHECK(t, time_refused("2026-12-05T19:00:00"));
    CHECK(t, time_refused(""));
}

static void t_time_refuses_null_text_and_null_out(ctest_t *t) {
    int64_t millis = 0;
    CHECK(t, !d1wire_time_ms((core_str_t){NULL, 20}, &millis));
    CHECK(t, !d1wire_time_ms(view("2026-12-05T19:00:00Z"), NULL));
}

static void t_time_knows_leap_years_and_the_1970_and_2199_edges(ctest_t *t) {
    CHECK(t, time_is("2024-02-29T00:00:00Z", 1709164800000));
    CHECK(t, time_is("2000-02-29T00:00:00Z", 951782400000));
    CHECK(t, time_refused("2100-02-29T00:00:00Z"));
    CHECK(t, time_refused("2026-02-29T00:00:00Z"));
    CHECK(t, time_is("1970-01-01T00:00:00Z", 0));
    CHECK(t, time_is("2199-12-31T23:59:59.999Z", ms_last_of_2199));
    CHECK(t, time_refused("1969-12-31T23:59:59Z"));
    CHECK(t, time_refused("2200-01-01T00:00:00Z"));
}

static void t_key_reads_exactly_twenty_three_bytes_without_a_zone(ctest_t *t) {
    int64_t millis = 0;
    CHECK(t, d1wire_key_ms(view("2026-12-05T19:00:00.250"), &millis));
    CHECK_EQ_I64(t, millis, ms_2026_12_05_19h + 250);
    CHECK(t, !d1wire_key_ms(view("2026-12-05T19:00:00.25"), &millis));
    CHECK(t, !d1wire_key_ms(view("2026-12-05T19:00:00.250Z"), &millis));
    CHECK(t, !d1wire_key_ms(view("2026-12-05T19:00:00Z"), &millis));
    CHECK(t, !d1wire_key_ms(view("2026-12-05T24:00:00.000"), &millis));
    CHECK(t, !d1wire_key_ms(view("2026-12-05 19:00:00.000"), &millis));
}

static void t_key_text_writes_the_fixed_width_and_round_trips(ctest_t *t) {
    char out[D1_KEY_TEXT_BYTES];
    int64_t samples[4] = {0, ms_2026_12_05_19h + 7, ms_2026_12_05_19h + 250, ms_last_of_2199};
    int64_t back = -1;
    CHECK_EQ_U64(t, d1wire_key_text(ms_2026_12_05_19h + 7, out), D1_KEY_TEXT_BYTES);
    CHECK_EQ_MEM(t, out, sizeof out, "2026-12-05T19:00:00.007", D1_KEY_TEXT_BYTES);
    for (size_t pos = 0; pos < 4; pos++) {
        CHECK_EQ_U64(t, d1wire_key_text(samples[pos], out), D1_KEY_TEXT_BYTES);
        CHECK(t, d1wire_key_ms((core_str_t){out, sizeof out}, &back));
        CHECK_EQ_I64(t, back, samples[pos]);
    }
}

static void t_key_text_refuses_times_outside_1970_to_2199(ctest_t *t) {
    char out[D1_KEY_TEXT_BYTES];
    memset(out, 'x', sizeof out);
    CHECK_EQ_U64(t, d1wire_key_text(-1, out), 0);
    CHECK_EQ_U64(t, d1wire_key_text(ms_last_of_2199 + 1, out), 0);
    CHECK_EQ_U64(t, d1wire_key_text(0, NULL), 0);
    CHECK_EQ_MEM(t, out, 1, "x", 1);
}

static void t_arrival_reads_the_outside_check_shape(ctest_t *t) {
    uint16_t minutes = 0;
    CHECK(t, d1wire_arrival(view("21:30"), &minutes));
    CHECK_EQ_U64(t, minutes, 1290);
    CHECK(t, d1wire_arrival(view("00:00"), &minutes));
    CHECK_EQ_U64(t, minutes, 0);
    CHECK(t, d1wire_arrival(view("29:59"), &minutes));
    CHECK_EQ_U64(t, minutes, 1799);
    CHECK(t, !d1wire_arrival(view("9:30"), &minutes));
    CHECK(t, !d1wire_arrival(view("21:30:00"), &minutes));
    CHECK(t, !d1wire_arrival(view("21.30"), &minutes));
    CHECK(t, !d1wire_arrival(view(" 21:30"), &minutes));
    CHECK(t, !d1wire_arrival(view("30:00"), &minutes));
    CHECK(t, !d1wire_arrival(view("21:60"), &minutes));
    CHECK(t, !d1wire_arrival(view("21:30"), NULL));
}

CTEST_SUITE("d1wire_time",
            {"time_accepts_whole_seconds_with_z_and_with_offset",
             t_time_accepts_whole_seconds_with_z_and_with_offset},
            {"time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds",
             t_time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds},
            {"time_refuses_every_listed_shape", t_time_refuses_every_listed_shape},
            {"time_refuses_null_text_and_null_out", t_time_refuses_null_text_and_null_out},
            {"time_knows_leap_years_and_the_1970_and_2199_edges", t_time_knows_leap_years_and_the_1970_and_2199_edges},
            {"key_reads_exactly_twenty_three_bytes_without_a_zone",
             t_key_reads_exactly_twenty_three_bytes_without_a_zone},
            {"key_text_writes_the_fixed_width_and_round_trips", t_key_text_writes_the_fixed_width_and_round_trips},
            {"key_text_refuses_times_outside_1970_to_2199", t_key_text_refuses_times_outside_1970_to_2199},
            {"arrival_reads_the_outside_check_shape", t_arrival_reads_the_outside_check_shape})
