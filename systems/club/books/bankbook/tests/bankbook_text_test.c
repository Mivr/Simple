#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static bankbook_slice_t g_book;
static monthend_slice_t g_months;
static const bbfx_t g_fixture = {&g_book, &g_months};

static const char k_name[] =
    "Северна Пекарна и Сладкарница ЕООД, клон Морска градина, доставки";
static const char k_other_name[] =
    "Южна Пекарна и Сладкарница ЕООД, клон Морска градина, доставки 12345";
static const char k_reference[] = "Invoice 4410 and 4411, October bread";
static const char k_party_account[] = "XX99TEST0000444455556666";

enum { TEXT_LINE = 4 };

static bool line_with_texts(void) {
    bankbook_line_t line = bbfx_line(1, bbfx_day("2026-10-25"), -8800, 4);
    if (!bbfx_october(&g_fixture)) return false;
    line.seq = 4;
    line.flags = BANKBOOK_LINE_NAME_CUT;
    line.name_len = (uint8_t)strlen(k_name);
    line.reference_len = (uint8_t)strlen(k_reference);
    line.party_account_len = (uint8_t)strlen(k_party_account);
    return bbfx_put_line(&g_fixture, &line) == BBFX_ACCEPTED;
}

static uint8_t put_part(uint8_t field, const char *text, size_t part) {
    textparts_part_t made = bbfx_part(TEXT_LINE, field, text, part);
    return bbfx_put_part(&g_fixture, &made);
}

static bool text_is(uint8_t field, const char *expected) {
    core_str_t text = bankbook_text(&g_book, TEXT_LINE, field);
    return text.len == strlen(expected) && text.ptr != NULL && memcmp(text.ptr, expected, text.len) == 0;
}

static void t_texts_arrive_in_parts_and_read_back_when_complete(ctest_t *test) {
    size_t parts = textparts_count(core_str_from_cstr(k_name)), part;
    CHECK(test, line_with_texts());
    CHECK(test, parts >= 3);
    CHECK_EQ_U64(test, g_book.pool_used, strlen(k_name) + strlen(k_reference) + strlen(k_party_account));
    for (part = 0; part < parts; part++) {
        CHECK_EQ_U64(test, bankbook_text(&g_book, TEXT_LINE, BANKBOOK_TEXT_NAME).len, 0);
        CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, part), BBFX_ACCEPTED);
    }
    CHECK(test, text_is(BANKBOOK_TEXT_NAME, k_name));
    CHECK_EQ_U64(test, bbfx_put_text(&g_fixture, TEXT_LINE, BANKBOOK_TEXT_REFERENCE, k_reference), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, bbfx_put_text(&g_fixture, TEXT_LINE, BANKBOOK_TEXT_PARTY_ACCOUNT, k_party_account),
                 BBFX_ACCEPTED);
    CHECK(test, text_is(BANKBOOK_TEXT_REFERENCE, k_reference));
    CHECK(test, text_is(BANKBOOK_TEXT_PARTY_ACCOUNT, k_party_account));
    CHECK_EQ_U64(test, bankbook_line(&g_book, TEXT_LINE)->flags, BANKBOOK_LINE_NAME_CUT);
    CHECK_EQ_U64(test, bankbook_text(&g_book, TEXT_LINE, 4).len, 0);
    CHECK_EQ_U64(test, bankbook_text(&g_book, 1, BANKBOOK_TEXT_NAME).len, 0);
    CHECK_EQ_U64(test, g_book.n_refused, 0);
}

static void t_a_part_of_a_complete_text_makes_nothing_or_is_refused(ctest_t *test) {
    CHECK(test, line_with_texts());
    CHECK_EQ_U64(test, bbfx_put_text(&g_fixture, TEXT_LINE, BANKBOOK_TEXT_NAME, k_name), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, 1), BBFX_NOTHING);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, 0), BBFX_NOTHING);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_other_name, 0), BANKBOOK_REJECT_TEXT_DONE);
    CHECK(test, text_is(BANKBOOK_TEXT_NAME, k_name));
}

static void t_parts_out_of_order_or_of_the_wrong_length_are_refused(ctest_t *test) {
    textparts_part_t made;
    CHECK(test, line_with_texts());
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, 1), BANKBOOK_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_REFERENCE, "Short reference", 0), BANKBOOK_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_REFERENCE, "A reference that is much longer than declared!", 0),
                 BANKBOOK_REJECT_TEXT_ORDER);
    made = bbfx_part(1, BANKBOOK_TEXT_NAME, "Somebody", 0);
    CHECK_EQ_U64(test, bbfx_put_part(&g_fixture, &made), BANKBOOK_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, 0), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, 2), BANKBOOK_REJECT_TEXT_ORDER);
}

static void t_part_zero_restarts_an_incomplete_text(ctest_t *test) {
    size_t parts = textparts_count(core_str_from_cstr(k_name)), part;
    CHECK(test, line_with_texts());
    CHECK_EQ_U64(test, strlen(k_other_name), strlen(k_name));
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_other_name, 0), BBFX_ACCEPTED);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_other_name, 1), BBFX_ACCEPTED);
    for (part = 0; part < parts; part++) {
        CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_NAME, k_name, part), BBFX_ACCEPTED);
    }
    CHECK(test, text_is(BANKBOOK_TEXT_NAME, k_name));
}

static void t_bad_parts_are_refused_with_their_owner_and_field(ctest_t *test) {
    textparts_part_t made;
    ev_t out[BBFX_FACTS_CAP];
    CHECK(test, line_with_texts());
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_PARTY_ACCOUNT, "XX99test0000444455556666", 0),
                 BANKBOOK_REJECT_BAD_FIELD);
    made = bbfx_part(TEXT_LINE, BANKBOOK_TEXT_PARTY_ACCOUNT, k_party_account, 0);
    made.n_parts = 2;
    CHECK_EQ_U64(test, bbfx_put_part(&g_fixture, &made), BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put_part(BANKBOOK_TEXT_REFERENCE, "Invoice 4410 and 4411,\tOctober bread", 0),
                 BANKBOOK_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, put_part(4, k_reference, 0), BANKBOOK_REJECT_BAD_FIELD);
    made = bbfx_part(TEXT_LINE, BANKBOOK_TEXT_REFERENCE, k_reference, 0);
    made.owner[9] = 1;
    CHECK_EQ_U64(test, bbfx_put_part(&g_fixture, &made), BANKBOOK_REJECT_BAD_FIELD);
    made = bbfx_part(TEXT_LINE, BANKBOOK_TEXT_REFERENCE, k_reference, 0);
    made.len = 0;
    CHECK_EQ_U64(test, bbfx_put_part(&g_fixture, &made), BANKBOOK_REJECT_BAD_FIELD);
    made = bbfx_part(99, BANKBOOK_TEXT_REFERENCE, k_reference, 0);
    CHECK_EQ_U64(test, bbfx_run(&g_fixture, BANKBOOK_PUT_TEXT, &made, sizeof made, out), 1);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).reason, BANKBOOK_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).id, 99);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).field, BANKBOOK_TEXT_REFERENCE);
    CHECK_EQ_U64(test, bbfx_rejected(&out[0]).command, BANKBOOK_PUT_TEXT);
}

static void t_a_part_the_fold_cannot_place_is_counted_as_refused(ctest_t *test) {
    textparts_part_t made = bbfx_part(1, BANKBOOK_TEXT_NAME, "Somebody", 0);
    ev_t fact = bbfx_ev(BANKBOOK_TEXT_SET, &made, sizeof made);
    CHECK(test, line_with_texts());
    bankbook_fold(&g_book, &fact);
    made = bbfx_part(77, BANKBOOK_TEXT_NAME, "Somebody", 0);
    fact = bbfx_ev(BANKBOOK_TEXT_SET, &made, sizeof made);
    bankbook_fold(&g_book, &fact);
    CHECK_EQ_U64(test, g_book.n_refused, 2);
    CHECK_EQ_U64(test, bankbook_text(&g_book, 1, BANKBOOK_TEXT_NAME).len, 0);
}

CTEST_SUITE("bankbook_text",
    {"texts_arrive_in_parts_and_read_back_when_complete", t_texts_arrive_in_parts_and_read_back_when_complete},
    {"a_part_of_a_complete_text_makes_nothing_or_is_refused", t_a_part_of_a_complete_text_makes_nothing_or_is_refused},
    {"parts_out_of_order_or_of_the_wrong_length_are_refused", t_parts_out_of_order_or_of_the_wrong_length_are_refused},
    {"part_zero_restarts_an_incomplete_text", t_part_zero_restarts_an_incomplete_text},
    {"bad_parts_are_refused_with_their_owner_and_field", t_bad_parts_are_refused_with_their_owner_and_field},
    {"a_part_the_fold_cannot_place_is_counted_as_refused", t_a_part_the_fold_cannot_place_is_counted_as_refused})
