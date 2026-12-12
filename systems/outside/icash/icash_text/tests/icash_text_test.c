#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_text/icash_text.h"

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool cents_are(const char *literal, int64_t expected) {
    int64_t cents = -1;
    return icash_text_cents(text(literal), &cents) && cents == expected;
}

static bool cents_refused(const char *literal) {
    int64_t cents = 0;
    return !icash_text_cents(text(literal), &cents);
}

static bool digits_are(const char *literal, uint32_t expected) {
    uint32_t value = 0;
    return icash_text_digits(text(literal), &value) && value == expected;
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

static const char *const digits_refused[] = {"", "-1", "4294967296", "00000000001", "12a", " 1", "1.0", "99999999999"};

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

static void t_digits_read_a_u32_and_nothing_else(ctest_t *test) {
    uint32_t value = 7;
    CHECK(test, digits_are("0", 0));
    CHECK(test, digits_are("0000000042", 42));
    CHECK(test, digits_are("4294967295", UINT32_MAX));
    for (uint32_t index = 0; index < sizeof digits_refused / sizeof digits_refused[0]; index++) {
        CHECK(test, !icash_text_digits(text(digits_refused[index]), &value));
    }
    CHECK_EQ_U64(test, value, 7);
}

static void t_cut_ends_on_a_character_boundary(ctest_t *test) {
    core_str_t cyrillic = text("Лимонада");
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 5), 4);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 6), 6);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 1), 0);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 100), cyrillic.len);
    CHECK_EQ_U64(test, icash_text_cut(text("abcdef"), 4), 4);
    CHECK_EQ_U64(test, icash_text_cut(text("a€b"), 3), 1);
    CHECK_EQ_U64(test, icash_text_cut(text("abc"), 0), 0);
}

static void t_parts_split_on_commas(ctest_t *test) {
    core_str_t rest = text("1,22,"), part;
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 1 && memcmp(part.ptr, "1", 1) == 0);
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 2 && memcmp(part.ptr, "22", 2) == 0);
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 0);
    CHECK(test, !icash_text_next_part(&rest, &part));
}

static void t_a_copy_is_cut_and_refuses_a_nul(ctest_t *test) {
    char target[6];
    bool cut = false;
    core_str_t with_nul = {"a\0b", 3};
    CHECK(test, icash_text_copy_cut(text("Лимонада"), target, sizeof target, &cut) && cut);
    CHECK(test, memcmp(target, "Лим", 6) == 0);
    CHECK(test, icash_text_copy_cut(text("abc"), target, sizeof target, &cut) && !cut);
    CHECK(test, memcmp(target, "abc\0\0\0", 6) == 0);
    CHECK(test, !icash_text_copy_cut(with_nul, target, sizeof target, &cut));
}

CTEST_SUITE("icash_text",
            {"cents_round_half_away_from_zero", t_cents_round_half_away_from_zero},
            {"cents_refuse_what_the_money_pattern_does_not_match", t_cents_refuse_what_the_money_pattern_does_not_match},
            {"digits_read_a_u32_and_nothing_else", t_digits_read_a_u32_and_nothing_else},
            {"cut_ends_on_a_character_boundary", t_cut_ends_on_a_character_boundary},
            {"parts_split_on_commas", t_parts_split_on_commas},
            {"a_copy_is_cut_and_refuses_a_nul", t_a_copy_is_cut_and_refuses_a_nul})
