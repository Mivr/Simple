#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

typedef struct {
    const char *tool;
    const char *arguments;
    const char *text;
} case_t;

static void check_cases(ctest_t *t, const case_t *cases, size_t n) {
    size_t i, mark;
    bool is_error;
    CHECK(t, stfx_scene());
    stfx_set_caller(STFX_ALEX);
    mark = stfx_log_len();
    for (i = 0; i < n; i++) {
        is_error = false;
        CHECK_EQ_STR(t, stfx_call(cases[i].tool, cases[i].arguments, &is_error), cases[i].text);
        CHECK(t, is_error);
    }
    CHECK_EQ_U64(t, stfx_log_len(), mark);
}

static const case_t k_shape[] = {
    {"list_shifts", "[]", "arguments must be an object\n"},
    {"list_positions", "null", "arguments must be an object\n"},
    {"list_shifts", "{\"from\":\"2026-12-01\"}",
     "unknown argument from; the arguments are event_id, date, from_date, to_date, person, offset\n"},
    {"list_positions", "{\"x\":1}", "unknown argument x; the tool takes no arguments\n"},
    {"my_shifts", "{\"person\":1}", "unknown argument person; the arguments are offset\n"},
    {"assign_shift", "{\"start\":\"21:00\"}",
     "unknown argument start; the arguments are event_id, date, position, slot, person, start_time, end_time, "
     "pay_cents, note\n"},
    {"unassign_shift", "{\"who\":1}", "unknown argument who; the arguments are event_id, date, person, position, slot\n"},
    {"add_shift", "{\"end\":\"05:00\"}",
     "unknown argument end; the arguments are event_id, date, position, person, start_time, end_time, pay_cents, "
     "note\n"},
    {"remove_shift", "{\"person\":1}", "unknown argument person; the arguments are event_id, date, position, slot\n"},
    {"list_default_shifts", "{\"series\":\"x\"}",
     "unknown argument series; the arguments are series_id, event_id, date, offset\n"},
    {"set_default_shifts", "{\"series\":\"x\"}",
     "unknown argument series; the arguments are series_id, event_id, date, shifts\n"},
    {"set_position", "{\"pay\":1}", "unknown argument pay; the arguments are id, name, pay_cents\n"},
    {"list_shifts", "{\"a\\nb\":1}", "unknown argument a?b; the arguments are event_id, date, from_date, to_date, "
                                     "person, offset\n"},
};

static void t_the_shape_and_names_of_the_arguments_are_checked(ctest_t *t) {
    check_cases(t, k_shape, sizeof k_shape / sizeof k_shape[0]);
}

static const case_t k_events[] = {
    {"list_shifts", "{\"event_id\":\"6b0f3c1e\"}", "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"},
    {"list_shifts", "{\"event_id\":7}", "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"},
    {"assign_shift", "{\"event_id\":\"00000000-0000-4000-8000-000000000009\",\"position\":\"barman\",\"person\":1}",
     "event_id: no such event in the calendar or in the shifts\n"},
    {"list_shifts", "{\"date\":\"2026-13-01\"}", "date must be a date YYYY-MM-DD\n"},
    {"list_shifts", "{\"from_date\":\"x\",\"to_date\":\"2026-12-02\"}", "from_date must be a date YYYY-MM-DD\n"},
    {"list_shifts", "{\"from_date\":\"2026-12-01\",\"to_date\":20261202}", "to_date must be a date YYYY-MM-DD\n"},
    {"add_shift", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"date\":\"2026-12-04\",\"position\":\"dj\"}",
     "give event_id or date, not both\n"},
    {"remove_shift", "{\"position\":\"dj\"}", "give event_id or date\n"},
    {"remove_shift", "{\"date\":\"2026-12-02\",\"position\":\"dj\"}", "no event on 2026-12-02\n"},
    {"unassign_shift", "{\"date\":\"2026-12-04\",\"person\":1}",
     "2 events on 2026-12-04; give event_id: 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 Velvet Friday; "
     "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 Late Lounge\n"},
};

static void t_event_arguments_name_what_is_wrong(ctest_t *t) {
    check_cases(t, k_events, sizeof k_events / sizeof k_events[0]);
}

static const char k_forbidden[] =
    "use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person\n";

static const case_t k_ranges[] = {
    {"list_shifts", "{\"from_date\":\"2026-12-01\"}", "from_date and to_date must be given together\n"},
    {"list_shifts", "{\"to_date\":\"2026-12-01\",\"person\":1}", "from_date and to_date must be given together\n"},
    {"list_shifts", "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}", "to_date must not be before from_date\n"},
    {"list_shifts", "{\"from_date\":\"2026-12-01\",\"to_date\":\"2027-01-01\"}", "a range holds at most 31 nights\n"},
    {"list_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"person\":1}", k_forbidden},
    {"list_shifts", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"date\":\"2026-12-04\"}", k_forbidden},
    {"list_shifts", "{\"date\":\"2026-12-04\",\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-04\"}", k_forbidden},
    {"list_shifts", "{\"offset\":-1}", "offset must be an integer, 0 or more\n"},
    {"my_shifts", "{\"offset\":\"1\"}", "offset must be an integer, 0 or more\n"},
    {"list_default_shifts", "{\"offset\":1.5}", "offset must be an integer, 0 or more\n"},
};

static void t_ranges_and_combinations_are_checked(ctest_t *t) {
    check_cases(t, k_ranges, sizeof k_ranges / sizeof k_ranges[0]);
}

static const case_t k_shift_args[] = {
    {"assign_shift", "{\"date\":\"2026-12-06\",\"person\":1}",
     "position must be a position name; list_positions shows them\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":3,\"person\":1}",
     "position must be a position name; list_positions shows them\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"chef\"}", "unknown position chef; list_positions shows them\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":0,\"person\":1}",
     "slot must be an integer from 1 to 255\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":256,\"person\":1}",
     "slot must be an integer from 1 to 255\n"},
    {"remove_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":\"1\"}", "slot must be an integer from 1 to 255\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\"}", "person must be a person id or an email\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":\"alex\"}",
     "person must be a person id or an email\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":0}", "person must be a person id or an email\n"},
    {"list_shifts", "{\"person\":4294967296}", "person must be a person id or an email\n"},
    {"list_shifts", "{\"person\":\"nobody@example.com\"}", "person: no person with the email nobody@example.com\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"start_time\":\"24:00\"}",
     "start_time must be a local time HH:MM\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"end_time\":\"9:00\"}",
     "end_time must be a local time HH:MM\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"end_time\":\"12:60\"}",
     "end_time must be a local time HH:MM\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":-1}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":1000001}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":70.5}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {"add_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"note\":\"line\\nbreak\"}",
     "note must be text of at most 52 bytes without control characters\n"},
    {"add_shift",
     "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"note\":\"12345678901234567890123456789012345678901234567890123\"}",
     "note must be text of at most 52 bytes without control characters\n"},
};

static void t_shift_arguments_name_what_is_wrong(ctest_t *t) {
    check_cases(t, k_shift_args, sizeof k_shift_args / sizeof k_shift_args[0]);
}

static const case_t k_unassign[] = {
    {"unassign_shift", "{\"date\":\"2026-12-06\"}", "give person, or position and slot\n"},
    {"unassign_shift", "{\"date\":\"2026-12-06\",\"slot\":1}", "give person, or position and slot\n"},
    {"unassign_shift", "{\"date\":\"2026-12-06\",\"person\":1,\"position\":\"dj\",\"slot\":1}",
     "give person, or position and slot\n"},
    {"unassign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\"}", "give slot with position\n"},
    {"unassign_shift", "{\"date\":\"2026-12-06\",\"person\":\"jo@example.com\"}",
     "Jo Placeholder (#4) has no shift on this event\n"},
    {"assign_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":1}",
     "no open dj shift on this event; give slot, or use add_shift\n"},
    {"remove_shift", "{\"date\":\"2026-12-06\",\"position\":\"dj\"}",
     "no open dj shift on this event; give slot, or use add_shift\n"},
};

static void t_unassign_and_default_slots_say_what_to_give(ctest_t *t) {
    check_cases(t, k_unassign, sizeof k_unassign / sizeof k_unassign[0]);
}

static const case_t k_defaults[] = {
    {"list_default_shifts", "{\"series_id\":\"velvet\"}", "series_id must be a UUID\n"},
    {"set_default_shifts", "{\"shifts\":[]}", "give series_id, event_id or date\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"date\":\"2026-12-04\",\"shifts\":[]}",
     "give only one of series_id, event_id and date\n"},
    {"list_default_shifts",
     "{\"event_id\":\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\",\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"}",
     "give only one of series_id, event_id and date\n"},
    {"set_default_shifts", "{\"date\":\"2026-12-06\",\"shifts\":[]}", "the event has no series\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"}",
     "shifts must be a list of at most 12 lines\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":{}}",
     "shifts must be a list of at most 12 lines\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"}]}",
     "shifts must be a list of at most 12 lines\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[\"dj\"]}",
     "shifts[0] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\"},"
                           "{\"position\":\"dj\",\"start\":0}]}",
     "shifts[1] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"count\":1}]}",
     "shifts[0] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {"set_default_shifts", "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"chef\"}]}",
     "shifts[0].position: unknown position chef\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":0}]}",
     "shifts[0].count must be an integer from 1 to 12\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":13}]}",
     "shifts[0].count must be an integer from 1 to 12\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"start_offset_min\":1441}]}",
     "shifts[0].start_offset_min must be minutes from -1440 to 1440\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"end_offset_min\":-1441}]}",
     "shifts[0].end_offset_min must be minutes from -1440 to 1440\n"},
    {"set_default_shifts",
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":7},"
     "{\"position\":\"door\",\"count\":6}]}",
     "shifts: at most 12 shifts in all\n"},
};

static void t_default_set_arguments_name_what_is_wrong(ctest_t *t) {
    check_cases(t, k_defaults, sizeof k_defaults / sizeof k_defaults[0]);
}

static const case_t k_positions[] = {
    {"set_position", "{}", "give name, or id\n"},
    {"set_position", "{\"pay_cents\":100}", "give name, or id\n"},
    {"set_position", "{\"id\":1}", "give name or pay_cents to change\n"},
    {"set_position", "{\"id\":0,\"name\":\"x\"}", "id must be an integer from 1 to 32\n"},
    {"set_position", "{\"id\":33,\"name\":\"x\"}", "id must be an integer from 1 to 32\n"},
    {"set_position", "{\"id\":6,\"name\":\"x\"}", "id: no position with that id\n"},
    {"set_position", "{\"name\":\"\"}",
     "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n"},
    {"set_position", "{\"name\":\" barman\"}",
     "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n"},
    {"set_position", "{\"name\":\"bar|man\"}",
     "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n"},
    {"set_position", "{\"name\":\"1234567890123456789012345\"}",
     "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n"},
    {"set_position", "{\"name\":\"tab\\there\"}",
     "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n"},
    {"set_position", "{\"name\":\"runner\",\"pay_cents\":\"5000\"}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
};

static void t_position_arguments_name_what_is_wrong(ctest_t *t) {
    check_cases(t, k_positions, sizeof k_positions / sizeof k_positions[0]);
}

static void t_an_unbound_context_has_no_staff_data(ctest_t *t) {
    static shifttool_ctx_t unbound;
    bool is_error = false;
    size_t i;
    memset(&unbound, 0, sizeof unbound);
    for (i = 0; i < shifttool_toolset.n_tools; i++) {
        core_str_t name = shifttool_toolset.tools[i].name;
        char tool[32];
        memcpy(tool, name.ptr, name.len);
        tool[name.len] = 0;
        CHECK_EQ_STR(t, stfx_call_ctx(&unbound, tool, NULL, &is_error), "the staff data is not available\n");
        CHECK(t, is_error);
    }
}

CTEST_SUITE("shifttool_args",
            {"the_shape_and_names_of_the_arguments_are_checked", t_the_shape_and_names_of_the_arguments_are_checked},
            {"event_arguments_name_what_is_wrong", t_event_arguments_name_what_is_wrong},
            {"ranges_and_combinations_are_checked", t_ranges_and_combinations_are_checked},
            {"shift_arguments_name_what_is_wrong", t_shift_arguments_name_what_is_wrong},
            {"unassign_and_default_slots_say_what_to_give", t_unassign_and_default_slots_say_what_to_give},
            {"default_set_arguments_name_what_is_wrong", t_default_set_arguments_name_what_is_wrong},
            {"position_arguments_name_what_is_wrong", t_position_arguments_name_what_is_wrong},
            {"an_unbound_context_has_no_staff_data", t_an_unbound_context_has_no_staff_data})
