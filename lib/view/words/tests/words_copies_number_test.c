#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/words/tests/kit.h"

enum { OLD_CENTS_PER_EURO = 100, OLD_DECIMAL = 10, IDENTITIES = 4096 };

static const words_noun nights = {.one = "night", .many = "nights"};

static void old_view_report_put_count(rows *builder, const kit_input *input) {
    rows_unsigned(builder, KIT_KEY, input->count);
    rows_literal(builder, " ");
    rows_literal(builder, input->count == 1u ? nights.one : nights.many);
}

static void new_count(rows *builder, const kit_input *input) {
    words_put_count(builder, KIT_KEY, input->count, &(words_noun){nights.one, nights.many});
}

static void t_the_count_copies_print_as_words_put_count(ctest_t *test) {
    size_t count = 0;
    size_t differing = 0;
    const int64_t *amounts = kit_amounts(&count);
    kit_input input = {0};
    for (size_t index = 0; index < count; index++) {
        input.count = (uint64_t)amounts[index];
        differing += words_kit_same(old_view_report_put_count, new_count, &input) ? 0u : 1u;
    }
    for (uint64_t small = 0; small < 4u; small++) {
        input.count = small;
        differing += words_kit_same(old_view_report_put_count, new_count, &input) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, differing, 0);
}

static void old_notify_view_put_cents(rows *builder, const kit_input *input) {
    rows_cents(builder, KIT_KEY, input->number);
    rows_literal(builder, " EUR");
}

static void old_view_products_put_price(rows *builder, const kit_input *input) {
    rows_cents(builder, KIT_KEY, (int32_t)input->number);
    rows_literal(builder, " EUR");
}

static void new_euro(rows *builder, const kit_input *input) {
    words_put_euro(builder, KIT_KEY, input->number);
}

static void new_euro_of_price(rows *builder, const kit_input *input) {
    words_put_euro(builder, KIT_KEY, (int32_t)input->number);
}

static void old_view_money_put_signed_cents(rows *builder, const kit_input *input) {
    if (input->number >= 0) rows_literal(builder, "+");
    rows_cents(builder, KIT_KEY, input->number);
}

static void new_signed(rows *builder, const kit_input *input) {
    words_put_signed(builder, KIT_KEY, input->number);
}

static void t_the_euro_and_signed_copies_print_as_the_library(ctest_t *test) {
    size_t count = 0;
    const int64_t *amounts = kit_amounts(&count);
    CHECK(test, count > 100000u);
    CHECK_EQ_U64(test, kit_differ(old_notify_view_put_cents, new_euro, amounts, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_products_put_price, new_euro_of_price, amounts, count), 0);
    CHECK_EQ_U64(test, kit_differ(old_view_money_put_signed_cents, new_signed, amounts, count), 0);
}

static void old_ask_cash_put_cents(rows *builder, const kit_input *input) {
    char shown[32];
    size_t length = 0;
    uint64_t magnitude = input->number < 0 ? (uint64_t)0 - (uint64_t)input->number : (uint64_t)input->number;
    char units[24];
    size_t digits = 0;
    uint64_t whole = magnitude / OLD_CENTS_PER_EURO;
    if (input->number < 0) shown[length++] = '-';
    do {
        units[digits++] = (char)('0' + whole % OLD_DECIMAL);
        whole /= OLD_DECIMAL;
    } while (whole != 0);
    while (digits > 0) shown[length++] = units[--digits];
    shown[length++] = '.';
    shown[length++] = (char)('0' + (magnitude % OLD_CENTS_PER_EURO / OLD_DECIMAL) % OLD_DECIMAL);
    shown[length++] = (char)('0' + magnitude % OLD_CENTS_PER_EURO % OLD_DECIMAL);
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void new_cents_text(rows *builder, const kit_input *input) {
    char shown[WORDS_CENTS_BYTES];
    rows_text(builder, KIT_KEY, (core_str_t){shown, words_cents_text(input->number, shown, sizeof shown)});
}

static void rows_cents_cell(rows *builder, const kit_input *input) {
    rows_cents(builder, KIT_KEY, input->number);
}

static void t_the_buffer_cents_copy_prints_as_words_cents_text(ctest_t *test) {
    size_t count = 0;
    const int64_t *amounts = kit_amounts(&count);
    CHECK_EQ_U64(test, kit_differ(old_ask_cash_put_cents, new_cents_text, amounts, count), 0);
    CHECK_EQ_U64(test, kit_differ(rows_cents_cell, new_cents_text, amounts, count), 0);
}

static void old_view_money_put_uuid(rows *builder, const kit_input *input) {
    static const char digits[] = "0123456789abcdef";
    char shown[36];
    size_t length = 0;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[input->identity[index] >> 4];
        shown[length++] = digits[input->identity[index] & 15u];
    }
    rows_text(builder, KIT_KEY, (core_str_t){shown, length});
}

static void old_ask_shifts_put_uuid(rows *builder, const kit_input *input) {
    static const uint8_t places[16] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
    static const char digits[] = "0123456789abcdef";
    char shown[36];
    memset(shown, '-', sizeof shown);
    for (size_t index = 0; index < 16; index++) {
        shown[places[index]] = digits[input->identity[index] >> 4];
        shown[places[index] + 1u] = digits[input->identity[index] & 0x0Fu];
    }
    rows_text(builder, KIT_KEY, (core_str_t){shown, sizeof shown});
}

static void new_uuid(rows *builder, const kit_input *input) {
    words_put_uuid(builder, KIT_KEY, input->identity);
}

static void t_the_uuid_copies_print_as_words_put_uuid(ctest_t *test) {
    uint64_t state = 0x2545F4914F6CDD1Du;
    size_t differing = 0;
    kit_input input = {0};
    for (size_t pass = 0; pass < IDENTITIES; pass++) {
        for (size_t index = 0; index < WORDS_IDENTITY_BYTES; index++) input.identity[index] = (uint8_t)kit_next(&state);
        if (pass < 256u) memset(input.identity, (int)pass, sizeof input.identity);
        differing += words_kit_same(old_view_money_put_uuid, new_uuid, &input) ? 0u : 1u;
        differing += words_kit_same(old_ask_shifts_put_uuid, new_uuid, &input) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, differing, 0);
}

CTEST_SUITE("words_copies_number",
    {"the_count_copies_print_as_words_put_count", t_the_count_copies_print_as_words_put_count},
    {"the_euro_and_signed_copies_print_as_the_library", t_the_euro_and_signed_copies_print_as_the_library},
    {"the_buffer_cents_copy_prints_as_words_cents_text", t_the_buffer_cents_copy_prints_as_words_cents_text},
    {"the_uuid_copies_print_as_words_put_uuid", t_the_uuid_copies_print_as_words_put_uuid})
