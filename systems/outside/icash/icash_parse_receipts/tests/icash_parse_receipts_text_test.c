#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool cents_are(const char *literal, int64_t expected) {
    int64_t cents = -1;
    return icash_parse_receipts_cents(text(literal), &cents) && cents == expected;
}

static bool cents_refused(const char *literal) {
    int64_t cents = 0;
    return !icash_parse_receipts_cents(text(literal), &cents);
}

static bool units_are(const char *literal, int64_t expected) {
    int64_t units = -1;
    return icash_parse_receipts_units(text(literal), &units) && units == expected;
}

static bool local_is(const char *literal, int64_t expected) {
    int64_t utc = 0;
    return icash_parse_receipts_local_utc(text(literal), &utc) && utc == expected;
}

static bool local_refused(const char *literal) {
    int64_t utc = 77;
    return !icash_parse_receipts_local_utc(text(literal), &utc) && utc == 77;
}

typedef struct number_case {
    const char *literal;
    int64_t value;
} number_case;

static const number_case rounded[] = {
    {"6.50", 650},  {"9.000000", 900}, {"0.005", 1},   {"-0.005", -1},  {"0.0049", 0},
    {"-0.0049", 0}, {"2.345", 235},    {"12", 1200},   {"007.1", 710},  {"9999999999999.999999", 1000000000000000},
};

static const char *const refused[] = {"", "-", ".5", "5.", "+1", "1e2", "1.2345678", "12345678901234", "1,5", " 1"};

static const number_case units[] = {
    {"2.00000", 200000}, {"1.5", 150000}, {"0.000005", 1}, {"-0.000005", -1}, {"0.000004", 0}, {"3", 300000},
};

static void t_cents_round_half_away_from_zero(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rounded / sizeof rounded[0]; index++) {
        CHECK(test, cents_are(rounded[index].literal, rounded[index].value));
    }
}

static void t_cents_refuse_what_the_money_pattern_does_not_match(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, cents_refused(refused[index]));
    }
}

static void t_units_keep_five_places_rounded_half_away_from_zero(ctest_t *test) {
    int64_t value = 0;
    for (uint32_t index = 0; index < sizeof units / sizeof units[0]; index++) {
        CHECK(test, units_are(units[index].literal, units[index].value));
    }
    CHECK(test, !icash_parse_receipts_units(text("1.2345678"), &value));
    CHECK(test, !icash_parse_receipts_units(text("x"), &value));
}

static void t_local_time_reads_winter_and_summer_wall_time(ctest_t *test) {
    CHECK(test, local_is("2025-12-05 22:00:00", 1764964800));
    CHECK(test, local_is("2025-07-01 23:00:00", 1751400000));
    CHECK(test, local_is("2025-12-05 00:00:00", 1764885600));
}

static void t_local_time_follows_eutime_on_the_skipped_and_repeated_hour(ctest_t *test) {
    CHECK(test, local_is("2025-03-30 03:00:00", 1743296400));
    CHECK(test, local_is("2025-03-30 03:30:00", 1743298200));
    CHECK(test, local_is("2025-03-30 04:00:00", 1743296400));
    CHECK(test, local_is("2025-10-26 03:30:00", 1761438600));
    CHECK(test, local_is("2025-10-26 04:30:00", 1761445800));
}

static void t_local_time_refuses_no_time_and_bad_text(ctest_t *test) {
    static const char *const bad[] = {
        "0000-00-00 00:00:00", "",
        "2025-12-05 24:00:00", "2025-12-05 22:60:00",
        "2025-12-05 22:00:60", "2025-02-29 10:00:00",
        "2025-12-05T22:00:00", "2025-12-05 22:00",
        "2025-12-05 22:00:000", "2025-12-05 2a:00:00",
    };
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, local_refused(bad[index]));
}

static void t_digits_take_an_unsigned_32_bit_count(ctest_t *test) {
    uint32_t value = 0;
    CHECK(test, icash_parse_receipts_digits(text("4294967295"), &value));
    CHECK_EQ_U64(test, value, UINT32_MAX);
    CHECK(test, !icash_parse_receipts_digits(text("4294967296"), &value));
    CHECK(test, !icash_parse_receipts_digits(text("12345678901"), &value));
    CHECK(test, !icash_parse_receipts_digits(text("-1"), &value));
    CHECK(test, !icash_parse_receipts_digits(text(""), &value));
    CHECK(test, !icash_parse_receipts_digits(text("1.0"), &value));
}

static void t_clamp_keeps_a_value_in_32_bits(ctest_t *test) {
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(INT64_MAX), INT32_MAX);
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(INT64_MIN), INT32_MIN);
    CHECK_EQ_I64(test, icash_parse_receipts_clamp(-5), -5);
}

static void t_messages_are_classed_as_the_old_parser_did(ctest_t *test) {
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Session expired")), RECEIPTS_MESSAGE_SESSION_LOST);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Missing value for ses")), RECEIPTS_MESSAGE_SESSION_LOST);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Session expired!")), RECEIPTS_MESSAGE_OTHER);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Access denied!")), RECEIPTS_MESSAGE_ACCESS_DENIED);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Authentication Error")), RECEIPTS_MESSAGE_ACCESS_DENIED);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("Bad signature or nonce")), RECEIPTS_MESSAGE_BAD_SIGNATURE);
    CHECK_EQ_U64(test, icash_parse_receipts_message_class(text("")), RECEIPTS_MESSAGE_OTHER);
}

CTEST_SUITE("icash_parse_receipts_text",
            {"cents_round_half_away_from_zero", t_cents_round_half_away_from_zero},
            {"cents_refuse_what_the_money_pattern_does_not_match", t_cents_refuse_what_the_money_pattern_does_not_match},
            {"units_keep_five_places_rounded_half_away_from_zero", t_units_keep_five_places_rounded_half_away_from_zero},
            {"local_time_reads_winter_and_summer_wall_time", t_local_time_reads_winter_and_summer_wall_time},
            {"local_time_follows_eutime_on_the_skipped_and_repeated_hour",
             t_local_time_follows_eutime_on_the_skipped_and_repeated_hour},
            {"local_time_refuses_no_time_and_bad_text", t_local_time_refuses_no_time_and_bad_text},
            {"digits_take_an_unsigned_32_bit_count", t_digits_take_an_unsigned_32_bit_count},
            {"clamp_keeps_a_value_in_32_bits", t_clamp_keeps_a_value_in_32_bits},
            {"messages_are_classed_as_the_old_parser_did", t_messages_are_classed_as_the_old_parser_did})
