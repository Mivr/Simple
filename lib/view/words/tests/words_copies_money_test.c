#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/euro/euro.h"
#include "lib/view/words/tests/kit.h"

enum { OLD_CODE_ROWS = 13, OLD_EUR = 978, CURRENCIES = 65536 };

typedef struct old_currency_row {
    uint16_t number;
    char code[4];
} old_currency_row;

static const old_currency_row old_currencies[OLD_CODE_ROWS] = {
    {978, "EUR"}, {975, "BGN"}, {840, "USD"}, {826, "GBP"}, {756, "CHF"}, {946, "RON"}, {985, "PLN"},
    {203, "CZK"}, {348, "HUF"}, {752, "SEK"}, {208, "DKK"}, {578, "NOK"}, {949, "TRY"},
};

static const uint16_t tried_currencies[] = {0, 1, 203, 208, 348, 578, 752, 756, 826, 840, 946, 949, 975, 978, 985, 999, 65535};

static void old_view_match_put_code(rows *builder, uint16_t currency) {
    for (size_t row = 0; row < OLD_CODE_ROWS; row++) {
        if (old_currencies[row].number != currency) continue;
        rows_text(builder, KIT_KEY, core_str_from_cstr(old_currencies[row].code));
        return;
    }
    rows_literal(builder, "currency ");
    rows_unsigned(builder, KIT_KEY, currency);
}

static void old_view_status_put_code(rows *builder, uint16_t currency) {
    for (size_t row = 0; row < OLD_CODE_ROWS; row++) {
        if (old_currencies[row].number != currency) continue;
        rows_text(builder, KIT_KEY, core_str_from_cstr(old_currencies[row].code));
        return;
    }
}

static void old_view_match_put_money(rows *builder, const kit_input *input) {
    int64_t euro = 0;
    rows_cents(builder, KIT_KEY, input->number);
    rows_literal(builder, " ");
    old_view_match_put_code(builder, input->currency);
    if (input->currency == OLD_EUR) return;
    if (!euro_from_cents(input->number, input->currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    rows_cents(builder, KIT_KEY, euro);
    rows_literal(builder, " EUR)");
}

static void old_view_status_put_money(rows *builder, const kit_input *input) {
    int64_t euro = 0;
    rows_cents(builder, KIT_KEY, input->number);
    rows_literal(builder, " ");
    old_view_status_put_code(builder, input->currency);
    if (input->currency == OLD_EUR) return;
    if (!euro_from_cents(input->number, input->currency, &euro)) {
        rows_literal(builder, " (no euro value)");
        return;
    }
    rows_literal(builder, " (");
    rows_cents(builder, KIT_KEY, euro);
    rows_literal(builder, " EUR");
    rows_literal(builder, ")");
}

static void old_view_lines_put_sum(rows *builder, const kit_input *input) {
    rows_cents(builder, KIT_KEY, input->number);
    rows_literal(builder, " ");
    old_view_match_put_code(builder, input->currency);
}

static void new_money(rows *builder, const kit_input *input) {
    words_put_money(builder, KIT_KEY, input->number, input->currency);
}

static void new_money_blank_code(rows *builder, const kit_input *input) {
    words_put_money_blank_code(builder, KIT_KEY, input->number, input->currency);
}

static void new_sum(rows *builder, const kit_input *input) {
    words_put_sum(builder, KIT_KEY, input->number, input->currency);
}

static size_t differ_in_currencies(kit_writer model, kit_writer library) {
    size_t count = 0;
    size_t differing = 0;
    const int64_t *amounts = kit_amounts(&count);
    kit_input input = {0};
    for (size_t index = 0; index < count; index += 7) {
        for (size_t currency = 0; currency < sizeof tried_currencies / sizeof tried_currencies[0]; currency++) {
            input.number = amounts[index];
            input.currency = tried_currencies[currency];
            differing += words_kit_same(model, library, &input) ? 0u : 1u;
        }
    }
    return differing;
}

static void t_the_booktool_money_copies_print_as_words_put_money(ctest_t *test) {
    CHECK_EQ_U64(test, differ_in_currencies(old_view_match_put_money, new_money), 0);
    CHECK_EQ_U64(test, differ_in_currencies(old_view_lines_put_sum, new_sum), 0);
}

static void t_the_closetool_money_copy_prints_as_words_put_money_blank_code(ctest_t *test) {
    CHECK_EQ_U64(test, differ_in_currencies(old_view_status_put_money, new_money_blank_code), 0);
}

static void t_the_two_money_forms_differ_only_for_an_unknown_currency(ctest_t *test) {
    kit_input input = {.number = 100, .currency = 999};
    CHECK(test, !words_kit_same(old_view_match_put_money, old_view_status_put_money, &input));
    input.currency = 975;
    CHECK(test, words_kit_same(old_view_match_put_money, old_view_status_put_money, &input));
}

static void t_every_currency_code_is_the_old_tables_code(ctest_t *test) {
    size_t differing = 0;
    for (uint32_t currency = 0; currency < CURRENCIES; currency++) {
        kit_input input = {.currency = (uint16_t)currency};
        core_str_t code = words_currency_code((uint16_t)currency);
        old_view_match_put_code(kit_begin(), (uint16_t)currency);
        differing += strcmp(kit_end(), code.len > 0 ? code.ptr : "") == 0 || code.len == 0 ? 0u : 1u;
        differing += words_kit_same(old_view_lines_put_sum, new_sum, &input) ? 0u : 1u;
    }
    CHECK_EQ_U64(test, differing, 0);
}

CTEST_SUITE("words_copies_money",
    {"the_booktool_money_copies_print_as_words_put_money", t_the_booktool_money_copies_print_as_words_put_money},
    {"the_closetool_money_copy_prints_as_words_put_money_blank_code", t_the_closetool_money_copy_prints_as_words_put_money_blank_code},
    {"the_two_money_forms_differ_only_for_an_unknown_currency", t_the_two_money_forms_differ_only_for_an_unknown_currency},
    {"every_currency_code_is_the_old_tables_code", t_every_currency_code_is_the_old_tables_code})
