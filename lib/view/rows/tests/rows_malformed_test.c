#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { SAMPLE_BYTES = 128, BIG_BYTES = ROWS_TAIL_MAX + 8, TEXT_BYTES = 64 };

static unsigned char sample_storage[SAMPLE_BYTES];
static unsigned char big_storage[BIG_BYTES];
static char text_storage[TEXT_BYTES];
static const unsigned char cut_text[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_TEXT, 1, 0xFF, 0xFF, 'a'};
static const unsigned char cut_literal[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, 2, 0, 'a'};
static const unsigned char cut_number[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_CENTS, 1, 1, 2, 3, 4, 5, 6, 7};
static const unsigned char cut_row[] = {ROWS_TAG_ROW, 0};
static const unsigned char cell_first[] = {ROWS_TAG_LITERAL, 1, 0, 'a'};

static uint32_t sample_tail(void) {
    rows builder = {.bytes = sample_storage, .capacity = SAMPLE_BYTES};
    rows_begin(&builder, 1);
    rows_literal(&builder, "head ");
    rows_text(&builder, 2, (core_str_t){"text", 4});
    rows_begin(&builder, 2);
    rows_unsigned(&builder, 3, 12);
    rows_signed(&builder, 4, -3);
    rows_cents(&builder, 5, 1234);
    return builder.used;
}

static bool is_item_end(uint32_t length) {
    static const uint32_t ends[] = {0, 3, 11, 19, 22, 32, 42, 52};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        if (ends[index] == length) return true;
    }
    return false;
}

static void t_the_sample_renders_whole(ctest_t *test) {
    CHECK_EQ_U64(test, sample_tail(), 52);
    CHECK_EQ_U64(test, kit_render(sample_storage, 52), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "head text12-312.34");
}

static void t_every_cut_inside_an_item_is_malformed(ctest_t *test) {
    uint32_t bytes = sample_tail();
    for (uint32_t length = 0; length <= bytes; length++) {
        rows_render_rc expected = is_item_end(length) ? ROWS_RENDERED : ROWS_MALFORMED;
        CHECK_EQ_U64(test, kit_render(sample_storage, length), expected);
    }
}

static void t_an_unknown_tag_is_malformed(ctest_t *test) {
    static const uint8_t tags[] = {0, 8, 9, 0x41, 0xFF};
    uint32_t bytes = sample_tail();
    for (size_t index = 0; index < sizeof tags; index++) {
        sample_storage[22] = tags[index];
        CHECK_EQ_U64(test, kit_render(sample_storage, bytes), ROWS_MALFORMED);
    }
}

static void t_a_length_past_the_end_is_malformed_and_never_read(ctest_t *test) {
    CHECK_EQ_U64(test, kit_render(cut_text, sizeof cut_text), ROWS_MALFORMED);
    CHECK_EQ_U64(test, kit_render(cut_literal, sizeof cut_literal), ROWS_MALFORMED);
    CHECK_EQ_U64(test, kit_render(cut_number, sizeof cut_number), ROWS_MALFORMED);
    CHECK_EQ_U64(test, kit_render(cut_row, sizeof cut_row), ROWS_MALFORMED);
}

static void t_a_tail_that_does_not_start_with_a_row_is_malformed(ctest_t *test) {
    CHECK_EQ_U64(test, kit_render(cell_first, sizeof cell_first), ROWS_MALFORMED);
}

static void t_a_tail_above_the_maximum_is_malformed(ctest_t *test) {
    rows builder = {.bytes = big_storage, .capacity = BIG_BYTES};
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('b', ROWS_TAIL_MAX - 5));
    CHECK_EQ_U64(test, builder.used, ROWS_TAIL_MAX + 1);
    CHECK_EQ_U64(test, kit_render(big_storage, ROWS_TAIL_MAX + 1), ROWS_MALFORMED);
    CHECK_EQ_U64(test, kit_render(big_storage, ROWS_TAIL_MAX), ROWS_MALFORMED);
}

static void t_no_tail_with_a_length_is_malformed(ctest_t *test) {
    CHECK_EQ_U64(test, kit_render(NULL, 3), ROWS_MALFORMED);
}

static void t_a_malformed_tail_renders_nothing_and_leaves_the_buffer(ctest_t *test) {
    core_buf_t text;
    CHECK(test, core_buf_init(&text, text_storage, TEXT_BYTES));
    core_buf_put_str(&text, core_str_from_cstr("before"));
    CHECK_EQ_U64(test, rows_render(cut_text, sizeof cut_text, &text), ROWS_MALFORMED);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "before");
    CHECK(test, !core_buf_overflow(&text));
}

static void t_malformed_is_decided_before_too_long(ctest_t *test) {
    rows builder = {.bytes = big_storage, .capacity = BIG_BYTES};
    rows_begin(&builder, 0);
    rows_literal(&builder, rows_kit_repeat('b', ROWS_TEXT_MAX + 1));
    big_storage[builder.used] = 0;
    CHECK_EQ_U64(test, kit_render(big_storage, builder.used), ROWS_TOO_LONG);
    CHECK_EQ_U64(test, kit_render(big_storage, builder.used + 1), ROWS_MALFORMED);
}

CTEST_SUITE("rows_malformed", {"the_sample_renders_whole", t_the_sample_renders_whole},
            {"every_cut_inside_an_item_is_malformed", t_every_cut_inside_an_item_is_malformed},
            {"an_unknown_tag_is_malformed", t_an_unknown_tag_is_malformed},
            {"a_length_past_the_end_is_malformed_and_never_read",
             t_a_length_past_the_end_is_malformed_and_never_read},
            {"a_tail_that_does_not_start_with_a_row_is_malformed",
             t_a_tail_that_does_not_start_with_a_row_is_malformed},
            {"a_tail_above_the_maximum_is_malformed", t_a_tail_above_the_maximum_is_malformed},
            {"no_tail_with_a_length_is_malformed", t_no_tail_with_a_length_is_malformed},
            {"a_malformed_tail_renders_nothing_and_leaves_the_buffer",
             t_a_malformed_tail_renders_nothing_and_leaves_the_buffer},
            {"malformed_is_decided_before_too_long", t_malformed_is_decided_before_too_long})
