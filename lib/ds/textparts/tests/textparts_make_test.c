#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"

void tpfx_reset(void);
void tpfx_add(const char *ch, size_t times);
void tpfx_add_bytes(const char *bytes, size_t n);
core_str_t tpfx_text(void);

static const char E_ACUTE[] = "\xC3\xA9";
static const char FACE[] = "\xF0\x9F\x98\x80";

static textparts_part_t dirty_part(unsigned char fill) {
    textparts_part_t p;
    memset(&p, fill, sizeof p);
    return p;
}

static bool zero_from(const textparts_part_t *p, size_t from) {
    size_t k;
    for (k = from; k < TEXTPARTS_PART_BYTES; k++) {
        if (p->text[k] != 0) {
            return false;
        }
    }
    return true;
}

static bool owner_and_field_zero(const textparts_part_t *p) {
    static const uint8_t zero[TEXTPARTS_OWNER_BYTES];
    return p->field == 0 && memcmp(p->owner, zero, sizeof zero) == 0;
}

static void t_single_part_carries_the_whole_text(ctest_t *t) {
    textparts_part_t p = dirty_part(0xA5);
    CHECK(t, textparts_make((core_str_t){"hello", 5}, 0, &p));
    CHECK_EQ_U64(t, p.part, 0);
    CHECK_EQ_U64(t, p.n_parts, 1);
    CHECK_EQ_U64(t, p.len, 5);
    CHECK_EQ_MEM(t, p.text, 5, "hello", 5);
    CHECK(t, zero_from(&p, 5));
    CHECK(t, owner_and_field_zero(&p));
}

static void t_parts_are_cut_greedily(ctest_t *t) {
    textparts_part_t p = dirty_part(0x11);
    tpfx_reset();
    tpfx_add("a", 51);
    tpfx_add(E_ACUTE, 1);
    tpfx_add("z", 1);
    CHECK(t, textparts_make(tpfx_text(), 0, &p));
    CHECK_EQ_U64(t, p.len, 51);
    CHECK_EQ_U64(t, p.n_parts, 2);
    CHECK(t, textparts_make(tpfx_text(), 1, &p));
    CHECK_EQ_U64(t, p.part, 1);
    CHECK_EQ_U64(t, p.len, 3);
    CHECK_EQ_MEM(t, p.text, 3, "\xC3\xA9z", 3);
    CHECK(t, zero_from(&p, 3));
}

static void t_four_byte_characters_fill_fifty_two_bytes(ctest_t *t) {
    textparts_part_t p = dirty_part(0x22);
    tpfx_reset();
    tpfx_add(FACE, 14);
    CHECK(t, textparts_make(tpfx_text(), 0, &p));
    CHECK_EQ_U64(t, p.len, 52);
    CHECK(t, textparts_make(tpfx_text(), 1, &p));
    CHECK_EQ_U64(t, p.len, 4);
    CHECK_EQ_MEM(t, p.text, 4, FACE, 4);
}

static void t_two_equal_calls_give_byte_identical_parts(ctest_t *t) {
    textparts_part_t a = dirty_part(0x00);
    textparts_part_t b = dirty_part(0xFF);
    tpfx_reset();
    tpfx_add("ab", 30);
    CHECK(t, textparts_make(tpfx_text(), 1, &a));
    CHECK(t, textparts_make(tpfx_text(), 1, &b));
    CHECK_EQ_MEM(t, &a, sizeof a, &b, sizeof b);
    CHECK(t, owner_and_field_zero(&b));
    CHECK(t, zero_from(&b, b.len));
}

static void t_every_made_part_passes_part_ok(ctest_t *t) {
    size_t k;
    tpfx_reset();
    tpfx_add("x", 7);
    tpfx_add(FACE, 40);
    tpfx_add(E_ACUTE, 90);
    for (k = 0; k < textparts_count(tpfx_text()); k++) {
        textparts_part_t p = dirty_part(0x77);
        CHECK(t, textparts_make(tpfx_text(), k, &p));
        CHECK(t, textparts_part_ok(&p));
    }
}

static void t_last_of_255_parts_is_made(ctest_t *t) {
    textparts_part_t p = dirty_part(0x33);
    tpfx_reset();
    tpfx_add("q", 255 * 52);
    CHECK(t, textparts_make(tpfx_text(), 254, &p));
    CHECK_EQ_U64(t, p.part, 254);
    CHECK_EQ_U64(t, p.n_parts, 255);
    CHECK_EQ_U64(t, p.len, 52);
}

static void t_part_at_or_beyond_the_count_is_refused_and_out_untouched(ctest_t *t) {
    textparts_part_t p = dirty_part(0x44);
    textparts_part_t before = p;
    tpfx_reset();
    tpfx_add("a", 60);
    CHECK(t, !textparts_make(tpfx_text(), 2, &p));
    CHECK(t, !textparts_make(tpfx_text(), 3, &p));
    CHECK(t, !textparts_make(tpfx_text(), (size_t)-1, &p));
    CHECK_EQ_MEM(t, &p, sizeof p, &before, sizeof before);
}

static void t_text_with_no_parts_is_refused(ctest_t *t) {
    textparts_part_t p = dirty_part(0x55);
    textparts_part_t before = p;
    CHECK(t, !textparts_make((core_str_t){NULL, 0}, 0, &p));
    CHECK(t, !textparts_make((core_str_t){NULL, 3}, 0, &p));
    CHECK(t, !textparts_make((core_str_t){"a\xFF", 2}, 0, &p));
    tpfx_reset();
    tpfx_add("a", 255 * 52 + 1);
    CHECK(t, !textparts_make(tpfx_text(), 0, &p));
    CHECK_EQ_MEM(t, &p, sizeof p, &before, sizeof before);
}

static void t_null_out_is_refused(ctest_t *t) {
    CHECK(t, !textparts_make((core_str_t){"a", 1}, 0, NULL));
}

CTEST_SUITE("textparts_make",
    {"single_part_carries_the_whole_text", t_single_part_carries_the_whole_text},
    {"parts_are_cut_greedily", t_parts_are_cut_greedily},
    {"four_byte_characters_fill_fifty_two_bytes", t_four_byte_characters_fill_fifty_two_bytes},
    {"two_equal_calls_give_byte_identical_parts", t_two_equal_calls_give_byte_identical_parts},
    {"every_made_part_passes_part_ok", t_every_made_part_passes_part_ok},
    {"last_of_255_parts_is_made", t_last_of_255_parts_is_made},
    {"part_at_or_beyond_the_count_is_refused_and_out_untouched",
        t_part_at_or_beyond_the_count_is_refused_and_out_untouched},
    {"text_with_no_parts_is_refused", t_text_with_no_parts_is_refused},
    {"null_out_is_refused", t_null_out_is_refused})
