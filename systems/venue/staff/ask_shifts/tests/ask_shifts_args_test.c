#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

typedef struct case_t {
    uint16_t tool;
    const char *arguments;
    const char *text;
} case_t;

static void check_cases(ctest_t *test, const case_t *cases, size_t count) {
    CHECK(test, ask_shifts_bench_scene());
    for (size_t index = 0; index < count; index++) {
        bool held = bench_refused(cases[index].tool, cases[index].arguments, cases[index].text);
        CHECK(test, held);
        if (!held) CHECK_EQ_STR(test, cases[index].arguments, cases[index].text);
    }
}

static const case_t shape_cases[] = {
    {STAFF_TOOL_LIST_SHIFTS, "{\"from\":\"2026-12-01\"}",
     "unknown argument from; the arguments are event_id, date, from_date, to_date, person, offset\n"},
    {STAFF_TOOL_LIST_POSITIONS, "{\"x\":1}", "unknown argument x; the tool takes no arguments\n"},
    {STAFF_TOOL_MY_SHIFTS, "{\"person\":1}", "unknown argument person; the arguments are offset\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"start\":\"21:00\"}",
     "unknown argument start; the arguments are event_id, date, position, slot, person, start_time, end_time, "
     "pay_cents, note\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"who\":1}",
     "unknown argument who; the arguments are event_id, date, person, position, slot\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"end\":\"05:00\"}",
     "unknown argument end; the arguments are event_id, date, position, person, start_time, end_time, pay_cents, "
     "note\n"},
    {STAFF_TOOL_REMOVE_SHIFT, "{\"person\":1}",
     "unknown argument person; the arguments are event_id, date, position, slot\n"},
    {STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"series\":\"x\"}",
     "unknown argument series; the arguments are series_id, event_id, date, offset\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"series\":\"x\"}",
     "unknown argument series; the arguments are series_id, event_id, date, shifts\n"},
    {STAFF_TOOL_SET_POSITION, "{\"pay\":1}", "unknown argument pay; the arguments are id, name, pay_cents\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"a\\nb\":1}",
     "unknown argument a?b; the arguments are event_id, date, from_date, to_date, person, offset\n"},
};

static void t_the_shape_and_names_of_the_arguments_are_checked(ctest_t *test) {
    check_cases(test, shape_cases, sizeof shape_cases / sizeof shape_cases[0]);
}

static const case_t event_cases[] = {
    {STAFF_TOOL_LIST_SHIFTS, "{\"event_id\":\"6b0f3c1e\"}",
     "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"event_id\":7}", "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\n"},
    {STAFF_TOOL_ASSIGN_SHIFT,
     "{\"event_id\":\"00000000-0000-4000-8000-000000000009\",\"position\":\"barman\",\"person\":1}",
     "event_id: no such event in the calendar or in the shifts\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"date\":\"2026-13-01\"}", "date must be a date YYYY-MM-DD\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"x\",\"to_date\":\"2026-12-02\"}", "from_date must be a date YYYY-MM-DD\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-01\",\"to_date\":20261202}", "to_date must be a date YYYY-MM-DD\n"},
    {STAFF_TOOL_ADD_SHIFT,
     "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"date\":\"2026-12-04\",\"position\":\"dj\"}",
     "give event_id or date, not both\n"},
    {STAFF_TOOL_REMOVE_SHIFT, "{\"position\":\"dj\"}", "give event_id or date\n"},
    {STAFF_TOOL_REMOVE_SHIFT, "{\"date\":\"2026-12-02\",\"position\":\"dj\"}", "no event on 2026-12-02\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-04\",\"person\":1}",
     "2 events on 2026-12-04; give event_id: 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 Velvet Friday; "
     "3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 Late Lounge\n"},
};

static void t_event_arguments_name_what_is_wrong(ctest_t *test) {
    check_cases(test, event_cases, sizeof event_cases / sizeof event_cases[0]);
}

static const char forbidden[] =
    "use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person\n";

static const case_t range_cases[] = {
    {STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-01\"}", "from_date and to_date must be given together\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"to_date\":\"2026-12-01\",\"person\":1}",
     "from_date and to_date must be given together\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-05\",\"to_date\":\"2026-12-04\"}",
     "to_date must not be before from_date\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"from_date\":\"2026-12-01\",\"to_date\":\"2027-01-01\"}",
     "a range holds at most 31 nights\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"person\":1}", forbidden},
    {STAFF_TOOL_LIST_SHIFTS, "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"date\":\"2026-12-04\"}",
     forbidden},
    {STAFF_TOOL_LIST_SHIFTS, "{\"date\":\"2026-12-04\",\"from_date\":\"2026-12-01\",\"to_date\":\"2026-12-04\"}",
     forbidden},
    {STAFF_TOOL_LIST_SHIFTS, "{\"offset\":-1}", "offset must be an integer, 0 or more\n"},
    {STAFF_TOOL_MY_SHIFTS, "{\"offset\":\"1\"}", "offset must be an integer, 0 or more\n"},
    {STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"offset\":1.5}", "offset must be an integer, 0 or more\n"},
};

static void t_ranges_and_combinations_are_checked(ctest_t *test) {
    check_cases(test, range_cases, sizeof range_cases / sizeof range_cases[0]);
}

static const case_t shift_cases[] = {
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"person\":1}",
     "position must be a position name; list_positions shows them\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":3,\"person\":1}",
     "position must be a position name; list_positions shows them\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"chef\"}",
     "unknown position chef; list_positions shows them\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":0,\"person\":1}",
     "slot must be an integer from 1 to 255\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":256,\"person\":1}",
     "slot must be an integer from 1 to 255\n"},
    {STAFF_TOOL_REMOVE_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"slot\":\"1\"}",
     "slot must be an integer from 1 to 255\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\"}", "person must be a person id or an email\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":\"alex\"}",
     "person must be a person id or an email\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":0}",
     "person must be a person id or an email\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"person\":4294967296}", "person must be a person id or an email\n"},
    {STAFF_TOOL_LIST_SHIFTS, "{\"person\":\"nobody@example.com\"}",
     "person: no person with the email nobody@example.com\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"start_time\":\"24:00\"}",
     "start_time must be a local time HH:MM\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"end_time\":\"9:00\"}",
     "end_time must be a local time HH:MM\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"end_time\":\"12:60\"}",
     "end_time must be a local time HH:MM\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":-1}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":1000001}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"pay_cents\":70.5}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
    {STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"note\":\"line\\nbreak\"}",
     "note must be text of at most 52 bytes without control characters\n"},
    {STAFF_TOOL_ADD_SHIFT,
     "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"note\":\"12345678901234567890123456789012345678901234567890123\"}",
     "note must be text of at most 52 bytes without control characters\n"},
};

static void t_shift_arguments_name_what_is_wrong(ctest_t *test) {
    check_cases(test, shift_cases, sizeof shift_cases / sizeof shift_cases[0]);
}

static const case_t unassign_cases[] = {
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-06\"}", "give person, or position and slot\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"slot\":1}", "give person, or position and slot\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"person\":1,\"position\":\"dj\",\"slot\":1}",
     "give person, or position and slot\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\"}", "give slot with position\n"},
    {STAFF_TOOL_UNASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"person\":\"jo@example.com\"}",
     "Jo Placeholder (#4) has no shift on this event\n"},
    {STAFF_TOOL_ASSIGN_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\",\"person\":1}",
     "no open dj shift on this event; give slot, or use add_shift\n"},
    {STAFF_TOOL_REMOVE_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"dj\"}",
     "no open dj shift on this event; give slot, or use add_shift\n"},
};

static void t_unassign_and_default_slots_say_what_to_give(ctest_t *test) {
    check_cases(test, unassign_cases, sizeof unassign_cases / sizeof unassign_cases[0]);
}

static const case_t default_cases[] = {
    {STAFF_TOOL_LIST_DEFAULT_SHIFTS, "{\"series_id\":\"velvet\"}", "series_id must be a UUID\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"shifts\":[]}", "give series_id, event_id or date\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"date\":\"2026-12-04\",\"shifts\":[]}",
     "give only one of series_id, event_id and date\n"},
    {STAFF_TOOL_LIST_DEFAULT_SHIFTS,
     "{\"event_id\":\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\",\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"}",
     "give only one of series_id, event_id and date\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"date\":\"2026-12-06\",\"shifts\":[]}", "the event has no series\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"}",
     "shifts must be a list of at most 12 lines\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":{}}",
     "shifts must be a list of at most 12 lines\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},{\"position\":\"dj\"},"
     "{\"position\":\"dj\"}]}",
     "shifts must be a list of at most 12 lines\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[\"dj\"]}",
     "shifts[0] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\"},"
     "{\"position\":\"dj\",\"start\":0}]}",
     "shifts[1] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS, "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"count\":1}]}",
     "shifts[0] must be an object with position, count, start_offset_min and end_offset_min\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"chef\"}]}",
     "shifts[0].position: unknown position chef\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":0}]}",
     "shifts[0].count must be an integer from 1 to 12\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":13}]}",
     "shifts[0].count must be an integer from 1 to 12\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"start_offset_min\":1441}]}",
     "shifts[0].start_offset_min must be minutes from -1440 to 1440\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"end_offset_min\":-1441}]}",
     "shifts[0].end_offset_min must be minutes from -1440 to 1440\n"},
    {STAFF_TOOL_SET_DEFAULT_SHIFTS,
     "{\"series_id\":\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\",\"shifts\":[{\"position\":\"dj\",\"count\":7},"
     "{\"position\":\"door\",\"count\":6}]}",
     "shifts: at most 12 shifts in all\n"},
};

static const char bad_name[] =
    "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end\n";

static const case_t position_cases[] = {
    {STAFF_TOOL_SET_POSITION, "{}", "give name, or id\n"},
    {STAFF_TOOL_SET_POSITION, "{\"pay_cents\":100}", "give name, or id\n"},
    {STAFF_TOOL_SET_POSITION, "{\"id\":1}", "give name or pay_cents to change\n"},
    {STAFF_TOOL_SET_POSITION, "{\"id\":0,\"name\":\"x\"}", "id must be an integer from 1 to 32\n"},
    {STAFF_TOOL_SET_POSITION, "{\"id\":33,\"name\":\"x\"}", "id must be an integer from 1 to 32\n"},
    {STAFF_TOOL_SET_POSITION, "{\"id\":6,\"name\":\"x\"}", "id: no position with that id\n"},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\"\"}", bad_name},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\" barman\"}", bad_name},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\"bar|man\"}", bad_name},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\"1234567890123456789012345\"}", bad_name},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\"tab\\there\"}", bad_name},
    {STAFF_TOOL_SET_POSITION, "{\"name\":\"runner\",\"pay_cents\":\"5000\"}",
     "pay_cents must be an integer from 0 to 1000000, or null\n"},
};

static void t_default_set_arguments_name_what_is_wrong(ctest_t *test) {
    check_cases(test, default_cases, sizeof default_cases / sizeof default_cases[0]);
}

static void t_position_arguments_name_what_is_wrong(ctest_t *test) {
    check_cases(test, position_cases, sizeof position_cases / sizeof position_cases[0]);
}

static void t_an_unbound_context_has_no_staff_data(ctest_t *test) {
    static bench_book book;
    static const char failure[] = "the staff data is not available";
    bench_scene_state scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2,
                               .scratch_bytes = sizeof(ask_shifts_scratch)};
    for (uint16_t tool = 0; tool < ASK_SHIFTS_TOOLS; tool++) {
        call_request call = ask_shifts_bench_call(tool, 2);
        book.without_state = true;
        bench_direct(&scene, &call, &book);
        CHECK_EQ_U64(test, book.commits, 1);
        CHECK_EQ_U64(test, book.reserved_kind, STAFF_ANSWERED_SHIFTS);
        CHECK_EQ_U64(test, book.reserved_bytes, STAFF_ANSWERED_SHIFTS_BYTES + sizeof failure - 1u);
        CHECK(test, memcmp(book.bytes + STAFF_ANSWERED_SHIFTS_BYTES, failure, sizeof failure - 1u) == 0);
    }
}

CTEST_SUITE("ask_shifts_args",
            {"the_shape_and_names_of_the_arguments_are_checked", t_the_shape_and_names_of_the_arguments_are_checked},
            {"event_arguments_name_what_is_wrong", t_event_arguments_name_what_is_wrong},
            {"ranges_and_combinations_are_checked", t_ranges_and_combinations_are_checked},
            {"shift_arguments_name_what_is_wrong", t_shift_arguments_name_what_is_wrong},
            {"unassign_and_default_slots_say_what_to_give", t_unassign_and_default_slots_say_what_to_give},
            {"default_set_arguments_name_what_is_wrong", t_default_set_arguments_name_what_is_wrong},
            {"position_arguments_name_what_is_wrong", t_position_arguments_name_what_is_wrong},
            {"an_unbound_context_has_no_staff_data", t_an_unbound_context_has_no_staff_data})
