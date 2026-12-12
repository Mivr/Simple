#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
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

CTEST_SUITE("viva_parse_text",
            {"status_letters_map_to_card_statuses", t_status_letters_map_to_card_statuses},
            {"ibans_drop_spaces_and_take_capitals", t_ibans_drop_spaces_and_take_capitals})
