#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

static const char k_sun_header[] =
    "2026-12-06 Sun 18:00-22:00 | Quiet Sunday | series none | event 0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\n";

static const char k_fri_header[] =
    "2026-12-04 Fri 22:00-05:00 | Velvet Friday | series Velvet Nights (9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d) | event "
    "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n";

static char g_expected[4096];
static char g_arguments[512];

static const char *joined(const char *first, const char *second, const char *third) {
    strcpy(g_expected, first);
    strcat(g_expected, second);
    strcat(g_expected, third);
    return g_expected;
}

static const char *on_event(const char *tool, const char *event, const char *rest, bool *is_error) {
    strcpy(g_arguments, "{\"event_id\":\"");
    strcat(g_arguments, event);
    strcat(g_arguments, "\",");
    strcat(g_arguments, rest);
    return stfx_call(tool, g_arguments, is_error);
}

static const char *assign_fri(const char *rest, bool *is_error) {
    return on_event("assign_shift", STFX_FRI, rest, is_error);
}

static const char *assign_sun(const char *rest, bool *is_error) {
    return on_event("assign_shift", STFX_SUN, rest, is_error);
}

static bool fri_with_alex_on_barman_1_and_sam_on_host_1(void) {
    bool is_error = true;
    if (!stfx_scene()) return false;
    assign_fri("\"position\":\"barman\",\"person\":1}", &is_error);
    if (is_error) return false;
    assign_fri("\"position\":\"host\",\"person\":2}", &is_error);
    return !is_error;
}

static void t_the_same_call_on_the_only_shift_again_is_unchanged(ctest_t *t) {
    static const char k_door[] = "  door 1 | 18:00-22:00 | Alex Example (#1) | EUR 60.00 | added\n";
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    on_event("add_shift", STFX_SUN, "\"position\":\"door\"}", &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, assign_sun("\"position\":\"door\",\"person\":1}", &is_error),
                 joined("Assigned Alex Example (#1) to door 1.\n", k_sun_header, k_door));
    CHECK(t, !is_error);
    mark = stfx_log_len();
    is_error = true;
    CHECK_EQ_STR(t, assign_sun("\"position\":\"door\",\"person\":1}", &is_error),
                 joined("Unchanged: Alex Example (#1) is already on door 1.\n", k_sun_header, k_door));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_another_position_with_an_open_shift_is_refused_by_the_reactor(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, stfx_scene());
    assign_fri("\"position\":\"host\",\"person\":1}", &is_error);
    CHECK(t, !is_error);
    mark = stfx_log_len();
    CHECK_EQ_STR(t, assign_fri("\"position\":\"barman\",\"person\":1}", &is_error),
                 "Refused: Alex Example (#1) is already on host 1 of this event.\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark + 1u);
    CHECK_EQ_U64(t, stfx_log_type(mark), SHIFTS_REJECTED);
}

static void t_another_position_without_an_open_shift_is_refused_as_twice(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, fri_with_alex_on_barman_1_and_sam_on_host_1());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, assign_fri("\"position\":\"host\",\"person\":1}", &is_error),
                 "Refused: Alex Example (#1) is already on barman 1 of this event.\n");
    CHECK(t, is_error);
    is_error = false;
    CHECK_EQ_STR(t, assign_fri("\"position\":\"door\",\"person\":\"alex@example.com\"}", &is_error),
                 "Refused: Alex Example (#1) is already on barman 1 of this event.\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_another_person_without_an_open_shift_is_told_there_is_none(ctest_t *t) {
    bool is_error = false;
    size_t mark;
    CHECK(t, fri_with_alex_on_barman_1_and_sam_on_host_1());
    mark = stfx_log_len();
    CHECK_EQ_STR(t, assign_fri("\"position\":\"host\",\"person\":3}", &is_error),
                 "no open host shift on this event; give slot, or use add_shift\n");
    CHECK(t, is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_the_held_slot_wins_over_another_open_slot_of_that_position(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    assign_fri("\"position\":\"barman\",\"slot\":2,\"person\":1}", &is_error);
    CHECK(t, !is_error);
    mark = stfx_log_len();
    CHECK_EQ_STR(t, assign_fri("\"position\":\"barman\",\"person\":1}", &is_error),
                 joined("Unchanged: Alex Example (#1) is already on barman 2.\n", k_fri_header,
                        "  barman 1 | 21:00-06:00 | OPEN | EUR 70.00\n"
                        "  barman 2 | 21:00-06:00 | Alex Example (#1) | EUR 70.00\n"
                        "  host 1 | 21:30-05:00 | OPEN | EUR 65.00\n"
                        "  security 1 | 21:45-05:00 | OPEN | no pay\n"));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_the_first_open_slot_taken_again_does_not_book_the_second(ctest_t *t) {
    bool is_error = true;
    size_t mark;
    CHECK(t, stfx_scene());
    assign_fri("\"position\":\"barman\",\"person\":1}", &is_error);
    mark = stfx_log_len();
    CHECK(t, !strncmp(assign_fri("\"position\":\"barman\",\"person\":1}", &is_error),
                      "Unchanged: Alex Example (#1) is already on barman 1.\n", 52));
    CHECK(t, !is_error);
    CHECK(t, strstr(stfx_call("list_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"}", &is_error),
                    "  barman 2 | 21:00-06:00 | OPEN | EUR 70.00\n") != NULL);
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static void t_unassign_add_and_remove_repeated(ctest_t *t) {
    bool is_error = true;
    CHECK(t, stfx_scene());
    on_event("add_shift", STFX_SUN, "\"position\":\"door\",\"person\":1}", &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, on_event("add_shift", STFX_SUN, "\"position\":\"door\",\"person\":1}", &is_error),
                 "Refused: Alex Example (#1) is already on door 1 of this event.\n");
    CHECK(t, is_error);
    on_event("unassign_shift", STFX_SUN, "\"person\":1}", &is_error);
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, on_event("unassign_shift", STFX_SUN, "\"person\":1}", &is_error),
                 "Alex Example (#1) has no shift on this event\n");
    CHECK(t, is_error);
    CHECK(t, !strncmp(on_event("remove_shift", STFX_SUN, "\"position\":\"door\"}", &is_error), "Removed door 1.\n", 16));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, on_event("remove_shift", STFX_SUN, "\"position\":\"door\"}", &is_error),
                 "no open door shift on this event; give slot, or use add_shift\n");
    CHECK_EQ_STR(t, on_event("remove_shift", STFX_SUN, "\"position\":\"door\",\"slot\":1}", &is_error),
                 "Refused: this event has no door 1.\n");
    CHECK(t, is_error);
}

CTEST_SUITE("shifttool_repeat",
            {"the_same_call_on_the_only_shift_again_is_unchanged", t_the_same_call_on_the_only_shift_again_is_unchanged},
            {"another_position_with_an_open_shift_is_refused_by_the_reactor",
             t_another_position_with_an_open_shift_is_refused_by_the_reactor},
            {"another_position_without_an_open_shift_is_refused_as_twice",
             t_another_position_without_an_open_shift_is_refused_as_twice},
            {"another_person_without_an_open_shift_is_told_there_is_none",
             t_another_person_without_an_open_shift_is_told_there_is_none},
            {"the_held_slot_wins_over_another_open_slot_of_that_position",
             t_the_held_slot_wins_over_another_open_slot_of_that_position},
            {"the_first_open_slot_taken_again_does_not_book_the_second",
             t_the_first_open_slot_taken_again_does_not_book_the_second},
            {"unassign_add_and_remove_repeated", t_unassign_add_and_remove_repeated})
