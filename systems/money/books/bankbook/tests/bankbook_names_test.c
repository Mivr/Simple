#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { TEXT_CAP = 48 };

static const char *const kind_words[BANKBOOK_KINDS] = {
    "unknown", "card_settlement", "fee",     "transfer_in", "transfer_out", "own_transfer", "payout", "cash_deposit",
    "cash_withdrawal", "card_payment", "tax", "salary", "interest", "refund", "other",
};

static bool text_is(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && text.ptr != NULL && memcmp(text.ptr, expected, text.len) == 0;
}

static void t_every_kind_has_its_word_both_ways(ctest_t *test) {
    uint8_t kind, found;
    for (kind = 0; kind < BANKBOOK_KINDS; kind++) {
        found = 0xFF;
        CHECK(test, text_is(bankbook_kind_name(kind), kind_words[kind]));
        CHECK(test, bankbook_kind_from_name(core_str_from_cstr(kind_words[kind]), &found));
        CHECK_EQ_U64(test, found, kind);
    }
    CHECK_EQ_U64(test, bankbook_kind_name(BANKBOOK_KINDS).len, 0);
    CHECK(test, !bankbook_kind_from_name(core_str_from_cstr("Fee"), &found));
    CHECK(test, !bankbook_kind_from_name(core_str_from_cstr(""), &found));
    CHECK(test, !bankbook_kind_from_name(core_str_from_cstr("fee"), NULL));
}

static void t_a_uuid_ref_reads_in_either_form_and_prints_as_a_uuid(ctest_t *test) {
    static const uint8_t expected[BOOKS_REF_BYTES] = {0x1b, 0x4e, 0x28, 0xba, 0x2f, 0xa1, 0x11, 0xd2,
                                                         0x88, 0x3f, 0x00, 0x16, 0xd3, 0xcc, 0xa4, 0x27};
    uint8_t ref[BOOKS_REF_BYTES], hex_ref[BOOKS_REF_BYTES];
    char text[TEXT_CAP];
    CHECK(test, bankbook_ref_from_text(core_str_from_cstr("1B4E28BA-2FA1-11D2-883F-0016D3CCA427"), ref));
    CHECK_EQ_MEM(test, ref, sizeof ref, expected, sizeof expected);
    CHECK(test, bankbook_ref_from_text(core_str_from_cstr("1b4e28ba2fa111d2883f0016d3cca427"), hex_ref));
    CHECK_EQ_MEM(test, hex_ref, sizeof hex_ref, expected, sizeof expected);
    CHECK_EQ_U64(test, bankbook_ref_to_text(ref, text, sizeof text), 36);
    CHECK_EQ_STR(test, text, "1b4e28ba-2fa1-11d2-883f-0016d3cca427");
    CHECK_EQ_U64(test, bankbook_ref_to_text(ref, text, 36), 0);
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("1b4e28ba2fa111d2883f0016d3cca42g"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("1b4e28ba+2fa1-11d2-883f-0016d3cca427"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("00000000000000000000000000000000"), ref));
}

static void t_a_decimal_ref_is_a_little_endian_number(ctest_t *test) {
    uint8_t ref[BOOKS_REF_BYTES];
    char text[TEXT_CAP];
    CHECK(test, bankbook_ref_from_text(core_str_from_cstr("258"), ref));
    CHECK_EQ_U64(test, ref[0], 2);
    CHECK_EQ_U64(test, ref[1], 1);
    CHECK_EQ_U64(test, ref[2], 0);
    CHECK_EQ_U64(test, bankbook_ref_to_text(ref, text, sizeof text), 3);
    CHECK_EQ_STR(test, text, "258");
    CHECK_EQ_U64(test, bankbook_ref_to_text(ref, text, 3), 0);
    CHECK(test, bankbook_ref_from_text(core_str_from_cstr("9999999999999999999"), ref));
    CHECK_EQ_U64(test, bankbook_ref_to_text(ref, text, sizeof text), 19);
    CHECK_EQ_STR(test, text, "9999999999999999999");
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("10000000000000000000"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("0123"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("0"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("12a"), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr(""), ref));
    CHECK(test, !bankbook_ref_from_text(core_str_from_cstr("12"), NULL));
}

CTEST_SUITE("bankbook_names",
    {"every_kind_has_its_word_both_ways", t_every_kind_has_its_word_both_ways},
    {"a_uuid_ref_reads_in_either_form_and_prints_as_a_uuid", t_a_uuid_ref_reads_in_either_form_and_prints_as_a_uuid},
    {"a_decimal_ref_is_a_little_endian_number", t_a_decimal_ref_is_a_little_endian_number})
