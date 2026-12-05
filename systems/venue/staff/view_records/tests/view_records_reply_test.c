#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

static void t_the_descriptor_declares_what_the_view_reads_and_emits(ctest_t *test) {
    CHECK_EQ_STR(test, view_records_module.name, "staff.view_records");
    CHECK_EQ_U64(test, view_records_module.handler_count, 1);
    CHECK_EQ_U64(test, view_records_module.handlers[0].kind, STAFF_ANSWERED_RECORDS);
    CHECK_EQ_U64(test, view_records_module.handlers[0].emit_count, 1);
    CHECK_EQ_U64(test, view_records_module.handlers[0].emits[0].kind, STAFF_CALL_REPLY);
    CHECK_EQ_U64(test, view_records_module.handlers[0].emits[0].most, 1);
    CHECK_EQ_U64(test, view_records_module.read_count, 4);
    CHECK_EQ_STR(test, view_records_module.reads[0].selector, "staff.contracts");
    CHECK_EQ_STR(test, view_records_module.reads[1].selector, "staff.roster");
    CHECK_EQ_STR(test, view_records_module.reads[2].selector, "venue.calendar");
    CHECK_EQ_STR(test, view_records_module.reads[3].selector, "venue.people");
    CHECK_EQ_U64(test, view_records_module.state_bytes, 0);
    CHECK_EQ_U64(test, view_records_module.scratch_bytes, sizeof(view_records_scratch));
}

static void t_every_answer_gets_one_reply_on_its_connection(ctest_t *test) {
    static const uint16_t tools[] = {STAFF_TOOL_LIST_CONTRACTS};
    CHECK(test, rb_scene());
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        staff_answered_records answered = rb_answered(tools[index], STAFF_OUTCOME_READ);
        core_str_t shown;
        bool is_error = true;
        CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(rb_get()), 1);
        CHECK(test, rb_rendered(&shown, &is_error) && !is_error && shown.len > 0u);
    }
}

static void t_the_same_answer_gives_the_same_reply_twice(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    static char first[RB_TEXT_MAX * 4];
    bool is_error = true;
    CHECK(test, rb_scene());
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    strncpy(first, rb_text(&is_error), sizeof first - 1u);
    CHECK(test, rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) == EVTEST_OK);
    CHECK_EQ_STR(test, rb_text(&is_error), first);
}

static void t_a_step_of_unknown_time_counts_as_the_epoch(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    CHECK(test, rb_scene());
    CHECK(test, rb_deliver_unknown_time(&answered) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("period_from;period_to;norm;worked;night;converted;difference;findings\n"));
}

static void t_a_time_of_the_wall_clock_far_in_the_future_is_read_within_range(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    CHECK(test, rb_scene());
    CHECK(test, rb_deliver(&answered, "", INT64_MAX / 1000000, true) == EVTEST_OK);
    CHECK(test, rb_last_ends_with("period_from;period_to;norm;worked;night;converted;difference;findings\n"));
}

CTEST_SUITE("view_records_reply",
            {"the_descriptor_declares_what_the_view_reads_and_emits", t_the_descriptor_declares_what_the_view_reads_and_emits},
            {"every_answer_gets_one_reply_on_its_connection", t_every_answer_gets_one_reply_on_its_connection},
            {"the_same_answer_gives_the_same_reply_twice", t_the_same_answer_gives_the_same_reply_twice},
            {"a_step_of_unknown_time_counts_as_the_epoch", t_a_step_of_unknown_time_counts_as_the_epoch},
            {"a_time_of_the_wall_clock_far_in_the_future_is_read_within_range",
             t_a_time_of_the_wall_clock_far_in_the_future_is_read_within_range})
