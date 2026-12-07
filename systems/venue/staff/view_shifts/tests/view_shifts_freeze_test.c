#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static const char k_fri_started[] =
    "1 event, 4 shifts, 3 open.\n"
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
    "  barman 1 | 21:00-06:00 | Alex Example (#1) | EUR 70.00\n"
    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
    "  security 1 | 21:45-05:00 | OPEN | no pay\n";

static staff_answered_shifts friday(void) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    answered.target = STAFF_TARGET_EVENT;
    vb_on_event(&answered, VB_FRI);
    return answered;
}

static bool started_friday(void) {
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, 0, VB_ALEX};
    return vb_scene() && vb_row(&row) && vb_frozen(VB_FRI, VB_VELVET, vb_local("2026-12-04", 22, 0), vb_local("2026-12-05", 5, 0)) &&
           vb_publish();
}

static void t_a_started_event_keeps_its_shifts_after_the_defaults_change(ctest_t *test) {
    static const shifts_line line[] = {{VB_DJ, 1, 0, 0}};
    staff_answered_shifts listed = friday();
    staff_answered_shifts set = vb_answered(STAFF_TOOL_SET_DEFAULT_SHIFTS, STAFF_OUTCOME_CHANGED);
    staff_answered_shifts second = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    second.target = STAFF_TARGET_NIGHT;
    second.from_night = second.to_night = vb_day("2026-12-11");
    vb_on_series(&set, VB_VELVET);
    CHECK(test, started_friday() && vb_defaults(VB_VELVET, line, 1, vb_local("2026-12-04", 22, 30)) && vb_publish());
    CHECK(test, vb_says(&listed, "", k_fri_started));
    CHECK(test, vb_says_at(&set, vb_local("2026-12-04", 22, 30),
                           "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                           "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 1 line, 1 shift | since 2026-12-01\n"
                           "  dj x1 | start +0 | end +0 | EUR 90.00\n"
                           "1 planned event of this series follows it.\n"));
    CHECK(test, vb_says(&listed, "", k_fri_started));
    CHECK(test, vb_contains(&second, "| event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n  dj 1 | 22:00-05:00 | OPEN | EUR 90.00\n"));
}

static void t_a_new_default_pay_reaches_planned_events_only(ctest_t *test) {
    staff_answered_shifts listed = friday();
    staff_answered_shifts second = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    second.target = STAFF_TARGET_NIGHT;
    second.from_night = second.to_night = vb_day("2026-12-11");
    CHECK(test, started_friday() && vb_position(VB_BARMAN, "barman", 7500) && vb_publish());
    CHECK(test, vb_says(&listed, "", k_fri_started));
    CHECK(test, vb_contains(&second, "  barman 1 | 21:00-06:00 | OPEN | EUR 75.00\n"));
}

static void t_a_started_event_gone_from_the_calendar_stays_listed(ctest_t *test) {
    staff_answered_shifts listed = friday();
    staff_answered_shifts night = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    night.target = STAFF_TARGET_NIGHT;
    night.from_night = night.to_night = vb_day("2026-12-04");
    CHECK(test, started_friday() && vb_drop_event(VB_FRI) && vb_publish());
    CHECK(test, vb_says(&listed, "",
                        "1 event, 4 shifts, 3 open.\n"
                        "2026-12-04 Fri 22:00-05:00 | (removed from the calendar) | series none | event "
                        "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                        "  barman 1 | 21:00-06:00 | Alex Example (#1) | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(test, vb_starts_with(&night, "2 events on 2026-12-04, 4 shifts, 3 open.\n"));
}

static void t_who_worked_is_still_filled_in_after_the_start(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_ASSIGN_SHIFT, STAFF_OUTCOME_CHANGED);
    vb_row_spec row = {VB_FRI, VB_HOST, 1, 0, VB_JO};
    vb_on_event(&answered, VB_FRI);
    vb_on_shift(&answered, VB_HOST, 1, VB_JO);
    CHECK(test, started_friday() && vb_row_timed(&row, -30, 0, SHIFTS_NO_PAY) && vb_publish());
    CHECK(test, vb_contains(&answered, "  host 1 | 21:30-05:00 | Jo Placeholder (#4) | EUR 65.00\n"));
}

static void t_a_cancelled_event_says_so_in_its_header(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    vb_event_spec cancelled = {VB_SUN, "2026-12-06", 18, 0, 240, "Quiet Sunday", NULL, VIEW_SHIFTS_CANCELLED};
    answered.target = STAFF_TARGET_EVENT;
    vb_on_event(&answered, VB_SUN);
    CHECK(test, vb_scene() && view_shifts_vb_event(&cancelled) && vb_publish());
    CHECK(test, vb_says(&answered, "",
                        "1 event, 0 shifts, 0 open.\n"
                        "2026-12-06 Sun 18:00-22:00 | Quiet Sunday (cancelled) | series none | event "
                        "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n"
                        "  no shifts\n"));
}

CTEST_SUITE("view_shifts_freeze",
            {"a_started_event_keeps_its_shifts_after_the_defaults_change",
             t_a_started_event_keeps_its_shifts_after_the_defaults_change},
            {"a_new_default_pay_reaches_planned_events_only", t_a_new_default_pay_reaches_planned_events_only},
            {"a_started_event_gone_from_the_calendar_stays_listed", t_a_started_event_gone_from_the_calendar_stays_listed},
            {"who_worked_is_still_filled_in_after_the_start", t_who_worked_is_still_filled_in_after_the_start},
            {"a_cancelled_event_says_so_in_its_header", t_a_cancelled_event_says_so_in_its_header})
