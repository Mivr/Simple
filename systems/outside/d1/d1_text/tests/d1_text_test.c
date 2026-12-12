#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_text/d1_text.h"

static const int64_t ms_evening = 1800127800000;
static const int64_t ms_last_of_2199 = 7258118399999;

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static bool time_is(const char *text, int64_t want) {
    int64_t millis = -1;
    return d1_text_time_ms(view(text), &millis) && millis == want;
}

static bool time_refused(const char *text) {
    int64_t millis = 12345;
    return !d1_text_time_ms(view(text), &millis) && millis == 12345;
}

static void t_time_accepts_whole_seconds_with_z_and_with_offset(ctest_t *test) {
    CHECK(test, time_is("2027-01-16T19:30:00Z", ms_evening));
    CHECK(test, time_is("2027-01-16T19:30:00+00:00", ms_evening));
}

static void t_time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds(ctest_t *test) {
    CHECK(test, time_is("2027-01-16T19:30:00.5Z", ms_evening + 500));
    CHECK(test, time_is("2027-01-16T19:30:00.12Z", ms_evening + 120));
    CHECK(test, time_is("2027-01-16T19:30:00.123Z", ms_evening + 123));
    CHECK(test, time_is("2027-01-16T19:30:00.1239Z", ms_evening + 123));
    CHECK(test, time_is("2027-01-16T19:30:00.999999+00:00", ms_evening + 999));
    CHECK(test, time_is("2027-01-16T19:30:00.000Z", ms_evening));
}

static const char *const refused_shapes[] = {
    "2027-01-16t19:30:00Z",
    "2027-01-16T19:30:00z",
    "2027-01-16 19:30:00Z",
    "2027-01-16T19:30Z",
    "2027-01-16T24:00:00Z",
    "2027-01-16T19:30:60Z",
    "2027-01-16T19:60:00Z",
    "2027-01-16T19:30:00.Z",
    "2027-01-16T19:30:00.1234567Z",
    "2027-01-16T19:30:00+02:00",
    "2027-01-16T19:30:00-00:00",
    "2027-01-16T19:30:00+0000",
    " 2027-01-16T19:30:00Z",
    "2027-01-16T19:30:00Z ",
    "2027-01-16T19:30:00",
    "",
};

static void t_time_refuses_every_listed_shape(ctest_t *test) {
    for (size_t place = 0; place < sizeof refused_shapes / sizeof refused_shapes[0]; place++) {
        CHECK(test, time_refused(refused_shapes[place]));
    }
}

static void t_time_knows_leap_years_and_the_1970_and_2199_edges(ctest_t *test) {
    CHECK(test, time_is("2024-02-29T00:00:00Z", 1709164800000));
    CHECK(test, time_is("2000-02-29T00:00:00Z", 951782400000));
    CHECK(test, time_refused("2100-02-29T00:00:00Z"));
    CHECK(test, time_refused("2027-02-29T00:00:00Z"));
    CHECK(test, time_is("1970-01-01T00:00:00Z", 0));
    CHECK(test, time_is("2199-12-31T23:59:59.999Z", ms_last_of_2199));
    CHECK(test, time_refused("1969-12-31T23:59:59Z"));
    CHECK(test, time_refused("2200-01-01T00:00:00Z"));
}

static void t_key_reads_exactly_twenty_three_bytes_without_a_zone(ctest_t *test) {
    int64_t millis = 0;
    CHECK(test, d1_text_key_ms(view("2027-01-16T19:30:00.250"), &millis));
    CHECK_EQ_I64(test, millis, ms_evening + 250);
    CHECK(test, !d1_text_key_ms(view("2027-01-16T19:30:00.25"), &millis));
    CHECK(test, !d1_text_key_ms(view("2027-01-16T19:30:00.250Z"), &millis));
    CHECK(test, !d1_text_key_ms(view("2027-01-16T19:30:00Z"), &millis));
    CHECK(test, !d1_text_key_ms(view("2027-01-16T24:00:00.000"), &millis));
    CHECK(test, !d1_text_key_ms(view("2027-01-16 19:30:00.000"), &millis));
    CHECK(test, !d1_text_key_ms(view("2027-01-16T19:30:00.25x"), &millis));
}

static void t_arrival_reads_the_outside_check_shape(ctest_t *test) {
    uint16_t minutes = 0;
    CHECK(test, d1_text_arrival(view("22:15"), &minutes));
    CHECK_EQ_U64(test, minutes, 1335);
    CHECK(test, d1_text_arrival(view("00:00"), &minutes));
    CHECK_EQ_U64(test, minutes, 0);
    CHECK(test, d1_text_arrival(view("29:59"), &minutes));
    CHECK_EQ_U64(test, minutes, 1799);
}

static void t_arrival_refuses_every_other_shape(ctest_t *test) {
    uint16_t minutes = 0;
    CHECK(test, !d1_text_arrival(view("9:15"), &minutes));
    CHECK(test, !d1_text_arrival(view("22:15:00"), &minutes));
    CHECK(test, !d1_text_arrival(view("22.15"), &minutes));
    CHECK(test, !d1_text_arrival(view(" 22:15"), &minutes));
    CHECK(test, !d1_text_arrival(view("30:00"), &minutes));
    CHECK(test, !d1_text_arrival(view("22:60"), &minutes));
    CHECK(test, !d1_text_arrival((core_str_t){NULL, 5}, &minutes));
}

static void t_uuid_reads_lower_case_hex_only(ctest_t *test) {
    uint8_t ident[D1_TEXT_ID_BYTES];
    uint8_t want[D1_TEXT_ID_BYTES] = {0xc0, 0xc1, 0xc2, 0xc3, 0xd0, 0xd1, 0x4e, 0x0e,
                                 0x9f, 0x0f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0x01};
    CHECK(test, d1_text_uuid(view("c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401"), ident));
    CHECK_EQ_MEM(test, ident, sizeof ident, want, sizeof want);
    CHECK(test, !d1_text_uuid(view("C0C1C2C3-D0D1-4E0E-9F0F-A0A1A2A3A401"), ident));
    CHECK(test, !d1_text_uuid(view("c0c1c2c3d0d14e0e9f0fa0a1a2a3a401"), ident));
    CHECK(test, !d1_text_uuid(view("c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a40"), ident));
    CHECK(test, !d1_text_uuid(view("c0c1c2c3-d0d1-4e0e-9f0f_a0a1a2a3a401"), ident));
    CHECK(test, !d1_text_uuid(view("c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a4g1"), ident));
}

static void t_notes_hash_is_fnv_1a_64(ctest_t *test) {
    CHECK_EQ_U64(test, d1_text_notes_hash(view("")), 0xcbf29ce484222325u);
    CHECK_EQ_U64(test, d1_text_notes_hash((core_str_t){NULL, 0}), 0xcbf29ce484222325u);
    CHECK_EQ_U64(test, d1_text_notes_hash(view("a")), 0xaf63dc4c8601ec8cu);
    CHECK_EQ_U64(test, d1_text_notes_hash(view("foobar")), 0x85944171f73967e8u);
}

static void t_cut_never_splits_a_character(ctest_t *test) {
    CHECK_EQ_U64(test, d1_text_cut(view("ЯЯЯ"), 5).len, 4);
    CHECK_EQ_U64(test, d1_text_cut(view("ЯЯЯ"), 6).len, 6);
    CHECK_EQ_U64(test, d1_text_cut(view("€€"), 5).len, 3);
    CHECK_EQ_U64(test, d1_text_cut(view("ab"), 1).len, 1);
}

CTEST_SUITE("d1_text",
            {"time_accepts_whole_seconds_with_z_and_with_offset",
             t_time_accepts_whole_seconds_with_z_and_with_offset},
            {"time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds",
             t_time_accepts_fractions_of_one_to_six_digits_cut_to_milliseconds},
            {"time_refuses_every_listed_shape", t_time_refuses_every_listed_shape},
            {"time_knows_leap_years_and_the_1970_and_2199_edges",
             t_time_knows_leap_years_and_the_1970_and_2199_edges},
            {"key_reads_exactly_twenty_three_bytes_without_a_zone",
             t_key_reads_exactly_twenty_three_bytes_without_a_zone},
            {"arrival_reads_the_outside_check_shape", t_arrival_reads_the_outside_check_shape},
            {"arrival_refuses_every_other_shape", t_arrival_refuses_every_other_shape},
            {"uuid_reads_lower_case_hex_only", t_uuid_reads_lower_case_hex_only},
            {"notes_hash_is_fnv_1a_64", t_notes_hash_is_fnv_1a_64},
            {"cut_never_splits_a_character", t_cut_never_splits_a_character})
