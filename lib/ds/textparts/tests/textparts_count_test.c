#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"

void tpfx_reset(void);
void tpfx_add(const char *ch, size_t times);
void tpfx_add_bytes(const char *bytes, size_t n);
core_str_t tpfx_text(void);

static const char E_ACUTE[] = "\xC3\xA9";
static const char EURO[] = "\xE2\x82\xAC";
static const char FACE[] = "\xF0\x9F\x98\x80";

static size_t count_of(const char *ch, size_t times) {
    tpfx_reset();
    tpfx_add(ch, times);
    return textparts_count(tpfx_text());
}

static size_t count_bytes(const char *bytes, size_t n) {
    tpfx_reset();
    tpfx_add("a", 3);
    tpfx_add_bytes(bytes, n);
    tpfx_add("b", 3);
    return textparts_count(tpfx_text());
}

static void t_empty_text_has_no_parts(ctest_t *t) {
    CHECK_EQ_U64(t, textparts_count((core_str_t){NULL, 0}), 0);
    CHECK_EQ_U64(t, textparts_count((core_str_t){"", 0}), 0);
}

static void t_null_pointer_with_length_has_no_parts(ctest_t *t) {
    CHECK_EQ_U64(t, textparts_count((core_str_t){NULL, 5}), 0);
}

static void t_one_byte_is_one_part(ctest_t *t) {
    CHECK_EQ_U64(t, count_of("a", 1), 1);
}

static void t_fifty_two_bytes_fill_one_part(ctest_t *t) {
    CHECK_EQ_U64(t, count_of("a", 52), 1);
    CHECK_EQ_U64(t, count_of("a", 53), 2);
    CHECK_EQ_U64(t, count_of("a", 104), 2);
    CHECK_EQ_U64(t, count_of("a", 105), 3);
}

static void t_cut_never_splits_a_character(ctest_t *t) {
    CHECK_EQ_U64(t, count_of(E_ACUTE, 26), 1);
    CHECK_EQ_U64(t, count_of(E_ACUTE, 27), 2);
    CHECK_EQ_U64(t, count_of(EURO, 17), 1);
    CHECK_EQ_U64(t, count_of(EURO, 18), 2);
    CHECK_EQ_U64(t, count_of(FACE, 13), 1);
    CHECK_EQ_U64(t, count_of(FACE, 14), 2);
}

static void t_character_that_straddles_the_boundary_moves_to_the_next_part(ctest_t *t) {
    tpfx_reset();
    tpfx_add("a", 51);
    tpfx_add(E_ACUTE, 1);
    CHECK_EQ_U64(t, textparts_count(tpfx_text()), 2);
    tpfx_reset();
    tpfx_add("a", 50);
    tpfx_add(E_ACUTE, 1);
    CHECK_EQ_U64(t, textparts_count(tpfx_text()), 1);
}

static void t_two_hundred_fifty_five_full_parts_are_the_limit(ctest_t *t) {
    CHECK_EQ_U64(t, count_of("a", 255 * 52), 255);
    CHECK_EQ_U64(t, count_of("a", 255 * 52 + 1), 0);
}

static void t_short_text_that_needs_more_than_255_parts_has_none(ctest_t *t) {
    CHECK_EQ_U64(t, count_of(EURO, 255 * 17), 255);
    CHECK_EQ_U64(t, count_of(EURO, 255 * 17 + 1), 0);
    CHECK(t, 3 * (255 * 17 + 1) < 255 * 52);
}

static void t_nul_bytes_are_characters(ctest_t *t) {
    CHECK_EQ_U64(t, count_bytes("\0\0", 2), 1);
}

static void t_invalid_utf8_has_no_parts(ctest_t *t) {
    CHECK_EQ_U64(t, count_bytes("\x80", 1), 0);
    CHECK_EQ_U64(t, count_bytes("\xC0\x80", 2), 0);
    CHECK_EQ_U64(t, count_bytes("\xC1\xBF", 2), 0);
    CHECK_EQ_U64(t, count_bytes("\xE0\x9F\xBF", 3), 0);
    CHECK_EQ_U64(t, count_bytes("\xED\xA0\x80", 3), 0);
    CHECK_EQ_U64(t, count_bytes("\xF0\x8F\xBF\xBF", 4), 0);
    CHECK_EQ_U64(t, count_bytes("\xF4\x90\x80\x80", 4), 0);
    CHECK_EQ_U64(t, count_bytes("\xF5\x80\x80\x80", 4), 0);
    CHECK_EQ_U64(t, count_bytes("\xFF", 1), 0);
    CHECK_EQ_U64(t, count_bytes("\xE2\x82", 2), 0);
}

static void t_boundary_code_points_are_valid(ctest_t *t) {
    CHECK_EQ_U64(t, count_bytes("\x7F", 1), 1);
    CHECK_EQ_U64(t, count_bytes("\xC2\x80", 2), 1);
    CHECK_EQ_U64(t, count_bytes("\xE0\xA0\x80", 3), 1);
    CHECK_EQ_U64(t, count_bytes("\xED\x9F\xBF", 3), 1);
    CHECK_EQ_U64(t, count_bytes("\xEE\x80\x80", 3), 1);
    CHECK_EQ_U64(t, count_bytes("\xF0\x90\x80\x80", 4), 1);
    CHECK_EQ_U64(t, count_bytes("\xF4\x8F\xBF\xBF", 4), 1);
}

static void t_truncated_character_at_the_end_is_invalid(ctest_t *t) {
    tpfx_reset();
    tpfx_add("a", 10);
    tpfx_add_bytes("\xF0\x9F\x98", 3);
    CHECK_EQ_U64(t, textparts_count(tpfx_text()), 0);
}

static void t_invalid_byte_in_a_later_part_has_no_parts(ctest_t *t) {
    tpfx_reset();
    tpfx_add("a", 200);
    tpfx_add_bytes("\xBF", 1);
    CHECK_EQ_U64(t, textparts_count(tpfx_text()), 0);
}

CTEST_SUITE("textparts_count",
    {"empty_text_has_no_parts", t_empty_text_has_no_parts},
    {"null_pointer_with_length_has_no_parts", t_null_pointer_with_length_has_no_parts},
    {"one_byte_is_one_part", t_one_byte_is_one_part},
    {"fifty_two_bytes_fill_one_part", t_fifty_two_bytes_fill_one_part},
    {"cut_never_splits_a_character", t_cut_never_splits_a_character},
    {"character_that_straddles_the_boundary_moves_to_the_next_part",
        t_character_that_straddles_the_boundary_moves_to_the_next_part},
    {"two_hundred_fifty_five_full_parts_are_the_limit", t_two_hundred_fifty_five_full_parts_are_the_limit},
    {"short_text_that_needs_more_than_255_parts_has_none", t_short_text_that_needs_more_than_255_parts_has_none},
    {"nul_bytes_are_characters", t_nul_bytes_are_characters},
    {"invalid_utf8_has_no_parts", t_invalid_utf8_has_no_parts},
    {"boundary_code_points_are_valid", t_boundary_code_points_are_valid},
    {"truncated_character_at_the_end_is_invalid", t_truncated_character_at_the_end_is_invalid},
    {"invalid_byte_in_a_later_part_has_no_parts", t_invalid_byte_in_a_later_part_has_no_parts})
