#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { SPACED_BYTE_VALUES = 256, SPACED_FIRST_PRINTABLE = 0x20, SPACED_STORAGE = 70100, SPACED_LENGTH_MAX = 65535 };

static unsigned char spaced_values[SPACED_BYTE_VALUES];
static char spaced_oracle_storage[ROWS_TEXT_MAX];
static unsigned char spaced_storage[SPACED_STORAGE];

static void oracle_put_value(core_buf_t *text, core_str_t value) {
    size_t position;
    if (value.len == 0) {
        core_buf_put_char(text, '-');
        return;
    }
    for (position = 0; position < value.len; position++) {
        unsigned char byte = (unsigned char)value.ptr[position];
        core_buf_put_char(text, byte < SPACED_FIRST_PRINTABLE ? ' ' : value.ptr[position]);
    }
}

static void spaced_view_value(rows *builder, const void *subject) {
    const core_str_t *value = subject;
    rows_literal(builder, "notes: ");
    if (value->len == 0) rows_literal(builder, "-");
    if (value->len > 0) rows_text_spaced(builder, 5, *value);
    rows_literal(builder, "\n");
}

static void spaced_compare(ctest_t *test, core_str_t value) {
    core_buf_t oracle;
    const kit_answer *answer = kit_reply(spaced_view_value, &value, 0);
    CHECK(test, core_buf_init(&oracle, spaced_oracle_storage, sizeof spaced_oracle_storage));
    core_buf_put_str(&oracle, core_str_from_cstr("notes: "));
    oracle_put_value(&oracle, value);
    core_buf_put_char(&oracle, '\n');
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_MEM(test, answer->text, kit_rendered_length(), core_buf_cstr(&oracle), core_buf_len(&oracle));
}

static void t_spaced_text_matches_resvtool_put_value(ctest_t *test) {
    for (size_t value = 0; value < SPACED_BYTE_VALUES; value++) spaced_values[value] = (unsigned char)value;
    spaced_compare(test, (core_str_t){(const char *)spaced_values, SPACED_BYTE_VALUES});
    spaced_compare(test, (core_str_t){(const char *)spaced_values + 1, SPACED_BYTE_VALUES - 1});
    spaced_compare(test, (core_str_t){(const char *)spaced_values, 1});
    spaced_compare(test, (core_str_t){NULL, 0});
    spaced_compare(test, core_str_from_cstr("\tleft\nright\x01"));
    spaced_compare(test, core_str_from_cstr("Ana Example"));
}

static void t_a_spaced_text_is_its_tag_key_length_and_bytes_as_given(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 2, 0, ROWS_TAG_SPACED, 9, 4, 0, 'a', '\n', 0, 0x1F};
    rows builder = {.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_begin(&builder, 2);
    rows_text_spaced(&builder, 9, (core_str_t){"a\n\0\x1f", 4});
    CHECK_EQ_MEM(test, spaced_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, kit_render(spaced_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "a   ");
}

static void t_an_empty_spaced_text_is_a_cell_that_renders_nothing(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_SPACED, 1, 0, 0};
    rows builder = {.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_text_spaced(&builder, 1, (core_str_t){NULL, 0});
    CHECK_EQ_MEM(test, spaced_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, kit_render(spaced_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), 0);
}

static void t_a_spaced_text_of_65535_bytes_fits_and_one_more_overflows(ctest_t *test) {
    rows builder = {.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_text_spaced(&builder, 1, (core_str_t){rows_kit_repeat('\t', SPACED_LENGTH_MAX), SPACED_LENGTH_MAX});
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3 + 4 + SPACED_LENGTH_MAX);
    CHECK_EQ_U64(test, spaced_storage[7], '\t');
    builder = (rows){.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_text_spaced(&builder, 1, (core_str_t){rows_kit_repeat('s', SPACED_LENGTH_MAX + 1), SPACED_LENGTH_MAX + 1});
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3);
}

static void t_every_cut_inside_a_spaced_text_is_malformed(ctest_t *test) {
    rows builder = {.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_text_spaced(&builder, 1, (core_str_t){"abc", 3});
    CHECK_EQ_U64(test, builder.used, 10);
    for (uint32_t length = 4; length < builder.used; length++) {
        CHECK_EQ_U64(test, kit_render(spaced_storage, length), ROWS_MALFORMED);
    }
    spaced_storage[5] = 4;
    CHECK_EQ_U64(test, kit_render(spaced_storage, builder.used), ROWS_MALFORMED);
}

static void t_spaced_text_counts_to_the_text_cap(ctest_t *test) {
    rows builder = {.bytes = spaced_storage, .capacity = SPACED_STORAGE};
    rows_text_spaced(&builder, 1, (core_str_t){rows_kit_repeat('\n', ROWS_TEXT_MAX - 1), ROWS_TEXT_MAX - 1});
    CHECK_EQ_U64(test, kit_render(spaced_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), ROWS_TEXT_MAX - 1);
    CHECK_EQ_U64(test, (unsigned char)kit_rendered()[ROWS_TEXT_MAX - 2], ' ');
    rows_literal(&builder, "x");
    CHECK_EQ_U64(test, kit_render(spaced_storage, builder.used), ROWS_TOO_LONG);
}

CTEST_SUITE("rows_spaced", {"spaced_text_matches_resvtool_put_value", t_spaced_text_matches_resvtool_put_value},
            {"a_spaced_text_is_its_tag_key_length_and_bytes_as_given",
             t_a_spaced_text_is_its_tag_key_length_and_bytes_as_given},
            {"an_empty_spaced_text_is_a_cell_that_renders_nothing",
             t_an_empty_spaced_text_is_a_cell_that_renders_nothing},
            {"a_spaced_text_of_65535_bytes_fits_and_one_more_overflows",
             t_a_spaced_text_of_65535_bytes_fits_and_one_more_overflows},
            {"every_cut_inside_a_spaced_text_is_malformed", t_every_cut_inside_a_spaced_text_is_malformed},
            {"spaced_text_counts_to_the_text_cap", t_spaced_text_counts_to_the_text_cap})
