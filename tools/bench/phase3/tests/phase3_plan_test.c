#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new.h"

enum { PLAN_TEXT_BYTES = 65536, SHORT_BYTES = 64 };

static phase3_plan_room room;
static char text_room[PLAN_TEXT_BYTES];

static core_str_t printed(void) {
    core_buf_t out;
    if (!core_buf_init(&out, text_room, sizeof text_room) || !phase3_plan_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static bool has_line(core_str_t text, const char *line) {
    core_str_t wanted = core_str_from_cstr(line);
    size_t found = core_str_find(text, wanted);
    size_t end = found + wanted.len;
    return text.ptr != NULL && found < text.len && (end == text.len || text.ptr[end] == '\n');
}

static uint32_t lines_starting(core_str_t text, const char *word) {
    core_str_t rest = text;
    core_str_t line;
    uint32_t count = 0;
    while (rest.len > 0 && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        count += core_str_starts_with(line, core_str_from_cstr(word)) ? 1u : 0u;
    }
    return count;
}

static void t_the_plan_gives_the_pinned_step_bounds(ctest_t *test) {
    core_str_t text = printed();
    CHECK(test, has_line(text, "system 1 venue step_bytes 4194304 inbox_inputs 5 bound 2332792"));
    CHECK(test, has_line(text, "system 2 money step_bytes 4194304 inbox_inputs 5 bound 3882496"));
    CHECK(test, has_line(text, "system 3 outside step_bytes 1048576 inbox_inputs 4 bound 697016"));
    CHECK(test, has_line(text, "system 4 front step_bytes 2097152 inbox_inputs 4 bound 2048784"));
    CHECK_EQ_U64(test, lines_starting(text, "system "), CLUB_SYSTEMS);
}

static void t_the_marks_are_the_computed_ones(ctest_t *test) {
    phase3_marks marks = phase3_marks_of();
    CHECK(test, has_line(printed(), "marks floor 15810864 step 20013400 drain 56623104 push 76636504"));
    CHECK_EQ_U64(test, marks.push, marks.step + marks.drain);
}

static const char *const tick_lines[] = {"tick 1 calendar", "tick 1 people",   "tick 1 reservations", "tick 1 staff",
                                         "tick 1 feedback", "tick 2 money",    "tick 2 pos",          "tick 2 bank",
                                         "tick 2 invoices", "tick 2 books",    "tick 3 icash",        "tick 3 d1",
                                         "tick 3 viva",     "tick 3 sync",     "tick 4 mcp"};

static void t_the_fifteen_tick_bindings_are_named(ctest_t *test) {
    core_str_t text = printed();
    for (size_t index = 0; index < sizeof tick_lines / sizeof tick_lines[0]; index++) CHECK(test, has_line(text, tick_lines[index]));
    CHECK_EQ_U64(test, lines_starting(text, "tick "), 15);
}

static void t_every_kind_of_the_plan_has_a_name(ctest_t *test) {
    core_str_t text = printed();
    CHECK_EQ_U64(test, lines_starting(text, "kind "), CLUB_PLAN_KINDS);
    CHECK(test, has_line(text, "kind 4 4101 http.received"));
    CHECK(test, has_line(text, "kind 4 4104 http.send"));
    CHECK(test, has_line(text, "kind 1 61440 call.request_1"));
}

static void t_a_short_buffer_is_refused(ctest_t *test) {
    char small[SHORT_BYTES];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, small, sizeof small));
    CHECK(test, !phase3_plan_print(&room, &out));
}

CTEST_SUITE("phase3_plan",
            {"the_plan_gives_the_pinned_step_bounds", t_the_plan_gives_the_pinned_step_bounds},
            {"the_marks_are_the_computed_ones", t_the_marks_are_the_computed_ones},
            {"the_fifteen_tick_bindings_are_named", t_the_fifteen_tick_bindings_are_named},
            {"every_kind_of_the_plan_has_a_name", t_every_kind_of_the_plan_has_a_name},
            {"a_short_buffer_is_refused", t_a_short_buffer_is_refused})
