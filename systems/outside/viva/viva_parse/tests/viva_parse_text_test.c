#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { REFUSED = -999999 };

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static int64_t cents_of(const char *number) {
    int64_t cents = REFUSED;
    return viva_parse_cents(text_of(number), &cents) ? cents : REFUSED;
}

static bool cents_refused(const char *number) {
    int64_t cents = 77;
    return !viva_parse_cents(text_of(number), &cents) && cents == 77;
}

static void t_money_reads_numbers_and_rounds_half_away_from_zero(ctest_t *test) {
    CHECK_EQ_I64(test, cents_of("3.0"), 300);
    CHECK_EQ_I64(test, cents_of("8.8"), 880);
    CHECK_EQ_I64(test, cents_of("12"), 1200);
    CHECK_EQ_I64(test, cents_of("0.004"), 0);
    CHECK_EQ_I64(test, cents_of("0.005"), 1);
    CHECK_EQ_I64(test, cents_of("-0.005"), -1);
    CHECK_EQ_I64(test, cents_of("-1.005"), -101);
    CHECK_EQ_I64(test, cents_of("-0"), 0);
    CHECK_EQ_I64(test, cents_of("2.999999"), 300);
    CHECK_EQ_I64(test, cents_of("1234567890123"), 123456789012300);
}

static void t_money_refuses_other_number_shapes(ctest_t *test) {
    CHECK(test, cents_refused("12345678901234"));
    CHECK(test, cents_refused("1.1234567"));
    CHECK(test, cents_refused("1."));
    CHECK(test, cents_refused(".5"));
    CHECK(test, cents_refused("1e2"));
    CHECK(test, cents_refused("+1"));
    CHECK(test, cents_refused("--1"));
    CHECK(test, cents_refused(""));
    CHECK(test, cents_refused("1,5"));
}

static int64_t time_of(const char *text) {
    int64_t utc = -1;
    return viva_parse_time_utc(text_of(text), &utc) ? utc : -1;
}

static void t_times_need_a_zone_and_take_up_to_seven_fraction_digits(ctest_t *test) {
    CHECK_EQ_I64(test, time_of("2026-11-28T23:59:20.117+02:00"), 1795903160);
    CHECK_EQ_I64(test, time_of("2026-07-12T12:00:00Z"), 1783857600);
    CHECK_EQ_I64(test, time_of("2026-07-12T15:00:00+03:00"), 1783857600);
    CHECK_EQ_I64(test, time_of("2026-07-12T09:30:00-02:30"), 1783857600);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:00:00.1234567Z"), 1795860000);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:00:00.12345678Z"), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:00:00."), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:00:00"), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:00:00+0200"), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28 10:00:00Z"), -1);
    CHECK_EQ_I64(test, time_of("2026-02-30T10:00:00Z"), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28T24:00:00Z"), -1);
    CHECK_EQ_I64(test, time_of("2026-11-28T10:60:00Z"), -1);
    CHECK_EQ_I64(test, time_of("1970-01-01T00:00:00Z"), -1);
}

static void t_status_letters_map_to_card_statuses(ctest_t *test) {
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("F")), BANK_SALE_FINISHED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("E")), BANK_SALE_ERROR);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("A")), BANK_SALE_PENDING);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("R")), BANK_SALE_REFUNDED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("X")), BANK_SALE_CANCELLED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("M")), BANK_SALE_DISPUTED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("MA")), BANK_SALE_DISPUTED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("MW")), BANK_SALE_DISPUTED);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("M1")), BANK_SALE_OTHER);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("MAB")), BANK_SALE_OTHER);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("FF")), BANK_SALE_OTHER);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("Q")), BANK_SALE_OTHER);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("f")), BANK_SALE_OTHER);
    CHECK_EQ_U64(test, viva_parse_status_code(text_of("")), 0);
}

static void t_cut_text_stops_on_a_character_boundary(ctest_t *test) {
    core_str_t cyrillic = text_of("ab\xD0\x96\xD0\x96");
    core_str_t none = {NULL, 4};
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 3), 2);
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 4), 4);
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 5), 4);
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 6), 6);
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 60), 6);
    CHECK_EQ_U64(test, viva_parse_cut_text(cyrillic, 0), 0);
    CHECK_EQ_U64(test, viva_parse_cut_text(none, 9), 0);
}

static bool account_is(const char *text, uint8_t first, uint8_t last) {
    uint8_t account[VIVA_PARSE_ID_BYTES];
    memset(account, 0xEE, sizeof account);
    if (!viva_parse_account_id(text_of(text), account)) return false;
    return account[0] == first && account[VIVA_PARSE_ID_BYTES - 1] == last;
}

static void t_accounts_are_uuids_hex_or_decimal_numbers(ctest_t *test) {
    CHECK(test, account_is("a0000000-0000-4000-8000-0000000000f3", 0xa0, 0xf3));
    CHECK(test, account_is("A00000000000400080000000000000F3", 0xa0, 0xf3));
    CHECK(test, account_is("258", 2, 0));
    CHECK(test, !account_is("0", 0, 0));
    CHECK(test, !account_is("00000000-0000-0000-0000-000000000000", 0, 0));
    CHECK(test, !account_is("a0000000-0000-4000-8000-0000000000g3", 0, 0));
    CHECK(test, !account_is("1.5", 0, 0));
    CHECK(test, !account_is("", 0, 0));
}

static bool iban_is(const char *raw, const char *clean) {
    char out[BANK_IBAN_MAX];
    uint8_t length = 0;
    if (!viva_parse_iban_clean(text_of(raw), out, &length)) return clean == NULL;
    return clean != NULL && length == strlen(clean) && memcmp(out, clean, length) == 0;
}

static void t_ibans_drop_spaces_and_take_capitals(ctest_t *test) {
    CHECK(test, iban_is("BG32ZZZZ00001234567890", "BG32ZZZZ00001234567890"));
    CHECK(test, iban_is("bg32 zzzz 0000 1234 5678 90", "BG32ZZZZ00001234567890"));
    CHECK(test, iban_is("BG33ZZZZ00001234567890", NULL));
    CHECK(test, iban_is("", NULL));
    CHECK(test, iban_is("BG32ZZZZ000012345678901234567890123456", NULL));
}

static void t_uuids_need_their_dashes_and_a_nonzero_value(ctest_t *test) {
    uint8_t ident[VIVA_PARSE_ID_BYTES];
    CHECK(test, viva_parse_uuid(text_of("1f0e2d3c-4b5a-4968-8778-a6b5c4d3e2f1"), ident));
    CHECK_EQ_U64(test, ident[0], 0x1f);
    CHECK_EQ_U64(test, ident[15], 0xf1);
    CHECK(test, !viva_parse_uuid(text_of("1f0e2d3c4b5a49688778a6b5c4d3e2f1"), ident));
    CHECK(test, !viva_parse_uuid(text_of("1f0e2d3c-4b5a-4968-8778_a6b5c4d3e2f1"), ident));
    CHECK(test, !viva_parse_uuid(text_of("00000000-0000-0000-0000-000000000000"), ident));
    CHECK(test, !viva_parse_uuid((core_str_t){NULL, 36}, ident));
}

CTEST_SUITE("viva_parse_text",
            {"money_reads_numbers_and_rounds_half_away_from_zero", t_money_reads_numbers_and_rounds_half_away_from_zero},
            {"money_refuses_other_number_shapes", t_money_refuses_other_number_shapes},
            {"times_need_a_zone_and_take_up_to_seven_fraction_digits",
             t_times_need_a_zone_and_take_up_to_seven_fraction_digits},
            {"status_letters_map_to_card_statuses", t_status_letters_map_to_card_statuses},
            {"cut_text_stops_on_a_character_boundary", t_cut_text_stops_on_a_character_boundary},
            {"accounts_are_uuids_hex_or_decimal_numbers", t_accounts_are_uuids_hex_or_decimal_numbers},
            {"ibans_drop_spaces_and_take_capitals", t_ibans_drop_spaces_and_take_capitals},
            {"uuids_need_their_dashes_and_a_nonzero_value", t_uuids_need_their_dashes_and_a_nonzero_value})
