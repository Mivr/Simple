#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"
#include "lib/view/rows/tests/masked_tables.h"

enum { MASKED_STORAGE = 70100, MASKED_LENGTH_MAX = 65535, MASKED_CELL_TEXT = 3, MASKED_FLAT_CELLS = 10922 };

typedef struct masked_subject {
    core_str_t text;
    uint8_t rule;
} masked_subject;

static unsigned char masked_values[MASKED_TABLE_BYTES];
static unsigned char masked_storage[MASKED_STORAGE];
static char masked_flat_expected[ROWS_TEXT_MAX];

static void masked_fill(rows *builder, const void *subject) {
    const masked_subject *item = subject;
    rows_literal(builder, "<");
    rows_text_masked(builder, 5, item->text, item->rule);
    rows_literal(builder, ">");
}

static void masked_compare(ctest_t *test, masked_subject item, const unsigned char *expected, size_t length) {
    const kit_answer *answer = kit_reply(masked_fill, &item, 0);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), length + 2);
    CHECK_EQ_U64(test, (unsigned char)answer->text[0], '<');
    CHECK_EQ_MEM(test, answer->text + 1, length, expected, length);
    CHECK_EQ_U64(test, (unsigned char)answer->text[length + 1], '>');
}

static void masked_twin(ctest_t *test, const unsigned char *table, uint8_t rule, uint32_t byte_count) {
    for (size_t value = 0; value < MASKED_TABLE_BYTES; value++) masked_values[value] = (unsigned char)value;
    for (size_t value = 0; value < byte_count; value++) {
        const unsigned char frame[5] = {'a', 'b', (unsigned char)value, 'c', 'd'};
        const unsigned char shown[5] = {'a', 'b', table[value], 'c', 'd'};
        masked_compare(test, (masked_subject){{(const char *)masked_values + value, 1}, rule}, table + value, 1);
        masked_compare(test, (masked_subject){{(const char *)frame, sizeof frame}, rule}, shown, sizeof shown);
    }
    masked_compare(test, (masked_subject){{(const char *)masked_values, MASKED_TABLE_BYTES}, rule}, table,
                   MASKED_TABLE_BYTES);
    masked_compare(test, (masked_subject){{(const char *)masked_values + 1, MASKED_TABLE_BYTES - 1}, rule}, table + 1,
                   MASKED_TABLE_BYTES - 1);
    masked_compare(test, (masked_subject){{NULL, 0}, rule}, table, 0);
}

static void t_masked_text_matches_postool_and_caltool(ctest_t *test) {
    static const char valid[] = "a\tb\x01\xc3\xa9\x7f\xe2\x82\xac\x1f\xf0\x9d\x84\x9e" "z\n";
    static const char shown[] = "a b \xc3\xa9 \xe2\x82\xac \xf0\x9d\x84\x9e" "z ";
    masked_twin(test, masked_table_postool, ROWS_MASK_SPACE, MASKED_TABLE_BYTES);
    masked_compare(test, (masked_subject){{valid, sizeof valid - 1}, ROWS_MASK_SPACE}, (const unsigned char *)shown,
                   sizeof shown - 1);
}

static void t_masked_text_matches_shifttool(ctest_t *test) {
    static const char text[] = "a\tb\x01\xc3\xa9\x7f\xe2\x82\xac\x1f z\n";
    static const char shown[] = "a?b?\xc3\xa9?\xe2\x82\xac?" " z?";
    masked_twin(test, masked_table_shifttool, ROWS_MASK_QUESTION, MASKED_TABLE_BYTES);
    masked_compare(test, (masked_subject){{text, sizeof text - 1}, ROWS_MASK_QUESTION}, (const unsigned char *)shown,
                   sizeof shown - 1);
}

static void t_the_two_rules_differ_only_on_the_bytes_below_0x20_and_0x7f(ctest_t *test) {
    for (size_t value = 0; value < MASKED_TABLE_BYTES; value++) {
        bool control = value < 0x20 || value == 0x7F;
        CHECK_EQ_U64(test, masked_table_postool[value], control ? ' ' : value);
        CHECK_EQ_U64(test, masked_table_shifttool[value], control ? '?' : value);
    }
}

static void t_a_masked_text_is_its_tag_key_rule_length_and_bytes_as_given(ctest_t *test) {
    static const unsigned char expected[] = {ROWS_TAG_ROW, 2, 0, ROWS_TAG_MASKED, 9, ROWS_MASK_QUESTION, 4, 0,
                                             'a', '\n', 0, 0x7F};
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    rows_begin(&builder, 2);
    rows_text_masked(&builder, 9, (core_str_t){"a\n\0\x7f", 4}, ROWS_MASK_QUESTION);
    CHECK_EQ_MEM(test, masked_storage, builder.used, expected, sizeof expected);
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "a???");
}

static void t_a_masked_cell_costs_five_tail_bytes_over_its_text(ctest_t *test) {
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    rows_text_masked(&builder, 1, (core_str_t){"abc", 3}, ROWS_MASK_SPACE);
    CHECK_EQ_U64(test, builder.used, 3 + 5 + 3);
    CHECK_EQ_U64(test, masked_storage[5], ROWS_MASK_SPACE);
    rows_text_masked(&builder, 1, (core_str_t){NULL, 0}, ROWS_MASK_QUESTION);
    CHECK_EQ_U64(test, builder.used, 3 + 5 + 3 + 5);
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "abc");
}

static void t_shown_and_column_count_a_masked_cell_by_its_bytes(ctest_t *test) {
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    rows_text_masked(&builder, 1, (core_str_t){"a\tb\x7f", 4}, ROWS_MASK_SPACE);
    CHECK_EQ_U64(test, rows_shown(&builder), 4);
    CHECK_EQ_U64(test, rows_column(&builder), 4);
    rows_text_masked(&builder, 1, (core_str_t){"\xc3\xa9\n\x01", 4}, ROWS_MASK_QUESTION);
    CHECK_EQ_U64(test, rows_shown(&builder), 8);
    CHECK_EQ_U64(test, rows_column(&builder), 8);
    rows_literal(&builder, "x\ny");
    CHECK_EQ_U64(test, rows_column(&builder), 1);
    rows_text_masked(&builder, 1, (core_str_t){"\n\n", 2}, ROWS_MASK_SPACE);
    CHECK_EQ_U64(test, rows_shown(&builder), 13);
    CHECK_EQ_U64(test, rows_column(&builder), 3);
    rows_pad_to(&builder, 6);
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), rows_shown(&builder));
    CHECK_EQ_STR(test, kit_rendered(), "a b \xc3\xa9??x\ny     ");
}

static void masked_fill_aligned(rows *builder, const void *subject) {
    const masked_subject *item = subject;
    rows_begin(builder, 1);
    rows_text_masked(builder, 1, item->text, item->rule);
    rows_pad_to(builder, 8);
    rows_unsigned_right(builder, 2, 42, rows_column(builder) + 5);
    rows_literal(builder, "|");
}

static void t_a_masked_cell_aligns_the_cells_after_it(ctest_t *test) {
    masked_subject item = {{"a\x01\x7f", 3}, ROWS_MASK_QUESTION};
    const kit_answer *answer = kit_reply(masked_fill_aligned, &item, 0);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_STR(test, answer->text, "a??     "
                                     "   42|");
    item = (masked_subject){{"\xc3\xa9", 2}, ROWS_MASK_SPACE};
    CHECK_EQ_STR(test, kit_text_of(masked_fill_aligned, &item), "\xc3\xa9      "
                                                                  "   42|");
}

static void masked_fill_many(rows *builder, const void *subject) {
    const masked_subject *item = subject;
    for (uint32_t cell = 0; cell < item->text.len; cell++) {
        rows_text_masked(builder, 1, (core_str_t){"a\x01\x7f", MASKED_CELL_TEXT}, item->rule);
    }
}

static const char *masked_flat_text(uint32_t cells, char mask) {
    for (uint32_t cell = 0; cell < cells; cell++) {
        masked_flat_expected[cell * MASKED_CELL_TEXT] = 'a';
        masked_flat_expected[cell * MASKED_CELL_TEXT + 1] = mask;
        masked_flat_expected[cell * MASKED_CELL_TEXT + 2] = mask;
    }
    masked_flat_expected[cells * MASKED_CELL_TEXT] = '\0';
    return masked_flat_expected;
}

static void masked_check_flat(ctest_t *test, uint8_t rule, char mask) {
    masked_subject item = {{NULL, MASKED_FLAT_CELLS}, rule};
    const kit_answer *answer = kit_reply(masked_fill_many, &item, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 0);
    CHECK_EQ_U64(test, answer->fixed.rows, 1);
    CHECK_EQ_U64(test, answer->prepared, 6 + MASKED_FLAT_CELLS * MASKED_CELL_TEXT);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_tail()[3], ROWS_TAG_LITERAL);
    CHECK_EQ_MEM(test, kit_tail() + 6, 6, masked_flat_text(2, mask), 6);
    CHECK_EQ_STR(test, answer->text, masked_flat_text(MASKED_FLAT_CELLS, mask));
}

static void t_a_masked_cell_inside_a_flat_reply_is_written_already_masked(ctest_t *test) {
    masked_check_flat(test, ROWS_MASK_SPACE, ' ');
    masked_check_flat(test, ROWS_MASK_QUESTION, '?');
}

static void t_a_flat_reply_overflows_one_masked_cell_past_the_text_cap(ctest_t *test) {
    masked_subject item = {{NULL, MASKED_FLAT_CELLS + 1}, ROWS_MASK_SPACE};
    const kit_answer *answer = kit_reply(masked_fill_many, &item, 0);
    CHECK_EQ_U64(test, answer->fixed.overflow, 1);
    CHECK_EQ_U64(test, answer->prepared, 0);
    CHECK(test, answer->guards_kept);
}

static void t_a_tail_with_a_masked_rule_other_than_one_or_two_is_malformed(ctest_t *test) {
    unsigned char rules[] = {0, 3, 4, 127, 128, 255};
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    rows_text_masked(&builder, 1, (core_str_t){"abc", 3}, ROWS_MASK_SPACE);
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    for (size_t index = 0; index < sizeof rules; index++) {
        masked_storage[5] = rules[index];
        CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_MALFORMED);
        CHECK_EQ_U64(test, kit_rendered_length(), 0);
    }
    masked_storage[5] = ROWS_MASK_QUESTION;
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_STR(test, kit_rendered(), "abc");
}

static void t_every_cut_inside_a_masked_cell_is_malformed(ctest_t *test) {
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    rows_text_masked(&builder, 1, (core_str_t){"abc", 3}, ROWS_MASK_SPACE);
    CHECK_EQ_U64(test, builder.used, 11);
    for (uint32_t length = 4; length < builder.used; length++) {
        CHECK_EQ_U64(test, kit_render(masked_storage, length), ROWS_MALFORMED);
    }
    masked_storage[6] = 4;
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_MALFORMED);
}

static void t_a_masked_text_with_any_other_rule_is_refused_at_build_time(ctest_t *test) {
    unsigned char rules[] = {0, 3, 4, 255};
    for (size_t index = 0; index < sizeof rules; index++) {
        rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
        rows_begin(&builder, 1);
        rows_text_masked(&builder, 1, (core_str_t){"abc", 3}, rules[index]);
        CHECK(test, builder.overflow);
        CHECK_EQ_U64(test, builder.used, 3);
        CHECK_EQ_U64(test, builder.shown, 0);
    }
    masked_subject item = {{"abc", 3}, 3};
    CHECK_EQ_U64(test, kit_reply(masked_fill, &item, 0)->fixed.overflow, 1);
    CHECK_EQ_U64(test, kit_reply(masked_fill, &item, 0)->prepared, 0);
}

static void t_a_masked_text_of_65535_bytes_fits_and_one_more_overflows(ctest_t *test) {
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    core_str_t tabs = {rows_kit_repeat('\t', MASKED_LENGTH_MAX), MASKED_LENGTH_MAX};
    rows_text_masked(&builder, 1, tabs, ROWS_MASK_SPACE);
    CHECK(test, !builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3 + 5 + MASKED_LENGTH_MAX);
    builder = (rows){.bytes = masked_storage, .capacity = MASKED_STORAGE};
    tabs = (core_str_t){rows_kit_repeat('s', MASKED_LENGTH_MAX + 1), MASKED_LENGTH_MAX + 1};
    rows_text_masked(&builder, 1, tabs, ROWS_MASK_SPACE);
    CHECK(test, builder.overflow);
    CHECK_EQ_U64(test, builder.used, 3);
    rows_text_masked(NULL, 1, (core_str_t){"a", 1}, ROWS_MASK_SPACE);
}

static void t_masked_text_counts_to_the_text_cap(ctest_t *test) {
    rows builder = {.bytes = masked_storage, .capacity = MASKED_STORAGE};
    core_str_t lines = {rows_kit_repeat('\n', ROWS_TEXT_MAX - 1), ROWS_TEXT_MAX - 1};
    rows_text_masked(&builder, 1, lines, ROWS_MASK_QUESTION);
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_RENDERED);
    CHECK_EQ_U64(test, kit_rendered_length(), ROWS_TEXT_MAX - 1);
    CHECK_EQ_U64(test, (unsigned char)kit_rendered()[ROWS_TEXT_MAX - 2], '?');
    rows_literal(&builder, "x");
    CHECK_EQ_U64(test, kit_render(masked_storage, builder.used), ROWS_TOO_LONG);
}

static void masked_fill_restored(rows *builder, const void *subject) {
    const masked_subject *item = subject;
    rows mark;
    rows_literal(builder, "head ");
    mark = *builder;
    rows_text_masked(builder, 1, item->text, item->rule);
    rows_literal(builder, " dropped");
    rows_restore(builder, &mark);
    rows_text_masked(builder, 1, (core_str_t){"\x01z", 2}, ROWS_MASK_SPACE);
}

static void t_restore_across_a_masked_cell_drops_it_in_both_passes(ctest_t *test) {
    masked_subject item = {{"a\tb", 3}, ROWS_MASK_QUESTION};
    const kit_answer *answer = kit_reply(masked_fill_restored, &item, 0);
    CHECK(test, answer->agreed && answer->guards_kept && answer->rendered == ROWS_RENDERED);
    CHECK_EQ_STR(test, answer->text, "head  z");
    CHECK_EQ_U64(test, answer->prepared, 3 + 3 + 5 + 5 + 2);
    CHECK_EQ_U64(test, answer->fixed.rows, 1);
}

CTEST_SUITE("rows_masked", {"masked_text_matches_postool_and_caltool", t_masked_text_matches_postool_and_caltool},
            {"masked_text_matches_shifttool", t_masked_text_matches_shifttool},
            {"the_two_rules_differ_only_on_the_bytes_below_0x20_and_0x7f",
             t_the_two_rules_differ_only_on_the_bytes_below_0x20_and_0x7f},
            {"a_masked_text_is_its_tag_key_rule_length_and_bytes_as_given",
             t_a_masked_text_is_its_tag_key_rule_length_and_bytes_as_given},
            {"a_masked_cell_costs_five_tail_bytes_over_its_text", t_a_masked_cell_costs_five_tail_bytes_over_its_text},
            {"shown_and_column_count_a_masked_cell_by_its_bytes", t_shown_and_column_count_a_masked_cell_by_its_bytes},
            {"a_masked_cell_aligns_the_cells_after_it", t_a_masked_cell_aligns_the_cells_after_it},
            {"a_masked_cell_inside_a_flat_reply_is_written_already_masked",
             t_a_masked_cell_inside_a_flat_reply_is_written_already_masked},
            {"a_flat_reply_overflows_one_masked_cell_past_the_text_cap",
             t_a_flat_reply_overflows_one_masked_cell_past_the_text_cap},
            {"a_tail_with_a_masked_rule_other_than_one_or_two_is_malformed",
             t_a_tail_with_a_masked_rule_other_than_one_or_two_is_malformed},
            {"every_cut_inside_a_masked_cell_is_malformed", t_every_cut_inside_a_masked_cell_is_malformed},
            {"a_masked_text_with_any_other_rule_is_refused_at_build_time",
             t_a_masked_text_with_any_other_rule_is_refused_at_build_time},
            {"a_masked_text_of_65535_bytes_fits_and_one_more_overflows",
             t_a_masked_text_of_65535_bytes_fits_and_one_more_overflows},
            {"masked_text_counts_to_the_text_cap", t_masked_text_counts_to_the_text_cap},
            {"restore_across_a_masked_cell_drops_it_in_both_passes",
             t_restore_across_a_masked_cell_drops_it_in_both_passes})
