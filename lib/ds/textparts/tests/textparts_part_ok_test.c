#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"

textparts_part_t tpfx_part(size_t part, size_t n_parts, const char *text);

static void t_well_formed_part_is_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "hi");
    CHECK(t, textparts_part_ok(&p));
}

static void t_full_part_of_fifty_two_bytes_is_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(3, 4, "0123456789012345678901234567890123456789012345678901");
    CHECK_EQ_U64(t, p.len, 52);
    CHECK(t, textparts_part_ok(&p));
}

static void t_owner_and_field_are_not_judged(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "hi");
    p.owner[0] = 0xEE;
    p.owner[15] = 0x01;
    p.field = 0x7F;
    CHECK(t, textparts_part_ok(&p));
}

static void t_null_part_is_not_ok(ctest_t *t) {
    CHECK(t, !textparts_part_ok(NULL));
}

static void t_empty_part_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "");
    CHECK(t, !textparts_part_ok(&p));
}

static void t_length_over_fifty_two_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "a");
    p.len = 53;
    CHECK(t, !textparts_part_ok(&p));
    p.len = 255;
    CHECK(t, !textparts_part_ok(&p));
}

static void t_zero_part_count_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 0, "a");
    CHECK(t, !textparts_part_ok(&p));
}

static void t_part_index_at_or_beyond_the_count_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(2, 2, "a");
    CHECK(t, !textparts_part_ok(&p));
    p = tpfx_part(255, 255, "a");
    CHECK(t, !textparts_part_ok(&p));
    p = tpfx_part(254, 255, "a");
    CHECK(t, textparts_part_ok(&p));
}

static void t_nonzero_byte_beyond_len_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "abc");
    p.text[3] = 'd';
    CHECK(t, !textparts_part_ok(&p));
    p.text[3] = 0;
    p.text[51] = 1;
    CHECK(t, !textparts_part_ok(&p));
}

static void t_invalid_utf8_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "a\xFF");
    CHECK(t, !textparts_part_ok(&p));
    p = tpfx_part(0, 1, "\xED\xA0\x80");
    CHECK(t, !textparts_part_ok(&p));
    p = tpfx_part(0, 1, "\xC0\xAF");
    CHECK(t, !textparts_part_ok(&p));
}

static void t_character_cut_by_len_is_not_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "a\xE2\x82\xAC");
    CHECK(t, textparts_part_ok(&p));
    p.len = 3;
    p.text[3] = 0;
    CHECK(t, !textparts_part_ok(&p));
}

static void t_nul_characters_inside_len_are_ok(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "ab");
    p.len = 4;
    CHECK(t, textparts_part_ok(&p));
}

CTEST_SUITE("textparts_part_ok",
    {"well_formed_part_is_ok", t_well_formed_part_is_ok},
    {"full_part_of_fifty_two_bytes_is_ok", t_full_part_of_fifty_two_bytes_is_ok},
    {"owner_and_field_are_not_judged", t_owner_and_field_are_not_judged},
    {"null_part_is_not_ok", t_null_part_is_not_ok},
    {"empty_part_is_not_ok", t_empty_part_is_not_ok},
    {"length_over_fifty_two_is_not_ok", t_length_over_fifty_two_is_not_ok},
    {"zero_part_count_is_not_ok", t_zero_part_count_is_not_ok},
    {"part_index_at_or_beyond_the_count_is_not_ok", t_part_index_at_or_beyond_the_count_is_not_ok},
    {"nonzero_byte_beyond_len_is_not_ok", t_nonzero_byte_beyond_len_is_not_ok},
    {"invalid_utf8_is_not_ok", t_invalid_utf8_is_not_ok},
    {"character_cut_by_len_is_not_ok", t_character_cut_by_len_is_not_ok},
    {"nul_characters_inside_len_are_ok", t_nul_characters_inside_len_are_ok})
