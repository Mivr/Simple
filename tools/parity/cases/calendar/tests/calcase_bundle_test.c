#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/calcase_bundle.h"

static char room[4096];

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static core_buf_t bundle_of_two(void) {
    core_buf_t out;
    calcase_block first = {text("case one\n1 0 a\n"), text("people.counts people=1 rejected=0\n")};
    calcase_block second = {text("case two\n1 1 b\n"), text("")};
    core_buf_init(&out, room, sizeof room);
    calcase_bundle_put(&out, text("one"), &first);
    calcase_bundle_put(&out, text("two"), &second);
    return out;
}

static void t_a_bundle_gives_back_each_case_block(ctest_t *test) {
    core_buf_t out = bundle_of_two();
    calcase_block block;
    CHECK(test, calcase_bundle_find(core_buf_str(&out), text("one"), &block));
    CHECK(test, core_str_eq(block.transcript, text("case one\n1 0 a\n")));
    CHECK(test, core_str_eq(block.dump, text("people.counts people=1 rejected=0\n")));
    CHECK(test, calcase_bundle_find(core_buf_str(&out), text("two"), &block));
    CHECK(test, core_str_eq(block.transcript, text("case two\n1 1 b\n")));
    CHECK_EQ_U64(test, block.dump.len, 0);
}

static void t_an_unknown_case_is_not_found(ctest_t *test) {
    core_buf_t out = bundle_of_two();
    calcase_block block;
    CHECK(test, !calcase_bundle_find(core_buf_str(&out), text("on"), &block));
    CHECK(test, !calcase_bundle_find(core_buf_str(&out), text("three"), &block));
    CHECK(test, !calcase_bundle_find(text(""), text("one"), &block));
}

static void t_line_difference_names_the_first_differing_line(ctest_t *test) {
    CHECK_EQ_U64(test, calcase_line_difference(text("a\nb\nc\n"), text("a\nb\nc\n")), 0);
    CHECK_EQ_U64(test, calcase_line_difference(text("a\nb\nc\n"), text("a\nx\nc\n")), 2);
    CHECK_EQ_U64(test, calcase_line_difference(text("a\nb\n"), text("a\nb\nc\n")), 3);
    CHECK_EQ_U64(test, calcase_line_difference(text("a\nb\nc\n"), text("a\nb\n")), 3);
    CHECK_EQ_U64(test, calcase_line_difference(text(""), text("")), 0);
    CHECK_EQ_U64(test, calcase_line_difference(text("a\n"), text("a")), 2);
}

static void t_a_line_is_found_by_number(ctest_t *test) {
    CHECK(test, core_str_eq(calcase_line_of(text("a\nbb\nc\n"), 2), text("bb")));
    CHECK(test, core_str_eq(calcase_line_of(text("a\nbb\nc"), 3), text("c")));
    CHECK_EQ_U64(test, calcase_line_of(text("a\n"), 2).len, 0);
}

CTEST_SUITE("calcase_bundle",
            {"a_bundle_gives_back_each_case_block", t_a_bundle_gives_back_each_case_block},
            {"an_unknown_case_is_not_found", t_an_unknown_case_is_not_found},
            {"line_difference_names_the_first_differing_line", t_line_difference_names_the_first_differing_line},
            {"a_line_is_found_by_number", t_a_line_is_found_by_number})
