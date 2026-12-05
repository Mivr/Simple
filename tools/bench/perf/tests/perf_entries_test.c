#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/perf/perf.h"

enum { OUTPUT_BYTES = 65536 };

static perf_plan_room room;
static char output_room[OUTPUT_BYTES];

static bool has_line(core_str_t text, const char *line) {
    core_str_t wanted = core_str_from_cstr(line);
    for (size_t index = 0; index + wanted.len <= text.len; index++) {
        if (memcmp(text.ptr + index, wanted.ptr, wanted.len) == 0) {
            return true;
        }
    }
    return false;
}

static void t_prints_every_kind_with_its_fixed_part(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, output_room, sizeof output_room));
    CHECK(test, perf_entries_print(&room, &out));
    CHECK(test, has_line(core_buf_str(&out), "\nentry 1 0 "));
    CHECK(test, core_str_starts_with(core_buf_str(&out), core_str_from_cstr("state 1 0 ")));
    CHECK(test, has_line(core_buf_str(&out), " people.update\n"));
    CHECK(test, has_line(core_buf_str(&out), " http.received\n"));
}

static void t_prints_the_state_bytes_of_every_instance(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, output_room, sizeof output_room));
    CHECK(test, perf_entries_print(&room, &out));
    CHECK(test, has_line(core_buf_str(&out), "\nstate 4 "));
}

static void t_a_null_argument_is_refused(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, output_room, sizeof output_room));
    CHECK(test, !perf_entries_print(NULL, &out));
    CHECK(test, !perf_entries_print(&room, NULL));
}

static void t_a_short_output_is_refused(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, output_room, 64));
    CHECK(test, !perf_entries_print(&room, &out));
}

CTEST_SUITE("perf_entries",
            {"prints_every_kind_with_its_fixed_part", t_prints_every_kind_with_its_fixed_part},
            {"prints_the_state_bytes_of_every_instance", t_prints_the_state_bytes_of_every_instance},
            {"a_null_argument_is_refused", t_a_null_argument_is_refused},
            {"a_short_output_is_refused", t_a_short_output_is_refused})
