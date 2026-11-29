#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_fri_header[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n";

static char g_expected[4096];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    strcat(g_expected, third);
    return g_expected;
}

static const char *assign(const char *arguments, bool *is_error) {
    return stfx_call("assign_shift", arguments, is_error);
}

static const char *unassign(const char *arguments, bool *is_error) {
    return stfx_call("unassign_shift", arguments, is_error);
}

static void t_a_person_is_put_on_the_shift_named(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, assign("{\"date\":\"2026-12-04\",\"position\":\"barman\",\"slot\":2,\"person\":2}", &is_error),
                 "2 events on 2026-12-04; give event_id: 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 Velvet Friday; "
                 "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 Late Lounge\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t,
                 assign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"slot\":2,"
                        "\"person\":\"sam@example.com\"}",
                        &is_error),
                 joined("Assigned Sam Sample (#2) to barman 2.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 1u);
    CHECK_EQ_U64(t, stfx_log_type(mark), SHIFTS_ROW_SET);
}

static void t_an_overlap_with_another_event_is_allowed_and_reported(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    stfx_call("add_shift", "{\"event_id\":\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\",\"position\":\"door\",\"person\":2}",
              &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t,
                 assign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":2}",
                        &is_error),
                 joined("Assigned Sam Sample (#2) to host 1.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | Sam Sample (#2) | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"
                        "Overlap: Sam Sample (#2) is also on door 1 23:00-03:00 at Late Lounge on 2026-12-04 (event "
                        "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99).\n"));
    CHECK(t, !is_error);
}

static const char k_fri_barman[] = "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",";

static const char *on_fri(const char *rest, bool *is_error) {
    static char arguments[512];
    strcpy(arguments, k_fri_barman);
    strcat(arguments, rest);
    return assign(arguments, is_error);
}

static void t_without_slot_the_first_open_shift_is_taken(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    CHECK(t, !strncmp(on_fri("\"person\":1}", &is_error), "Assigned Alex Example (#1) to barman 1.\n", 40));
    CHECK(t, !strncmp(on_fri("\"person\":2}", &is_error), "Assigned Sam Sample (#2) to barman 2.\n", 38));
    CHECK_EQ_STR(t, on_fri("\"person\":3}", &is_error),
                 "no open barman shift on this event; give slot, or use add_shift\n");
    CHECK(t, is_error);
}

static void t_the_same_person_twice_on_one_event_is_refused(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, stfx_scene());
    on_fri("\"person\":1}", &is_error);
    mark = stfx_log_len();
    CHECK_EQ_STR(t,
                 assign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"host\",\"person\":1}",
                        &is_error),
                 "Refused: Alex Example (#1) is already on barman 1 of this event.\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 1u);
    CHECK_EQ_U64(t, stfx_log_type(mark), SHIFTS_REJECTED);
}

static void t_a_shift_held_by_another_is_refused(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_scene());
    on_fri("\"person\":1}", &is_error);
    CHECK_EQ_STR(t, on_fri("\"slot\":1,\"person\":2}", &is_error),
                 "Refused: barman 1 is taken by Alex Example (#1); unassign it first.\n");
    CHECK(t, is_error);
}

static void t_an_inactive_or_unknown_person_is_refused(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, on_fri("\"person\":5}", &is_error), "Refused: person #5 is unknown or not active.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, on_fri("\"person\":\"robin@example.com\"}", &is_error),
                 "person: no person with the email robin@example.com\n");
    CHECK_EQ_STR(t, on_fri("\"person\":99}", &is_error), "Refused: person #99 is unknown or not active.\n");
    CHECK_EQ_STR(t, on_fri("\"person\":\"nobody@example.com\"}", &is_error),
                 "person: no person with the email nobody@example.com\n");
    CHECK(t, is_error);
}

static void t_the_same_assignment_again_is_unchanged(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    on_fri("\"person\":1}", &is_error);
    mark = stfx_log_len();
    CHECK(t, !strncmp(on_fri("\"slot\":1,\"person\":1}", &is_error),
                      "Unchanged: Alex Example (#1) is already on barman 1.\n2026-12-04 Fri", 64));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_times_pay_and_note_change_this_shift_only(ctest_t *t) {
    static const uint16_t facts[] = {SHIFTS_ROW_SET, SHIFTS_NOTE_SET};
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    mark = stfx_log_len();
    CHECK_EQ_STR(t,
                 on_fri("\"person\":1,\"start_time\":\"20:30\",\"end_time\":\"06:30\",\"pay_cents\":8000,"
                        "\"note\":\"brings the guest list\"}",
                        &is_error),
                 joined("Assigned Alex Example (#1) to barman 1.\nNote set.\n", k_fri_header,
                        "  barman 1 | 20:30-06:30 | Alex Example (#1) | EUR 80.00 | note: brings the guest list\n"
                        "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 2u);
    CHECK_EQ_U64(t, stfx_log_type(mark), facts[0]);
    CHECK_EQ_U64(t, stfx_log_type(mark + 1u), facts[1]);
    CHECK(t, strstr(on_fri("\"slot\":2,\"person\":2,\"start_time\":\"04:00\",\"pay_cents\":null}", &is_error),
                    "  barman 2 | 04:00-06:00 | Sam Sample (#2) | no pay\n") != NULL);
    CHECK(t, strstr(on_fri("\"slot\":1,\"person\":1,\"note\":\"\"}", &is_error), "Unchanged: Alex Example (#1) is "
                                                                                    "already on barman 1.\nNote "
                                                                                    "cleared.\n") != NULL);
}

static void t_refusals_of_the_state_module_read_plainly(ctest_t *t) {
    bool is_error = false;
    CHECK(t, stfx_scene());
    CHECK_EQ_STR(t, on_fri("\"person\":1,\"start_time\":\"23:00\",\"end_time\":\"22:30\"}", &is_error),
                 "Refused: the shift must end after it starts and lie within a day of the event.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, on_fri("\"slot\":9,\"person\":1}", &is_error), "Refused: this event has no barman 9.\n");
    CHECK(t, on_fri("\"slot\":1,\"person\":1}", &is_error) != NULL && !is_error);
    CHECK(t, stfx_drop_event(STFX_FRI));
    CHECK_EQ_STR(t, on_fri("\"slot\":1,\"person\":2}", &is_error), "Refused: the event is not in the calendar.\n");
    CHECK(t, is_error);
}

static void t_unassign_by_person_or_by_shift(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    on_fri("\"person\":1}", &is_error);
    on_fri("\"person\":2}", &is_error);
    CHECK_EQ_STR(t, unassign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"person\":1}", &is_error),
                 joined("Unassigned Alex Example (#1) from barman 1.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | Sam Sample (#2) | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
    CHECK(t, !strncmp(unassign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"BARMAN\","
                               "\"slot\":2}",
                               &is_error),
                      "Unassigned Sam Sample (#2) from barman 2.\n", 41));
    CHECK(t, !strncmp(unassign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\","
                               "\"slot\":2}",
                               &is_error),
                      "Unchanged: barman 2 was already open.\n", 38));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, unassign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"person\":3}", &is_error),
                 "Kim Sample (#3) has no shift on this event\n");
    CHECK(t, is_error);
}

static void t_an_orphan_keeps_its_people_until_unassigned(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    on_fri("\"person\":1}", &is_error);
    CHECK(t, stfx_drop_event(STFX_FRI));
    CHECK_EQ_STR(t, stfx_call("list_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}", &is_error),
                 "1 event, 1 shift, 0 open.\n"
                 "(no date) | (removed from the calendar) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                 "  barman 1 | no times | Alex Example (#1) | EUR 70.00 | kept\n");
    CHECK_EQ_STR(t, unassign("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"person\":1}", &is_error),
                 "Unassigned Alex Example (#1) from barman 1.\n"
                 "(no date) | (removed from the calendar) | event 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"
                 "  no shifts\n");
    CHECK(t, !is_error);
}

CTEST_SUITE("shifttool_assign", {"a_person_is_put_on_the_shift_named", t_a_person_is_put_on_the_shift_named},
            {"an_overlap_with_another_event_is_allowed_and_reported",
             t_an_overlap_with_another_event_is_allowed_and_reported},
            {"without_slot_the_first_open_shift_is_taken", t_without_slot_the_first_open_shift_is_taken},
            {"the_same_person_twice_on_one_event_is_refused", t_the_same_person_twice_on_one_event_is_refused},
            {"a_shift_held_by_another_is_refused", t_a_shift_held_by_another_is_refused},
            {"an_inactive_or_unknown_person_is_refused", t_an_inactive_or_unknown_person_is_refused},
            {"the_same_assignment_again_is_unchanged", t_the_same_assignment_again_is_unchanged},
            {"times_pay_and_note_change_this_shift_only", t_times_pay_and_note_change_this_shift_only},
            {"refusals_of_the_state_module_read_plainly", t_refusals_of_the_state_module_read_plainly},
            {"unassign_by_person_or_by_shift", t_unassign_by_person_or_by_shift},
            {"an_orphan_keeps_its_people_until_unassigned", t_an_orphan_keeps_its_people_until_unassigned})
