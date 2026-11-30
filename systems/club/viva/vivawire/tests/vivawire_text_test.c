#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static int64_t cents_of(const char *number) {
    int64_t cents = -999999;
    return viva_cents(text_of(number), &cents) ? cents : -999999;
}

static bool cents_refused(const char *number) {
    int64_t cents = 77;
    return !viva_cents(text_of(number), &cents) && cents == 77;
}

static void t_money_reads_numbers_and_rounds_half_away_from_zero(ctest_t *t) {
    CHECK_EQ_I64(t, cents_of("3.0"), 300);
    CHECK_EQ_I64(t, cents_of("8.8"), 880);
    CHECK_EQ_I64(t, cents_of("12"), 1200);
    CHECK_EQ_I64(t, cents_of("0.004"), 0);
    CHECK_EQ_I64(t, cents_of("0.005"), 1);
    CHECK_EQ_I64(t, cents_of("-0.005"), -1);
    CHECK_EQ_I64(t, cents_of("-1.005"), -101);
    CHECK_EQ_I64(t, cents_of("-0"), 0);
    CHECK_EQ_I64(t, cents_of("2.999999"), 300);
    CHECK_EQ_I64(t, cents_of("1234567890123"), 123456789012300);
}

static void t_money_refuses_other_number_shapes(ctest_t *t) {
    CHECK(t, cents_refused("12345678901234"));
    CHECK(t, cents_refused("1.1234567"));
    CHECK(t, cents_refused("1."));
    CHECK(t, cents_refused(".5"));
    CHECK(t, cents_refused("1e2"));
    CHECK(t, cents_refused("+1"));
    CHECK(t, cents_refused("--1"));
    CHECK(t, cents_refused(""));
    CHECK(t, cents_refused("1,5"));
    CHECK(t, !viva_cents(text_of("1"), NULL));
}

static int64_t time_of(const char *text) {
    int64_t utc = -1;
    return viva_time_utc(text_of(text), &utc) ? utc : -1;
}

static void t_times_need_a_zone_and_accept_a_fraction_of_up_to_seven_digits(ctest_t *t) {
    CHECK_EQ_I64(t, time_of("2026-11-28T23:59:20.117+02:00"), 1795903160);
    CHECK_EQ_I64(t, time_of("2026-07-12T12:00:00Z"), 1783857600);
    CHECK_EQ_I64(t, time_of("2026-07-12T15:00:00+03:00"), 1783857600);
    CHECK_EQ_I64(t, time_of("2026-07-12T09:30:00-02:30"), 1783857600);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:00:00.1234567Z"), 1795860000);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:00:00.12345678Z"), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:00:00."), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:00:00"), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:00:00+0200"), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28 10:00:00Z"), -1);
    CHECK_EQ_I64(t, time_of("2026-02-30T10:00:00Z"), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28T24:00:00Z"), -1);
    CHECK_EQ_I64(t, time_of("2026-11-28T10:60:00Z"), -1);
    CHECK_EQ_I64(t, time_of("1970-01-01T00:00:00Z"), -1);
    CHECK(t, !viva_time_utc(text_of("2026-11-28T10:00:00Z"), NULL));
}

static bool local_is(int64_t utc, const char *expected) {
    char out[32];
    size_t len = viva_local_text(utc, out, sizeof out);
    return len == 19 && memcmp(out, expected, len) == 0;
}

static bool offset_is(int64_t utc, const char *expected) {
    char out[32];
    size_t len = viva_offset_text(utc, out, sizeof out);
    return len == 25 && memcmp(out, expected, len) == 0;
}

static void t_local_text_follows_sofia_time_in_winter_and_summer(ctest_t *t) {
    char out[32];
    CHECK(t, local_is(VIVAFX_WINTER_FROM, "2026-11-28T12:00:00"));
    CHECK(t, local_is(VIVAFX_SUMMER_FROM, "2026-07-12T12:00:00"));
    CHECK(t, local_is(1774745999, "2026-03-29T02:59:59"));
    CHECK(t, local_is(1774746000, "2026-03-29T04:00:00"));
    CHECK_EQ_U64(t, viva_local_text(VIVAFX_WINTER_FROM, out, 18), 0);
    CHECK_EQ_U64(t, viva_local_text(0, out, sizeof out), 0);
    CHECK_EQ_U64(t, viva_local_text(-5, out, sizeof out), 0);
    CHECK_EQ_U64(t, viva_local_text(VIVAFX_WINTER_FROM, NULL, sizeof out), 0);
}

static void t_offset_text_carries_the_offset_of_that_moment(ctest_t *t) {
    char out[32];
    CHECK(t, offset_is(VIVAFX_WINTER_FROM, "2026-11-28T12:00:00+02:00"));
    CHECK(t, offset_is(VIVAFX_SUMMER_FROM, "2026-07-12T12:00:00+03:00"));
    CHECK(t, offset_is(1774745999, "2026-03-29T02:59:59+02:00"));
    CHECK(t, offset_is(1774746000, "2026-03-29T04:00:00+03:00"));
    CHECK_EQ_U64(t, viva_offset_text(VIVAFX_WINTER_FROM, out, 24), 0);
    CHECK_EQ_U64(t, viva_offset_text(0, out, sizeof out), 0);
}

static void t_status_letters_map_to_card_statuses(ctest_t *t) {
    CHECK_EQ_U64(t, viva_status_code(text_of("F")), CARDPAY_STATUS_FINISHED);
    CHECK_EQ_U64(t, viva_status_code(text_of("E")), CARDPAY_STATUS_ERROR);
    CHECK_EQ_U64(t, viva_status_code(text_of("A")), CARDPAY_STATUS_PENDING);
    CHECK_EQ_U64(t, viva_status_code(text_of("R")), CARDPAY_STATUS_REFUNDED);
    CHECK_EQ_U64(t, viva_status_code(text_of("X")), CARDPAY_STATUS_CANCELLED);
    CHECK_EQ_U64(t, viva_status_code(text_of("M")), CARDPAY_STATUS_DISPUTED);
    CHECK_EQ_U64(t, viva_status_code(text_of("MA")), CARDPAY_STATUS_DISPUTED);
    CHECK_EQ_U64(t, viva_status_code(text_of("MW")), CARDPAY_STATUS_DISPUTED);
    CHECK_EQ_U64(t, viva_status_code(text_of("M1")), CARDPAY_STATUS_OTHER);
    CHECK_EQ_U64(t, viva_status_code(text_of("MAB")), CARDPAY_STATUS_OTHER);
    CHECK_EQ_U64(t, viva_status_code(text_of("FF")), CARDPAY_STATUS_OTHER);
    CHECK_EQ_U64(t, viva_status_code(text_of("Q")), CARDPAY_STATUS_OTHER);
    CHECK_EQ_U64(t, viva_status_code(text_of("f")), CARDPAY_STATUS_OTHER);
    CHECK_EQ_U64(t, viva_status_code(text_of("")), 0);
}

static void t_cut_text_stops_on_a_character_boundary(ctest_t *t) {
    core_str_t cyrillic = text_of("ab\xD0\x96\xD0\x96");
    core_str_t none = {NULL, 4};
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 3), 2);
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 4), 4);
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 5), 4);
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 6), 6);
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 60), 6);
    CHECK_EQ_U64(t, viva_cut_text(cyrillic, 0), 0);
    CHECK_EQ_U64(t, viva_cut_text(none, 9), 0);
}

static bool basic_is(const char *user, const char *password, size_t cap, const char *expected) {
    char out[64];
    size_t len = 0;
    if (!viva_basic_auth(text_of(user), text_of(password), out, cap, &len)) return expected == NULL;
    return expected != NULL && len == strlen(expected) && memcmp(out, expected, len) == 0;
}

static void t_basic_auth_is_standard_base64_with_padding(ctest_t *t) {
    CHECK(t, basic_is("example-merchant", "example-key", 64, "Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ=="));
    CHECK(t, basic_is("a", "b", 64, "Basic YTpi"));
    CHECK(t, basic_is("ab", "c", 64, "Basic YWI6Yw=="));
    CHECK(t, basic_is("abc", "d", 64, "Basic YWJjOmQ="));
    CHECK(t, basic_is("a", "b", 10, "Basic YTpi"));
    CHECK(t, basic_is("a", "b", 9, NULL));
    CHECK(t, basic_is("", "b", 64, NULL));
    CHECK(t, basic_is("a", "", 64, NULL));
}

static bool terminals_are(const char *text, uint8_t expected_count, uint32_t first, uint32_t last) {
    uint32_t terminals[VIVA_TERMINALS_MAX];
    uint8_t count = 99;
    if (!viva_terminals_parse(text_of(text), terminals, &count)) return expected_count == 0 && count == 99;
    return count == expected_count && terminals[0] == first && terminals[count - 1] == last;
}

static void t_terminal_lists_are_strict(ctest_t *t) {
    CHECK(t, terminals_are("16000001,16000002", 2, 16000001, 16000002));
    CHECK(t, terminals_are("4294967295", 1, 4294967295u, 4294967295u));
    CHECK(t, terminals_are("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16", 16, 1, 16));
    CHECK(t, terminals_are("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17", 0, 0, 0));
    CHECK(t, terminals_are("", 0, 0, 0));
    CHECK(t, terminals_are("1,,2", 0, 0, 0));
    CHECK(t, terminals_are("1, 2", 0, 0, 0));
    CHECK(t, terminals_are("1,", 0, 0, 0));
    CHECK(t, terminals_are("0", 0, 0, 0));
    CHECK(t, terminals_are("01", 0, 0, 0));
    CHECK(t, terminals_are("4294967296", 0, 0, 0));
    CHECK(t, terminals_are("5,5", 0, 0, 0));
    CHECK(t, terminals_are("-5", 0, 0, 0));
}

static void t_start_day_reads_the_key_or_goes_seven_days_back(ctest_t *t) {
    club_config_t config;
    int32_t day = -1;
    vivafx_config_default();
    config = vivafx_config();
    CHECK(t, viva_start_day(&config, VIVAFX_WINTER_NOW, &day));
    CHECK_EQ_I64(t, day, 20780);
    vivafx_config_set("VIVA_SALES_FROM", "2026-11-28");
    CHECK(t, viva_start_day(&config, VIVAFX_WINTER_NOW, &day));
    CHECK_EQ_I64(t, day, 20785);
    vivafx_config_set("VIVA_SALES_FROM", "2026-13-01");
    CHECK(t, !viva_start_day(&config, VIVAFX_WINTER_NOW, &day));
    vivafx_config_set("VIVA_SALES_FROM", "28.11.2026");
    CHECK(t, !viva_start_day(&config, VIVAFX_WINTER_NOW, &day));
    CHECK(t, !viva_start_day(NULL, VIVAFX_WINTER_NOW, &day));
    CHECK(t, !viva_start_day(&config, 0, &day));
    CHECK_EQ_I64(t, day, 20785);
}

CTEST_SUITE("vivawire_text",
            {"money_reads_numbers_and_rounds_half_away_from_zero", t_money_reads_numbers_and_rounds_half_away_from_zero},
            {"money_refuses_other_number_shapes", t_money_refuses_other_number_shapes},
            {"times_need_a_zone_and_accept_a_fraction_of_up_to_seven_digits",
             t_times_need_a_zone_and_accept_a_fraction_of_up_to_seven_digits},
            {"local_text_follows_sofia_time_in_winter_and_summer", t_local_text_follows_sofia_time_in_winter_and_summer},
            {"offset_text_carries_the_offset_of_that_moment", t_offset_text_carries_the_offset_of_that_moment},
            {"status_letters_map_to_card_statuses", t_status_letters_map_to_card_statuses},
            {"cut_text_stops_on_a_character_boundary", t_cut_text_stops_on_a_character_boundary},
            {"basic_auth_is_standard_base64_with_padding", t_basic_auth_is_standard_base64_with_padding},
            {"terminal_lists_are_strict", t_terminal_lists_are_strict},
            {"start_day_reads_the_key_or_goes_seven_days_back", t_start_day_reads_the_key_or_goes_seven_days_back})
