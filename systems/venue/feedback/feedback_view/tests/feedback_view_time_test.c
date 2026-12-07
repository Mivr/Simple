#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { START = VB_NOW - 3 * VB_DAY };

static bool seeded(void) {
    view_bench_move planned = {.person = VB_TEO, .request = 1, .status = FEEDBACK_STATUS_PLANNED, .when = START + VB_HOUR};
    return view_bench_standard() && view_bench_feature(VB_MIRA, START, "Export sales by weekday") == 1 &&
           view_bench_move_to(&planned);
}

static bool lists(void) {
    feedback_answered list = view_bench_list(FEEDBACK_WORD_ANY, 0, 0);
    return view_bench_show(&list);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_now(START - VB_DAY);
    CHECK(test, lists());
    CHECK(test, feedback_view_bench_has("R-1 feature planned since 2026-11-26 (was idea) NEW MOVED: Export sales by weekday"));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_time_unknown();
    CHECK(test, lists());
    CHECK(test, feedback_view_bench_has("R-1 feature planned since 2026-11-26 (was idea): Export sales by weekday"));
    CHECK(test, !feedback_view_bench_has("NEW") && !feedback_view_bench_has("MOVED"));
}

static void t_a_step_a_week_later_clears_the_marks(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_now(START + VB_WEEK + VB_HOUR);
    CHECK(test, lists());
    CHECK(test, feedback_view_bench_has("MOVED") && !feedback_view_bench_has("NEW"));
    view_bench_now(START + VB_WEEK + VB_HOUR + 1);
    CHECK(test, lists());
    CHECK(test, !feedback_view_bench_has("MOVED") && !feedback_view_bench_has("NEW"));
}

static void t_the_extreme_step_times_keep_every_mark_decided(ctest_t *test) {
    CHECK(test, seeded());
    view_bench_now(INT64_MAX / 1000000);
    CHECK(test, lists());
    CHECK(test, !feedback_view_bench_has("NEW") && !feedback_view_bench_has("MOVED"));
    view_bench_now(INT64_MIN / 1000000 + 1);
    CHECK(test, lists());
    CHECK(test, feedback_view_bench_has("NEW MOVED"));
}

CTEST_SUITE("feedback_view_time",
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it", t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"a_step_a_week_later_clears_the_marks", t_a_step_a_week_later_clears_the_marks},
            {"the_extreme_step_times_keep_every_mark_decided", t_the_extreme_step_times_keep_every_mark_decided})
