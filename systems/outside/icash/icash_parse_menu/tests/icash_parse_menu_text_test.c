#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool cents_are(const char *literal, int64_t expected) {
    int64_t cents = -1;
    return icash_parse_menu_cents(text(literal), &cents) && cents == expected;
}

static bool cents_refused(const char *literal) {
    int64_t cents = 0;
    return !icash_parse_menu_cents(text(literal), &cents);
}

typedef struct cents_case {
    const char *literal;
    int64_t cents;
} cents_case;

static const cents_case rounded[] = {
    {"6.50", 650},  {"9.000000", 900}, {"0.005", 1},   {"-0.005", -1},  {"0.0049", 0},
    {"-0.0049", 0}, {"2.345", 235},    {"12", 1200},   {"007.1", 710},  {"9999999999999.999999", 1000000000000000},
};

static const char *const refused[] = {"", "-", ".5", "5.", "+1", "1e2", "1.2345678", "12345678901234", "1,5", " 1"};

static void t_cents_round_half_away_from_zero(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rounded / sizeof rounded[0]; index++) {
        CHECK(test, cents_are(rounded[index].literal, rounded[index].cents));
    }
}

static void t_cents_refuse_what_the_money_pattern_does_not_match(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, cents_refused(refused[index]));
    }
}

static void t_cut_ends_on_a_character_boundary(ctest_t *test) {
    core_str_t cyrillic = text("Лимонада");
    CHECK_EQ_U64(test, icash_parse_menu_cut(cyrillic, 5), 4);
    CHECK_EQ_U64(test, icash_parse_menu_cut(cyrillic, 6), 6);
    CHECK_EQ_U64(test, icash_parse_menu_cut(cyrillic, 1), 0);
    CHECK_EQ_U64(test, icash_parse_menu_cut(cyrillic, 100), cyrillic.len);
    CHECK_EQ_U64(test, icash_parse_menu_cut(text("abcdef"), 4), 4);
    CHECK_EQ_U64(test, icash_parse_menu_cut(text("a€b"), 3), 1);
    CHECK_EQ_U64(test, icash_parse_menu_cut(text("abc"), 0), 0);
}

static void t_a_reason_turns_control_bytes_into_spaces(ctest_t *test) {
    char reason[ICASH_REASON_BYTES];
    core_str_t raw = {"a\tb\x7f" "c\x01", 6};
    CHECK_EQ_U64(test, icash_parse_menu_reason(raw, reason), 6);
    CHECK(test, memcmp(reason, "a b c ", 7) == 0);
}

CTEST_SUITE("icash_parse_menu_text",
            {"cents_round_half_away_from_zero", t_cents_round_half_away_from_zero},
            {"cents_refuse_what_the_money_pattern_does_not_match", t_cents_refuse_what_the_money_pattern_does_not_match},
            {"cut_ends_on_a_character_boundary", t_cut_ends_on_a_character_boundary},
            {"a_reason_turns_control_bytes_into_spaces", t_a_reason_turns_control_bytes_into_spaces})
