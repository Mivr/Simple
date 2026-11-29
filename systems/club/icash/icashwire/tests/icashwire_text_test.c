#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/icashwire.h"

static const char vector_tag[] = "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A";

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static void t_signature_matches_the_independently_computed_vector(ctest_t *t) {
    char hex[64];
    CHECK(t, icash_sign(text("s3cret"), 1764964800, text("4711"), text("k3y"), hex));
    CHECK_EQ_MEM(t, hex, sizeof hex, vector_tag, 64);
}

static void t_signature_is_upper_case_hex(ctest_t *t) {
    char hex[64];
    size_t index;
    bool upper = true;
    CHECK(t, icash_sign(text("another-fake-secret"), 1764964801, text("88"), text("key-two"), hex));
    for (index = 0; index < sizeof hex; index++) {
        if (!((hex[index] >= '0' && hex[index] <= '9') || (hex[index] >= 'A' && hex[index] <= 'F'))) upper = false;
    }
    CHECK(t, upper);
}

static void t_signature_refuses_null_zero_nonce_and_empty_parts(ctest_t *t) {
    char hex[64];
    memset(hex, 'z', sizeof hex);
    CHECK(t, !icash_sign(text("s3cret"), 1764964800, text("4711"), text("k3y"), NULL));
    CHECK(t, !icash_sign(text("s3cret"), 0, text("4711"), text("k3y"), hex));
    CHECK(t, !icash_sign(text("s3cret"), -5, text("4711"), text("k3y"), hex));
    CHECK(t, !icash_sign(text(""), 1764964800, text("4711"), text("k3y"), hex));
    CHECK(t, !icash_sign(text("s3cret"), 1764964800, text(""), text("k3y"), hex));
    CHECK(t, !icash_sign(text("s3cret"), 1764964800, text("4711"), text(""), hex));
    CHECK_EQ_U64(t, hex[0], 'z');
}

static bool cents_are(const char *decimal, int64_t expected) {
    int64_t cents = 0x5555;
    return icash_cents(text(decimal), &cents) && cents == expected;
}

static bool cents_refused(const char *decimal) {
    int64_t cents = 0x5555;
    return !icash_cents(text(decimal), &cents) && cents == 0x5555;
}

static void t_cents_round_half_away_from_zero(ctest_t *t) {
    CHECK(t, cents_are("6.50", 650));
    CHECK(t, cents_are("9.000000", 900));
    CHECK(t, cents_are("0.005", 1));
    CHECK(t, cents_are("-0.005", -1));
    CHECK(t, cents_are("0.0049", 0));
    CHECK(t, cents_are("-0.0049", 0));
    CHECK(t, cents_are("2.345", 235));
    CHECK(t, cents_are("12", 1200));
    CHECK(t, cents_are("007.1", 710));
    CHECK(t, cents_are("9999999999999.999999", 1000000000000000));
}

static void t_cents_refuse_what_the_money_pattern_does_not_match(ctest_t *t) {
    CHECK(t, cents_refused(""));
    CHECK(t, cents_refused("-"));
    CHECK(t, cents_refused(".5"));
    CHECK(t, cents_refused("5."));
    CHECK(t, cents_refused("+1"));
    CHECK(t, cents_refused("1e2"));
    CHECK(t, cents_refused("1.2345678"));
    CHECK(t, cents_refused("12345678901234"));
    CHECK(t, cents_refused("1,5"));
    CHECK(t, cents_refused(" 1"));
    CHECK(t, !icash_cents(text("1"), NULL));
}

static bool local_is(const char *wall, int64_t expected) {
    int64_t utc = 0;
    return icash_local_utc(text(wall), &utc) && utc == expected;
}

static void t_local_time_reads_winter_and_summer_wall_time(ctest_t *t) {
    CHECK(t, local_is("2025-12-05 22:00:00", 1764964800));
    CHECK(t, local_is("2025-07-01 23:00:00", 1751400000));
    CHECK(t, local_is("2025-12-05 00:00:00", 1764885600));
}

static void t_local_time_follows_eutime_on_the_skipped_and_repeated_hour(ctest_t *t) {
    CHECK(t, local_is("2025-03-30 03:00:00", 1743296400));
    CHECK(t, local_is("2025-03-30 03:30:00", 1743298200));
    CHECK(t, local_is("2025-03-30 04:00:00", 1743296400));
    CHECK(t, local_is("2025-10-26 03:30:00", 1761438600));
    CHECK(t, local_is("2025-10-26 04:30:00", 1761445800));
}

static void t_local_time_refuses_no_time_and_bad_text(ctest_t *t) {
    int64_t utc = 77;
    CHECK(t, !icash_local_utc(text("0000-00-00 00:00:00"), &utc));
    CHECK(t, !icash_local_utc(text(""), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 24:00:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 22:60:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 22:00:60"), &utc));
    CHECK(t, !icash_local_utc(text("2025-02-29 10:00:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05T22:00:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 22:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 22:00:000"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 2a:00:00"), &utc));
    CHECK(t, !icash_local_utc(text("2025-12-05 22:00:00"), NULL));
    CHECK_EQ_I64(t, utc, 77);
}

static bool local_text_is(int64_t utc, const char *expected) {
    char out[24];
    size_t written;
    memset(out, 0, sizeof out);
    written = icash_local_text(utc, out, sizeof out);
    return written == 19 && strcmp(out, expected) == 0;
}

static void t_local_text_writes_wall_time_in_winter_and_summer(ctest_t *t) {
    CHECK(t, local_text_is(1764964800, "2025-12-05 22:00:00"));
    CHECK(t, local_text_is(1751400000, "2025-07-01 23:00:00"));
    CHECK(t, local_text_is(1764360000, "2025-11-28 22:00:00"));
    CHECK(t, local_text_is(1743296399, "2025-03-30 02:59:59"));
    CHECK(t, local_text_is(1743296400, "2025-03-30 04:00:00"));
}

static void t_local_text_refuses_small_room_and_non_positive_time(ctest_t *t) {
    char out[19];
    CHECK_EQ_U64(t, icash_local_text(1764964800, out, 18), 0);
    CHECK_EQ_U64(t, icash_local_text(1764964800, NULL, 19), 0);
    CHECK_EQ_U64(t, icash_local_text(0, out, sizeof out), 0);
    CHECK_EQ_U64(t, icash_local_text(-60, out, sizeof out), 0);
    CHECK_EQ_U64(t, icash_local_text(1764964800, out, sizeof out), 19);
}

static void t_cut_ends_on_a_character_boundary(ctest_t *t) {
    core_str_t cyrillic = text("Лимонада");
    CHECK_EQ_U64(t, icash_cut_text(cyrillic, 5), 4);
    CHECK_EQ_U64(t, icash_cut_text(cyrillic, 6), 6);
    CHECK_EQ_U64(t, icash_cut_text(cyrillic, 1), 0);
    CHECK_EQ_U64(t, icash_cut_text(cyrillic, 100), cyrillic.len);
    CHECK_EQ_U64(t, icash_cut_text(text("abcdef"), 4), 4);
    CHECK_EQ_U64(t, icash_cut_text(text("a€b"), 3), 1);
    CHECK_EQ_U64(t, icash_cut_text(text("abc"), 0), 0);
}

CTEST_SUITE("icashwire_text",
            {"signature_matches_the_independently_computed_vector", t_signature_matches_the_independently_computed_vector},
            {"signature_is_upper_case_hex", t_signature_is_upper_case_hex},
            {"signature_refuses_null_zero_nonce_and_empty_parts", t_signature_refuses_null_zero_nonce_and_empty_parts},
            {"cents_round_half_away_from_zero", t_cents_round_half_away_from_zero},
            {"cents_refuse_what_the_money_pattern_does_not_match", t_cents_refuse_what_the_money_pattern_does_not_match},
            {"local_time_reads_winter_and_summer_wall_time", t_local_time_reads_winter_and_summer_wall_time},
            {"local_time_follows_eutime_on_the_skipped_and_repeated_hour",
             t_local_time_follows_eutime_on_the_skipped_and_repeated_hour},
            {"local_time_refuses_no_time_and_bad_text", t_local_time_refuses_no_time_and_bad_text},
            {"local_text_writes_wall_time_in_winter_and_summer", t_local_text_writes_wall_time_in_winter_and_summer},
            {"local_text_refuses_small_room_and_non_positive_time", t_local_text_refuses_small_room_and_non_positive_time},
            {"cut_ends_on_a_character_boundary", t_cut_ends_on_a_character_boundary})
