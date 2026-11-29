#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"

textparts_part_t tpfx_part(size_t part, size_t n_parts, const char *text);

enum { DST_CAP = 64, DIRT = 0x6B };

static char g_dst[DST_CAP];
static char g_dst_before[DST_CAP];
static textparts_state_t g_state;
static textparts_state_t g_state_before;

static void start(void) {
    memset(g_dst, DIRT, sizeof g_dst);
    memset(&g_state, 0, sizeof g_state);
}

static textparts_rc_t put(size_t part, size_t n_parts, const char *text) {
    textparts_part_t p = tpfx_part(part, n_parts, text);
    return textparts_apply(&g_state, g_dst, sizeof g_dst, &p);
}

static void remember(void) {
    memcpy(g_dst_before, g_dst, sizeof g_dst);
    g_state_before = g_state;
}

static bool unchanged(void) {
    return memcmp(g_dst, g_dst_before, sizeof g_dst) == 0 &&
           memcmp(&g_state, &g_state_before, sizeof g_state) == 0;
}

static bool refused_without_change(textparts_rc_t rc) {
    return rc == TEXTPARTS_REFUSED && unchanged();
}

static bool text_is(const char *want) {
    return core_str_eq(textparts_text(&g_state, g_dst), core_str_from_cstr(want));
}

static void t_parts_in_order_complete_the_text(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 3, "ab"), TEXTPARTS_MORE);
    CHECK_EQ_I64(t, put(1, 3, "cd"), TEXTPARTS_MORE);
    CHECK(t, !textparts_complete(&g_state));
    CHECK_EQ_I64(t, put(2, 3, "e"), TEXTPARTS_COMPLETE);
    CHECK(t, textparts_complete(&g_state));
    CHECK(t, text_is("abcde"));
}

static void t_single_part_completes_at_once(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 1, "solo"), TEXTPARTS_COMPLETE);
    CHECK(t, text_is("solo"));
}

static void t_dst_is_not_nul_terminated(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 1, "abc"), TEXTPARTS_COMPLETE);
    CHECK_EQ_U64(t, (unsigned char)g_dst[3], DIRT);
}

static void t_text_is_empty_until_complete(ctest_t *t) {
    core_str_t s;
    start();
    s = textparts_text(&g_state, g_dst);
    CHECK(t, s.ptr == NULL && s.len == 0);
    CHECK_EQ_I64(t, put(0, 2, "ab"), TEXTPARTS_MORE);
    s = textparts_text(&g_state, g_dst);
    CHECK(t, s.ptr == NULL && s.len == 0);
}

static void t_text_of_null_arguments_is_empty(ctest_t *t) {
    core_str_t s;
    start();
    CHECK_EQ_I64(t, put(0, 1, "ab"), TEXTPARTS_COMPLETE);
    s = textparts_text(&g_state, NULL);
    CHECK(t, s.ptr == NULL && s.len == 0);
    s = textparts_text(NULL, g_dst);
    CHECK(t, s.ptr == NULL && s.len == 0);
    CHECK(t, !textparts_complete(NULL));
}

static void t_first_part_must_be_part_zero(ctest_t *t) {
    start();
    remember();
    CHECK(t, refused_without_change(put(1, 2, "b")));
}

static void t_skipped_or_repeated_part_is_refused(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 4, "a"), TEXTPARTS_MORE);
    remember();
    CHECK(t, refused_without_change(put(2, 4, "c")));
    CHECK_EQ_I64(t, put(1, 4, "b"), TEXTPARTS_MORE);
    remember();
    CHECK(t, refused_without_change(put(1, 4, "b")));
}

static void t_part_of_another_count_is_refused(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 3, "a"), TEXTPARTS_MORE);
    remember();
    CHECK(t, refused_without_change(put(1, 2, "b")));
    CHECK(t, refused_without_change(put(1, 4, "b")));
    CHECK_EQ_I64(t, put(1, 3, "b"), TEXTPARTS_MORE);
}

static void t_part_after_completion_is_refused(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 2, "a"), TEXTPARTS_MORE);
    CHECK_EQ_I64(t, put(1, 2, "b"), TEXTPARTS_COMPLETE);
    remember();
    CHECK(t, refused_without_change(put(1, 2, "b")));
    CHECK(t, refused_without_change(put(2, 3, "c")));
    CHECK(t, text_is("ab"));
}

static void t_part_zero_after_completion_restarts(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 1, "old text"), TEXTPARTS_COMPLETE);
    CHECK_EQ_I64(t, put(0, 2, "ne"), TEXTPARTS_MORE);
    CHECK(t, !textparts_complete(&g_state));
    CHECK_EQ_I64(t, put(1, 2, "w"), TEXTPARTS_COMPLETE);
    CHECK(t, text_is("new"));
}

static void t_part_zero_midway_restarts(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, put(0, 3, "aaaa"), TEXTPARTS_MORE);
    CHECK_EQ_I64(t, put(1, 3, "bbbb"), TEXTPARTS_MORE);
    CHECK_EQ_I64(t, put(0, 2, "x"), TEXTPARTS_MORE);
    CHECK_EQ_I64(t, put(1, 2, "y"), TEXTPARTS_COMPLETE);
    CHECK(t, text_is("xy"));
}

static void t_part_that_exceeds_cap_is_refused(ctest_t *t) {
    textparts_part_t p = tpfx_part(1, 2, "def");
    start();
    CHECK_EQ_I64(t, put(0, 2, "abc"), TEXTPARTS_MORE);
    remember();
    CHECK(t, refused_without_change(textparts_apply(&g_state, g_dst, 5, &p)));
    CHECK_EQ_I64(t, textparts_apply(&g_state, g_dst, 6, &p), TEXTPARTS_COMPLETE);
    CHECK(t, text_is("abcdef"));
}

static void t_part_zero_that_exceeds_cap_keeps_the_old_state(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "toolong");
    start();
    CHECK_EQ_I64(t, put(0, 1, "kept"), TEXTPARTS_COMPLETE);
    remember();
    CHECK(t, refused_without_change(textparts_apply(&g_state, g_dst, 6, &p)));
    CHECK(t, text_is("kept"));
}

static void t_malformed_part_is_refused(ctest_t *t) {
    textparts_part_t p = tpfx_part(1, 2, "b");
    start();
    CHECK_EQ_I64(t, put(0, 2, "a"), TEXTPARTS_MORE);
    remember();
    p.text[5] = 'x';
    CHECK(t, refused_without_change(textparts_apply(&g_state, g_dst, sizeof g_dst, &p)));
    CHECK(t, refused_without_change(put(1, 2, "\xC3")));
    CHECK(t, refused_without_change(put(1, 2, "")));
}

static void t_null_arguments_are_refused(ctest_t *t) {
    textparts_part_t p = tpfx_part(0, 1, "a");
    start();
    remember();
    CHECK(t, refused_without_change(textparts_apply(NULL, g_dst, sizeof g_dst, &p)));
    CHECK(t, refused_without_change(textparts_apply(&g_state, NULL, sizeof g_dst, &p)));
    CHECK(t, refused_without_change(textparts_apply(&g_state, g_dst, sizeof g_dst, NULL)));
    CHECK(t, refused_without_change(textparts_apply(&g_state, g_dst, 0, &p)));
}

CTEST_SUITE("textparts_apply",
    {"parts_in_order_complete_the_text", t_parts_in_order_complete_the_text},
    {"single_part_completes_at_once", t_single_part_completes_at_once},
    {"dst_is_not_nul_terminated", t_dst_is_not_nul_terminated},
    {"text_is_empty_until_complete", t_text_is_empty_until_complete},
    {"text_of_null_arguments_is_empty", t_text_of_null_arguments_is_empty},
    {"first_part_must_be_part_zero", t_first_part_must_be_part_zero},
    {"skipped_or_repeated_part_is_refused", t_skipped_or_repeated_part_is_refused},
    {"part_of_another_count_is_refused", t_part_of_another_count_is_refused},
    {"part_after_completion_is_refused", t_part_after_completion_is_refused},
    {"part_zero_after_completion_restarts", t_part_zero_after_completion_restarts},
    {"part_zero_midway_restarts", t_part_zero_midway_restarts},
    {"part_that_exceeds_cap_is_refused", t_part_that_exceeds_cap_is_refused},
    {"part_zero_that_exceeds_cap_keeps_the_old_state", t_part_zero_that_exceeds_cap_keeps_the_old_state},
    {"malformed_part_is_refused", t_malformed_part_is_refused},
    {"null_arguments_are_refused", t_null_arguments_are_refused})
