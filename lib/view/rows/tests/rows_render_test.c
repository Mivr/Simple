#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { TAIL_BYTES = 66000, WIDE_BYTES = 40000, SMALL_BYTES = 8 };

static unsigned char tail_storage[TAIL_BYTES];
static char wide_storage[WIDE_BYTES];
static char small_storage[SMALL_BYTES];

static rows render_builder(void) {
    return (rows){.bytes = tail_storage, .capacity = ROWS_TAIL_MAX};
}

static const char *render_unsigned(uint64_t value) {
    rows builder = render_builder();
    rows_unsigned(&builder, 1, value);
    return kit_render(tail_storage, builder.used) == ROWS_RENDERED ? kit_rendered() : "not rendered";
}

static const char *render_signed(int64_t value) {
    rows builder = render_builder();
    rows_signed(&builder, 1, value);
    return kit_render(tail_storage, builder.used) == ROWS_RENDERED ? kit_rendered() : "not rendered";
}

static const char *render_cents(int64_t cents) {
    rows builder = render_builder();
    rows_cents(&builder, 1, cents);
    return kit_render(tail_storage, builder.used) == ROWS_RENDERED ? kit_rendered() : "not rendered";
}

static uint32_t render_literal_of(size_t length) {
    rows builder = render_builder();
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('w', length));
    return builder.used;
}

static void t_an_unsigned_renders_in_decimal(ctest_t *test) {
    CHECK_EQ_STR(test, render_unsigned(0), "0");
    CHECK_EQ_STR(test, render_unsigned(7), "7");
    CHECK_EQ_STR(test, render_unsigned(1000), "1000");
    CHECK_EQ_STR(test, render_unsigned(UINT64_MAX), "18446744073709551615");
}

static void t_a_signed_renders_with_a_minus_when_negative(ctest_t *test) {
    CHECK_EQ_STR(test, render_signed(0), "0");
    CHECK_EQ_STR(test, render_signed(-1), "-1");
    CHECK_EQ_STR(test, render_signed(42), "42");
    CHECK_EQ_STR(test, render_signed(INT64_MAX), "9223372036854775807");
    CHECK_EQ_STR(test, render_signed(INT64_MIN), "-9223372036854775808");
}

static void t_cents_render_as_units_a_point_and_two_digits(ctest_t *test) {
    CHECK_EQ_STR(test, render_cents(0), "0.00");
    CHECK_EQ_STR(test, render_cents(5), "0.05");
    CHECK_EQ_STR(test, render_cents(-5), "-0.05");
    CHECK_EQ_STR(test, render_cents(-99), "-0.99");
    CHECK_EQ_STR(test, render_cents(100), "1.00");
    CHECK_EQ_STR(test, render_cents(-12345), "-123.45");
    CHECK_EQ_STR(test, render_cents(2145000), "21450.00");
    CHECK_EQ_STR(test, render_cents(INT64_MAX), "92233720368547758.07");
    CHECK_EQ_STR(test, render_cents(INT64_MIN), "-92233720368547758.08");
}

static void t_cells_render_in_order_ignoring_shapes_and_keys(ctest_t *test) {
    rows builder = render_builder();
    rows_begin(&builder, 7);
    rows_literal(&builder, "a=");
    rows_unsigned(&builder, 200, 1);
    rows_begin(&builder, 9);
    rows_text(&builder, 3, (core_str_t){" b\0c", 4});
    rows_signed(&builder, 0, -2);
    rows_cents(&builder, 255, 301);
    CHECK_EQ_U64(test, kit_render(tail_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_MEM(test, kit_rendered(), kit_rendered_length(), "a=1 b\0c-23.01", 13);
}

static void t_an_empty_tail_renders_an_empty_text(ctest_t *test) {
    CHECK_EQ_U64(test, kit_render(NULL, 0), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "");
    CHECK_EQ_U64(test, kit_render(tail_storage, 0), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), 0);
}

static void t_a_row_with_no_cells_renders_nothing(ctest_t *test) {
    rows builder = render_builder();
    rows_begin(&builder, 1);
    rows_begin(&builder, 2);
    CHECK_EQ_U64(test, kit_render(tail_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "");
}

static void t_todays_buffer_takes_a_text_one_byte_under_the_cap(ctest_t *test) {
    CHECK_EQ_U64(test, kit_render(tail_storage, render_literal_of(ROWS_TEXT_MAX - 1)), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), ROWS_TEXT_MAX - 1);
}

static void t_todays_buffer_refuses_a_text_of_the_cap_and_keeps_its_content(ctest_t *test) {
    core_buf_t text;
    CHECK(test, core_buf_init(&text, wide_storage, ROWS_TEXT_MAX));
    core_buf_put_str(&text, core_str_from_cstr("kept"));
    CHECK_EQ_U64(test, rows_render(tail_storage, render_literal_of(ROWS_TEXT_MAX - 4), &text), ROWS_TOO_LONG);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "kept");
}

static void t_a_text_above_the_cap_is_too_long_in_any_buffer(ctest_t *test) {
    core_buf_t text;
    CHECK(test, core_buf_init(&text, wide_storage, WIDE_BYTES));
    CHECK_EQ_U64(test, rows_render(tail_storage, render_literal_of(ROWS_TEXT_MAX), &text), ROWS_RENDERED);
    CHECK_EQ_U64(test, core_buf_len(&text), ROWS_TEXT_MAX);
    CHECK(test, core_buf_init(&text, wide_storage, WIDE_BYTES));
    CHECK_EQ_U64(test, rows_render(tail_storage, render_literal_of(ROWS_TEXT_MAX + 1), &text), ROWS_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&text), 0);
    CHECK(test, !core_buf_overflow(&text));
}

static void t_the_cap_counts_rendered_numbers(ctest_t *test) {
    rows builder = render_builder();
    rows_begin(&builder, 0);
    for (uint32_t cell = 0; cell < 1640; cell++) rows_unsigned(&builder, 0, UINT64_MAX);
    CHECK_EQ_U64(test, kit_render(tail_storage, builder.used), ROWS_TOO_LONG);
    CHECK_EQ_U64(test, kit_rendered_length(), 0);
}

static void t_render_appends_after_what_the_buffer_holds(ctest_t *test) {
    core_buf_t text;
    rows builder = render_builder();
    rows_literal(&builder, "two");
    CHECK(test, core_buf_init(&text, small_storage, SMALL_BYTES));
    core_buf_put_str(&text, core_str_from_cstr("one "));
    CHECK_EQ_U64(test, rows_render(tail_storage, builder.used, &text), ROWS_RENDERED);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "one two");
    CHECK_EQ_U64(test, rows_render(tail_storage, builder.used, &text), ROWS_TOO_LONG);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "one two");
}

static void t_no_buffer_or_an_overflowed_one_is_too_long(ctest_t *test) {
    core_buf_t text;
    rows builder = render_builder();
    rows_literal(&builder, "x");
    CHECK_EQ_U64(test, rows_render(tail_storage, builder.used, NULL), ROWS_TOO_LONG);
    CHECK(test, core_buf_init(&text, small_storage, 2));
    core_buf_put_str(&text, core_str_from_cstr("abc"));
    CHECK_EQ_U64(test, rows_render(tail_storage, builder.used, &text), ROWS_TOO_LONG);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "");
}

CTEST_SUITE("rows_render", {"an_unsigned_renders_in_decimal", t_an_unsigned_renders_in_decimal},
            {"a_signed_renders_with_a_minus_when_negative", t_a_signed_renders_with_a_minus_when_negative},
            {"cents_render_as_units_a_point_and_two_digits", t_cents_render_as_units_a_point_and_two_digits},
            {"cells_render_in_order_ignoring_shapes_and_keys", t_cells_render_in_order_ignoring_shapes_and_keys},
            {"an_empty_tail_renders_an_empty_text", t_an_empty_tail_renders_an_empty_text},
            {"a_row_with_no_cells_renders_nothing", t_a_row_with_no_cells_renders_nothing},
            {"todays_buffer_takes_a_text_one_byte_under_the_cap", t_todays_buffer_takes_a_text_one_byte_under_the_cap},
            {"todays_buffer_refuses_a_text_of_the_cap_and_keeps_its_content",
             t_todays_buffer_refuses_a_text_of_the_cap_and_keeps_its_content},
            {"a_text_above_the_cap_is_too_long_in_any_buffer", t_a_text_above_the_cap_is_too_long_in_any_buffer},
            {"the_cap_counts_rendered_numbers", t_the_cap_counts_rendered_numbers},
            {"render_appends_after_what_the_buffer_holds", t_render_appends_after_what_the_buffer_holds},
            {"no_buffer_or_an_overflowed_one_is_too_long", t_no_buffer_or_an_overflowed_one_is_too_long})
