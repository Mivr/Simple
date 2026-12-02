#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"

enum { WIRE_BYTES = 256 };

static unsigned char wire_storage[WIRE_BYTES];

static rows wire_builder(void) {
    memset(wire_storage, KIT_GUARD, sizeof wire_storage);
    return (rows){.bytes = wire_storage, .capacity = WIRE_BYTES};
}

static void t_a_row_is_its_tag_and_the_shape_little_endian(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0x34, 0x12};
    rows builder = wire_builder();
    rows_begin(&builder, 0x1234);
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, builder.rows, 1);
}

static void t_a_literal_is_its_tag_the_length_and_the_bytes(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, 2, 0, 'a', 'b'};
    rows builder = wire_builder();
    rows_begin(&builder, 0);
    rows_literal(&builder, "ab");
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
}

static void t_a_text_is_its_tag_the_key_the_length_and_the_bytes(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 9, 0, ROWS_TAG_TEXT, 7, 3, 0, 'x', 'y', 'z'};
    rows builder = wire_builder();
    rows_begin(&builder, 9);
    rows_text(&builder, 7, (core_str_t){"xyz", 3});
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
}

static void t_numbers_are_the_tag_the_key_and_eight_bytes_little_endian(ctest_t *test) {
    static const unsigned char expected[] = {
        ROWS_TAG_ROW,      2,    1,    ROWS_TAG_UNSIGNED, 9,    0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        ROWS_TAG_SIGNED,   1,    0xFE, 0xFF,              0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, ROWS_TAG_CENTS,
        2,                 0xC7, 0xCF, 0xFF,              0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    rows builder = wire_builder();
    rows_begin(&builder, 0x0102);
    rows_unsigned(&builder, 9, 0x0102030405060708u);
    rows_signed(&builder, 1, -2);
    rows_cents(&builder, 2, -12345);
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
}

static void t_a_cell_before_any_row_opens_a_row_of_shape_zero(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, 1, 0, '!', ROWS_TAG_LITERAL, 0, 0};
    rows builder = wire_builder();
    rows_literal(&builder, "!");
    rows_literal(&builder, NULL);
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, builder.rows, 1);
}

static void t_an_empty_text_is_written_as_a_cell(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_TEXT, 4, 0, 0};
    rows builder = wire_builder();
    rows_text(&builder, 4, (core_str_t){NULL, 0});
    CHECK_EQ_MEM(test, wire_storage, builder.used, expected, sizeof expected);
}

static void t_the_bytes_after_the_last_cell_are_untouched(ctest_t *test) {
    rows builder = wire_builder();
    rows_begin(&builder, 1);
    rows_unsigned(&builder, 1, 5);
    CHECK_EQ_U64(test, builder.used, 13);
    CHECK_EQ_U64(test, wire_storage[13], KIT_GUARD);
    CHECK_EQ_U64(test, wire_storage[WIRE_BYTES - 1], KIT_GUARD);
}

static void fill_removed(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, 1);
    rows_literal(builder, "Removed.\n");
    rows_begin(builder, 2);
    rows_literal(builder, "person ");
    rows_unsigned(builder, 1, 2);
    rows_literal(builder, ": ");
    rows_text(builder, 2, (core_str_t){"Old Example", 11});
    rows_literal(builder, "; removed\n");
}

static void t_a_whole_reply_tail_is_pinned_byte_for_byte(ctest_t *test) {
    static const unsigned char expected[] = {
        ROWS_TAG_ROW, 1, 0, ROWS_TAG_LITERAL, 9, 0, 'R', 'e', 'm', 'o', 'v', 'e', 'd', '.', '\n',
        ROWS_TAG_ROW, 2, 0, ROWS_TAG_LITERAL, 7, 0, 'p', 'e', 'r', 's', 'o', 'n', ' ',
        ROWS_TAG_UNSIGNED, 1, 2, 0, 0, 0, 0, 0, 0, 0, ROWS_TAG_LITERAL, 2, 0, ':', ' ',
        ROWS_TAG_TEXT, 2, 11, 0, 'O', 'l', 'd', ' ', 'E', 'x', 'a', 'm', 'p', 'l', 'e',
        ROWS_TAG_LITERAL, 10, 0, ';', ' ', 'r', 'e', 'm', 'o', 'v', 'e', 'd', '\n'};
    const kit_answer *answer = kit_reply(fill_removed, NULL, 0);
    CHECK_EQ_MEM(test, kit_tail(), answer->prepared, expected, sizeof expected);
    CHECK_EQ_U64(test, answer->fixed.rows, 2);
    CHECK_EQ_U64(test, answer->fixed.bytes, sizeof expected);
    CHECK_EQ_STR(test, answer->text, "Removed.\nperson 2: Old Example; removed\n");
}

CTEST_SUITE("rows_wire",
            {"a_row_is_its_tag_and_the_shape_little_endian", t_a_row_is_its_tag_and_the_shape_little_endian},
            {"a_literal_is_its_tag_the_length_and_the_bytes", t_a_literal_is_its_tag_the_length_and_the_bytes},
            {"a_text_is_its_tag_the_key_the_length_and_the_bytes",
             t_a_text_is_its_tag_the_key_the_length_and_the_bytes},
            {"numbers_are_the_tag_the_key_and_eight_bytes_little_endian",
             t_numbers_are_the_tag_the_key_and_eight_bytes_little_endian},
            {"a_cell_before_any_row_opens_a_row_of_shape_zero", t_a_cell_before_any_row_opens_a_row_of_shape_zero},
            {"an_empty_text_is_written_as_a_cell", t_an_empty_text_is_written_as_a_cell},
            {"the_bytes_after_the_last_cell_are_untouched", t_the_bytes_after_the_last_cell_are_untouched},
            {"a_whole_reply_tail_is_pinned_byte_for_byte", t_a_whole_reply_tail_is_pinned_byte_for_byte})
