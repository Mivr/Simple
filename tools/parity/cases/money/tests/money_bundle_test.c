#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/money/mocase_bundle.h"

static char room[65536];
static char again[65536];

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static bool round_trip(const char *base, const char *dump) {
    core_buf_t delta;
    core_buf_t back;
    if (!core_buf_init(&delta, room, sizeof room) || !core_buf_init(&back, again, sizeof again)) {
        return false;
    }
    if (!mocase_delta_make(text(base), text(dump), &delta)) {
        return false;
    }
    return mocase_delta_apply(text(base), core_buf_str(&delta), &back) && core_str_eq(core_buf_str(&back), text(dump));
}

static void t_a_delta_gives_the_dump_back_from_its_base(ctest_t *test) {
    CHECK(test, round_trip("a\nb\nc\n", "a\nb\nc\n"));
    CHECK(test, round_trip("a\nb\nc\n", "a\nx\nc\n"));
    CHECK(test, round_trip("a\nb\nc\n", "a\nc\n"));
    CHECK(test, round_trip("a\nb\nc\n", "a\nb\nq\nr\nc\n"));
    CHECK(test, round_trip("a\nb\nc\n", "a\nb\nc\nd\ne\n"));
    CHECK(test, round_trip("a\nb\nc\n", "a\n"));
    CHECK(test, round_trip("a\nb\nc\n", ""));
    CHECK(test, round_trip("", "a\nb\n"));
    CHECK(test, round_trip("", ""));
}

static void t_an_equal_dump_is_one_line_of_delta(ctest_t *test) {
    core_buf_t delta;
    CHECK(test, core_buf_init(&delta, room, sizeof room));
    CHECK(test, mocase_delta_make(text("a\nb\n"), text("a\nb\n"), &delta));
    CHECK(test, core_str_eq(core_buf_str(&delta), text("=2\n")));
}

static void t_a_changed_line_is_one_skip_and_one_addition(ctest_t *test) {
    core_buf_t delta;
    CHECK(test, core_buf_init(&delta, room, sizeof room));
    CHECK(test, mocase_delta_make(text("a\nb\nc\n"), text("a\nx\nc\n"), &delta));
    CHECK(test, core_str_eq(core_buf_str(&delta), text("=1\n-1\n+x\n=1\n")));
}

static bool applies(const char *base, const char *delta) {
    core_buf_t out;
    return core_buf_init(&out, again, sizeof again) && mocase_delta_apply(text(base), text(delta), &out);
}

static void t_a_malformed_delta_is_refused(ctest_t *test) {
    CHECK(test, applies("a\nb\n", "=2\n"));
    CHECK(test, !applies("a\nb\n", "=3\n"));
    CHECK(test, !applies("a\nb\n", "=1\n"));
    CHECK(test, !applies("a\nb\n", "=x\n"));
    CHECK(test, !applies("a\nb\n", "*1\n"));
    CHECK(test, !applies("a\nb\n", "=2"));
    CHECK(test, !applies("a\nb\n", "=\n"));
    CHECK(test, !applies("a\nb\n", "=1234567890\n"));
}

static void t_a_dump_without_its_last_newline_is_refused(ctest_t *test) {
    core_buf_t delta;
    CHECK(test, core_buf_init(&delta, room, sizeof room));
    CHECK(test, !mocase_delta_make(text("a\n"), text("a"), &delta));
}

static bool found_in(core_str_t bundle, const char *name, mocase_block *found) {
    core_buf_t expanded;
    mocase_lookup lookup = {bundle, {"a\nb\n", 4}, &expanded};
    return core_buf_init(&expanded, again, sizeof again) && mocase_bundle_find(&lookup, text(name), found);
}

static void t_a_bundle_gives_back_each_case_block(ctest_t *test) {
    core_buf_t out;
    mocase_block first = {text("case one\n1 0 a\n"), text("a\nx\n")};
    mocase_block second = {text("case two\n1 1 b\n"), text("")};
    mocase_block found;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK(test, mocase_bundle_put(&out, text("one"), &first, text("a\nb\n")));
    CHECK(test, mocase_bundle_put(&out, text("two"), &second, text("a\nb\n")));
    CHECK(test, found_in(core_buf_str(&out), "one", &found));
    CHECK(test, core_str_eq(found.transcript, first.transcript));
    CHECK(test, core_str_eq(found.dump, first.dump));
    CHECK(test, found_in(core_buf_str(&out), "two", &found));
    CHECK_EQ_U64(test, found.dump.len, 0);
    CHECK(test, !found_in(core_buf_str(&out), "on", &found));
}

static void t_line_difference_names_the_first_differing_line(ctest_t *test) {
    const core_str_t empty = {NULL, 0};
    CHECK_EQ_U64(test, mocase_line_difference(text("a\nb\nc\n"), text("a\nb\nc\n")), 0);
    CHECK_EQ_U64(test, mocase_line_difference(text("a\nb\nc\n"), text("a\nx\nc\n")), 2);
    CHECK_EQ_U64(test, mocase_line_difference(text("a\nb\n"), text("a\nb\nc\n")), 3);
    CHECK_EQ_U64(test, mocase_line_difference(text(""), text("")), 0);
    CHECK(test, core_str_eq(mocase_line_of(text("a\nbb\nc\n"), 2), text("bb")));
    CHECK_EQ_U64(test, mocase_line_of(text("a\n"), 2).len, 0);
    CHECK_EQ_U64(test, mocase_line_of(empty, 1).len, 0);
    CHECK(test, mocase_line_of(empty, 1).ptr == NULL);
    CHECK_EQ_U64(test, mocase_line_difference(text("a\n"), empty), 1);
}

CTEST_SUITE("money_bundle",
            {"a_delta_gives_the_dump_back_from_its_base", t_a_delta_gives_the_dump_back_from_its_base},
            {"an_equal_dump_is_one_line_of_delta", t_an_equal_dump_is_one_line_of_delta},
            {"a_changed_line_is_one_skip_and_one_addition", t_a_changed_line_is_one_skip_and_one_addition},
            {"a_malformed_delta_is_refused", t_a_malformed_delta_is_refused},
            {"a_dump_without_its_last_newline_is_refused", t_a_dump_without_its_last_newline_is_refused},
            {"a_bundle_gives_back_each_case_block", t_a_bundle_gives_back_each_case_block},
            {"line_difference_names_the_first_differing_line", t_line_difference_names_the_first_differing_line})
