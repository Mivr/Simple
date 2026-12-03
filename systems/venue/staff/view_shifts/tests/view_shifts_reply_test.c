#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

static void t_the_descriptor_declares_what_the_view_reads_and_emits(ctest_t *test) {
    CHECK_EQ_STR(test, view_shifts_module.name, "staff.view_shifts");
    CHECK_EQ_U64(test, view_shifts_module.handler_count, 1);
    CHECK_EQ_U64(test, view_shifts_module.handlers[0].kind, STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_U64(test, view_shifts_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, view_shifts_module.handlers[0].emits[0].kind, STAFF_CALL_REPLY);
    CHECK_EQ_U64(test, view_shifts_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, view_shifts_module.read_count, 3);
    CHECK_EQ_STR(test, view_shifts_module.reads[0].selector, "staff.roster");
    CHECK_EQ_STR(test, view_shifts_module.reads[1].selector, "venue.calendar");
    CHECK_EQ_STR(test, view_shifts_module.reads[2].selector, "venue.people");
    CHECK_EQ_U64(test, view_shifts_module.state_bytes, 0);
    CHECK_EQ_U64(test, view_shifts_module.scratch_bytes, sizeof(view_shifts_scratch));
}

static void t_every_answer_gets_one_reply_on_its_connection(ctest_t *test) {
    static const uint16_t tools[] = {STAFF_TOOL_LIST_SHIFTS, STAFF_TOOL_LIST_DEFAULT_SHIFTS, STAFF_TOOL_LIST_POSITIONS};
    CHECK(test, vb_scene());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        staff_answered_shifts answered = vb_answered(tools[index], STAFF_OUTCOME_READ);
        core_str_t shown;
        bool is_error = true;
        CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(vb_get()), 1);
        CHECK(test, vb_rendered(&shown, &is_error) && !is_error && shown.len > 0u);
    }
}

static void t_the_same_answer_gives_the_same_reply_twice(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    static char first[VB_TEXT_MAX * 4];
    bool is_error = true;
    CHECK(test, vb_scene());
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    strncpy(first, vb_text(&is_error), sizeof first - 1u);
    CHECK(test, vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_STR(test, vb_text(&is_error), first);
}

static void t_the_default_week_of_the_epoch_starts_the_night_before(ctest_t *test) {
    staff_answered_shifts answered = vb_answered(STAFF_TOOL_LIST_SHIFTS, STAFF_OUTCOME_READ);
    CHECK(test, vb_scene());
    CHECK(test, vb_says_at(&answered, 0, "0 events from 1970-01-01 to 1970-01-06, 0 shifts, 0 open.\n"));
}

CTEST_SUITE("view_shifts_reply",
            {"the_descriptor_declares_what_the_view_reads_and_emits", t_the_descriptor_declares_what_the_view_reads_and_emits},
            {"every_answer_gets_one_reply_on_its_connection", t_every_answer_gets_one_reply_on_its_connection},
            {"the_same_answer_gives_the_same_reply_twice", t_the_same_answer_gives_the_same_reply_twice},
            {"the_default_week_of_the_epoch_starts_the_night_before", t_the_default_week_of_the_epoch_starts_the_night_before})
