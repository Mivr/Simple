#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_velvet_block[] =
    "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 3 lines, 4 shifts | since 2026-12-01\n"
    "  barman x2 | start -60 | end +60 | EUR 70.00\n"
    "  host x1 | start -30 | end +0 | EUR 65.00\n"
    "  security x1 | start -15 | end +0 | no pay\n";

static const char k_quiet_block[] =
    "Quiet Sundays | series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f | 2 lines, 3 shifts | since 2026-12-01\n"
    "  barman x1 | start -60 | end +60 | EUR 70.00\n"
    "  security x2 | start -15 | end +0 | no pay\n";

static char expected[4096];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(expected, first);
    strcat(expected, second);
    strcat(expected, third);
    return expected;
}

static staff_answered_shifts set_of(uint8_t outcome, const char *series) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_SET_DEFAULT_SHIFTS, outcome);
    vb_on_series(&answered, series);
    return answered;
}

static bool quiet_set(void) {
    static const shifts_line lines[] = {{VB_BARMAN, 1, -60, 60}, {VB_SECURITY, 2, -15, 0}};
    return vb_defaults(VB_QUIET, lines, 2, vb_local("2026-12-01", 12, 0));
}

static void t_a_set_is_staged_then_committed_and_listed(ctest_t *test) {
    staff_answered_shifts set = set_of(STAFF_OUTCOME_CHANGED, VB_QUIET);
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_READ);
    CHECK(test, vb_scene() && quiet_set() && vb_publish());
    CHECK(test, vb_says(&set, "", joined("Set the default shifts of Quiet Sundays (series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f).\n",
                                          k_quiet_block, "0 planned events of this series follow it.\n")));
    CHECK(test, vb_says(&listed, "", joined("2 series with default shifts.\n", k_quiet_block, k_velvet_block)));
}

static void t_ten_lines_take_two_stages_and_one_commit(ctest_t *test) {
    static const shifts_line lines[] = {{1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 1, 0, 0},
                                        {1, 1, 0, 0}, {2, 1, 0, 0}, {3, 1, 0, 0}, {4, 1, 0, 0}, {5, 3, 0, -30}};
    staff_answered_shifts set = set_of(STAFF_OUTCOME_CHANGED, VB_VELVET);
    CHECK(test, vb_scene() && vb_defaults(VB_VELVET, lines, 10, vb_local("2026-12-01", 12, 0)) && vb_publish());
    CHECK(test, vb_says(&set, "",
                        "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                        "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 10 lines, 12 shifts | since 2026-12-01\n"
                        "  barman x1 | start +0 | end +0 | EUR 70.00\n"
                        "  host x1 | start +0 | end +0 | EUR 65.00\n"
                        "  security x1 | start +0 | end +0 | no pay\n"
                        "  door x1 | start +0 | end +0 | EUR 60.00\n"
                        "  dj x1 | start +0 | end +0 | EUR 90.00\n"
                        "  barman x1 | start +0 | end +0 | EUR 70.00\n"
                        "  host x1 | start +0 | end +0 | EUR 65.00\n"
                        "  security x1 | start +0 | end +0 | no pay\n"
                        "  door x1 | start +0 | end +0 | EUR 60.00\n"
                        "  dj x3 | start +0 | end -30 | EUR 90.00\n"
                        "2 planned events of this series follow it.\n"));
}

static void t_the_same_set_again_is_unchanged_and_writes_nothing(ctest_t *test) {
    staff_answered_shifts set = set_of(STAFF_OUTCOME_UNCHANGED, VB_VELVET);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&set, "", joined("Unchanged: the default shifts of Velvet Nights (series "
                                          "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) are already these.\n",
                                          k_velvet_block, "2 planned events of this series follow it.\n")));
}

static void t_an_empty_list_clears_and_clearing_again_is_unchanged(ctest_t *test) {
    staff_answered_shifts cleared = set_of(STAFF_OUTCOME_CHANGED, VB_VELVET);
    staff_answered_shifts again = set_of(STAFF_OUTCOME_UNCHANGED, VB_VELVET);
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    listed.target = STAFF_TARGET_EVENT;
    vb_on_event(&listed, VB_FRI);
    CHECK(test, vb_scene() && vb_defaults(VB_VELVET, NULL, 0, vb_local("2026-12-01", 12, 0)) && vb_publish());
    CHECK(test, vb_says(&cleared, "", "Cleared the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                                      "2 planned events of this series follow it.\n"));
    CHECK(test, vb_says(&again, "", "Unchanged: Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) has no default shifts.\n"
                                     "2 planned events of this series follow it.\n"));
    CHECK(test, vb_says(&listed, "", "1 event, 0 shifts, 0 open.\n"
                                      "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights "
                                      "(9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                                      "  no shifts\n"));
}

static void t_a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed(ctest_t *test) {
    static const shifts_line smaller[] = {{VB_BARMAN, 1, -60, 60}, {VB_SECURITY, 2, -15, 0}};
    staff_answered_shifts set = set_of(STAFF_OUTCOME_CHANGED, VB_VELVET);
    staff_answered_shifts listed = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    vb_row_spec row = {VB_FRI2, VB_BARMAN, 2, 0, VB_SAM};
    listed.target = STAFF_TARGET_NIGHT;
    listed.from_night = listed.to_night = vb_day("2026-12-11");
    CHECK(test, vb_scene() && vb_row_timed(&row, -60, 60, SHIFTS_NO_PAY) && vb_defaults(VB_VELVET, smaller, 2, vb_local("2026-12-01", 12, 0)));
    CHECK(test, vb_publish());
    CHECK(test, vb_says(&set, "",
                        "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                        "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 2 lines, 3 shifts | since 2026-12-01\n"
                        "  barman x1 | start -60 | end +60 | EUR 70.00\n"
                        "  security x2 | start -15 | end +0 | no pay\n"
                        "2 planned events of this series follow it.\n"
                        "Kept outside the set:\n"
                        "  2026-12-11 | Velvet Friday | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10 | barman 2 | Sam Sample (#2)\n"));
    CHECK(test, vb_says(&listed, "",
                        "1 event on 2026-12-11, 4 shifts, 3 open.\n"
                        "2026-12-11 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights "
                        "(9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n"
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00 | kept\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"
                        "  security 2 | 21:45-05:00 | OPEN | no pay\n"));
}

static void t_defaults_are_listed_by_series_event_or_date(ctest_t *test) {
    staff_answered_shifts velvet = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts quiet = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_READ);
    staff_answered_shifts none = vb_answered(STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_OUTCOME_BAD_ARGUMENTS);
    velvet.target = quiet.target = STAFF_TARGET_EVENT;
    vb_on_series(&velvet, VB_VELVET);
    vb_on_series(&quiet, VB_QUIET);
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&velvet, "", joined("1 series with default shifts.\n", k_velvet_block, "")));
    CHECK(test, vb_says(&quiet, "", "0 series with default shifts: Quiet Sundays (series 1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f) has none.\n"));
    CHECK(test, vb_says_error(&none, "the event has no series", "the event has no series\n"));
}

static void t_a_series_the_calendar_does_not_know_is_refused(ctest_t *test) {
    staff_answered_shifts answered = set_of(STAFF_OUTCOME_REFUSED, "00000000-0000-4000-8000-000000000001");
    answered.reason = STAFF_SHIFT_REASON_NO_SERIES;
    CHECK(test, vb_scene());
    CHECK(test, vb_says(&answered, "", "Refused: the series is not in the calendar.\n"));
}

static void t_a_draft_event_of_the_series_does_not_follow_the_set(ctest_t *test) {
    staff_answered_shifts set = set_of(STAFF_OUTCOME_UNCHANGED, VB_VELVET);
    CHECK(test, vb_scene());
    vb_calendar()->events[3].core.brand = 0;
    CHECK(test, vb_publish());
    CHECK(test, vb_contains(&set, "\n1 planned event of this series follows it.\n"));
}

static void t_an_event_after_the_year_does_not_follow_the_set(ctest_t *test) {
    staff_answered_shifts set = set_of(STAFF_OUTCOME_UNCHANGED, VB_VELVET);
    vb_event_spec late = {VB_SUN, "2028-01-06", 18, 0, 240, "Far Sunday", VB_VELVET, 0};
    CHECK(test, vb_scene() && view_shifts_vb_event(&late) && vb_publish());
    CHECK(test, vb_contains(&set, "\n2 planned events of this series follow it.\n"));
}

static void t_a_series_without_a_name_is_shown_as_no_name(ctest_t *test) {
    staff_answered_shifts set = set_of(STAFF_OUTCOME_CHANGED, "00000000-0000-4000-8000-000000000001");
    static const shifts_line lines[] = {{VB_DJ, 1, 0, 0}};
    CHECK(test, vb_scene() && vb_defaults("00000000-0000-4000-8000-000000000001", lines, 1, vb_local("2026-12-01", 12, 0)));
    CHECK(test, vb_publish());
    CHECK(test, vb_starts_with(&set, "Set the default shifts of (no name) (series 00000000-0000-4000-8000-000000000001).\n(no name) | series "));
}

CTEST_SUITE("view_shifts_defaults",
            {"a_set_is_staged_then_committed_and_listed", t_a_set_is_staged_then_committed_and_listed},
            {"ten_lines_take_two_stages_and_one_commit", t_ten_lines_take_two_stages_and_one_commit},
            {"the_same_set_again_is_unchanged_and_writes_nothing", t_the_same_set_again_is_unchanged_and_writes_nothing},
            {"an_empty_list_clears_and_clearing_again_is_unchanged", t_an_empty_list_clears_and_clearing_again_is_unchanged},
            {"a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed",
             t_a_person_on_a_shift_that_leaves_the_set_is_kept_and_listed},
            {"defaults_are_listed_by_series_event_or_date", t_defaults_are_listed_by_series_event_or_date},
            {"a_series_the_calendar_does_not_know_is_refused", t_a_series_the_calendar_does_not_know_is_refused},
            {"a_draft_event_of_the_series_does_not_follow_the_set", t_a_draft_event_of_the_series_does_not_follow_the_set},
            {"an_event_after_the_year_does_not_follow_the_set", t_an_event_after_the_year_does_not_follow_the_set},
            {"a_series_without_a_name_is_shown_as_no_name", t_a_series_without_a_name_is_shown_as_no_name})
