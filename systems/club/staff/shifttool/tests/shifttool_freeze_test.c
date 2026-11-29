#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_fri_started[] =
    "1 event, 4 shifts, 3 open.\n"
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
    "  barman 1 | 21:00-06:00 | Alex Example (#1) | EUR 70.00\n"
    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
    "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
    "  security 1 | 21:45-05:00 | OPEN | no pay\n";

static const char k_fri[] = "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}";

static bool started_friday(void) {
    bool is_error = true;
    if (!stfx_scene()) return false;
    stfx_call("assign_shift", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"person\":1}",
              &is_error);
    stfx_set_now(stfx_local("2026-12-04", 22, 30));
    return !is_error && stfx_tick(stfx_now()) == 1 && stfx_log_type(stfx_log_len() - 1u) == SHIFTS_EVENT_FROZEN;
}

static void t_a_started_event_keeps_its_shifts_after_the_defaults_change(ctest_t *t) {
    bool is_error = true;
    CHECK(t, started_friday());
    CHECK_EQ_STR(t, stfx_call("list_shifts", k_fri, &is_error), k_fri_started);
    CHECK_EQ_STR(t,
                 stfx_call("set_default_shifts",
                           "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\"}]}",
                           &is_error),
                 "Set the default shifts of Velvet Nights (series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d).\n"
                 "Velvet Nights | series 9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d | 1 line, 1 shift | since 2026-12-01\n"
                 "  dj x1 | start +0 | end +0 | EUR 90.00\n"
                 "1 planned event of this series follows it.\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, stfx_call("list_shifts", k_fri, &is_error), k_fri_started);
    CHECK(t, strstr(stfx_call("list_shifts", "{\"date\":\"2026-12-11\"}", &is_error),
                    "| event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\n  dj 1 | 22:00-05:00 | OPEN | EUR 90.00\n") != NULL);
    CHECK_EQ_U64(t, stfx_tick(stfx_now()), 0);
}

static void t_a_new_default_pay_reaches_planned_events_only(ctest_t *t) {
    bool is_error = true;
    CHECK(t, started_friday());
    stfx_call("set_position", "{\"name\":\"barman\",\"pay_cents\":7500}", &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, stfx_call("list_shifts", k_fri, &is_error), k_fri_started);
    CHECK(t, strstr(stfx_call("list_shifts", "{\"date\":\"2026-12-11\"}", &is_error),
                    "  barman 1 | 21:00-06:00 | OPEN | EUR 75.00\n") != NULL);
}

static void t_a_started_event_gone_from_the_calendar_stays_listed(ctest_t *t) {
    bool is_error = true;
    CHECK(t, started_friday());
    CHECK(t, stfx_drop_event(STFX_FRI));
    CHECK_EQ_STR(t, stfx_call("list_shifts", k_fri, &is_error),
                 "1 event, 4 shifts, 3 open.\n"
                 "2026-12-04 Fri 22:00-05:00 | (removed from the calendar) | series none | event "
                 "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                 "  barman 1 | 21:00-06:00 | Alex Example (#1) | EUR 70.00\n"
                 "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                 "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                 "  security 1 | 21:45-05:00 | OPEN | no pay\n");
    CHECK(t, strstr(stfx_call("list_shifts", "{\"date\":\"2026-12-04\"}", &is_error),
                    "2 events on 2026-12-04, 4 shifts, 3 open.\n") != NULL);
}

static void t_who_worked_is_still_filled_in_after_the_start(ctest_t *t) {
    bool is_error = true;
    CHECK(t, started_friday());
    CHECK(t, strstr(stfx_call("assign_shift",
                              "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":4}",
                              &is_error),
                    "  host 1 | 21:30-05:00 | Jo Placeholder (#4) | EUR 65.00\n") != NULL);
    CHECK(t, !is_error);
}

static void t_a_cancelled_event_says_so_in_its_header(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, stfx_cancel(STFX_SUN, "2026-12-06", 18, 0, 240));
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"event_id\":\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\"}", &is_error),
                 "1 event, 0 shifts, 0 open.\n"
                 "2026-12-06 Sun 18:00-22:00 | Quiet Sunday (cancelled) | series none | event "
                 "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n"
                 "  no shifts\n");
}

CTEST_SUITE("shifttool_freeze",
            {"a_started_event_keeps_its_shifts_after_the_defaults_change",
             t_a_started_event_keeps_its_shifts_after_the_defaults_change},
            {"a_new_default_pay_reaches_planned_events_only", t_a_new_default_pay_reaches_planned_events_only},
            {"a_started_event_gone_from_the_calendar_stays_listed",
             t_a_started_event_gone_from_the_calendar_stays_listed},
            {"who_worked_is_still_filled_in_after_the_start", t_who_worked_is_still_filled_in_after_the_start},
            {"a_cancelled_event_says_so_in_its_header", t_a_cancelled_event_says_so_in_its_header})
