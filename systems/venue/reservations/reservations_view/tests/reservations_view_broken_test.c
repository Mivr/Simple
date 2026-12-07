#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static const view_bench_reply not_available = {.is_error = true, .text = "the reservations are not available\n"};
static const view_bench_reply not_recorded = {.is_error = true, .text = "the change could not be recorded\n"};

static view_bench_direct_run run;

static bool stored_is(const reservations_answered *answered, const view_bench_reply *reply) {
    return reserve_view_bench_stored_reply_is(answered, "", reply);
}

static bool direct_is(const reservations_answered *answered, uint32_t tail_bytes, const view_bench_reply *reply) {
    run.reads = 3;
    run.with_scratch = true;
    return reserve_view_bench_direct_is(answered, "", tail_bytes, &run) && view_bench_direct_reply(&run, reply);
}

static void t_a_request_that_cannot_be_submitted_is_not_recorded(ctest_t *test) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_CANCEL, RESERVATIONS_OUTCOME_READ, 1);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, stored_is(&answered, &not_recorded));
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

static void t_a_text_length_unlike_the_tail_is_not_available(ctest_t *test) {
    reservations_answered get = reserve_view_bench_answered(RESERVATIONS_TOOL_GET, RESERVATIONS_OUTCOME_READ, 1);
    reservations_answered update = view_bench_requested(RESERVATIONS_TOOL_UPDATE, 1, 1);
    reservations_answered bad = reserve_view_bench_answered(RESERVATIONS_TOOL_BOOK, RESERVATIONS_OUTCOME_BAD_ARGUMENTS, 0);
    CHECK(test, reserve_view_bench_seed_pair());
    get.text_bytes = 5;
    update.text_bytes = 5;
    bad.text_bytes = 5;
    CHECK(test, direct_is(&get, 0, &not_available));
    CHECK(test, direct_is(&update, 0, &not_recorded));
    CHECK(test, direct_is(&bad, 2, &not_recorded));
}

static void t_a_tool_above_the_last_is_not_recorded(ctest_t *test) {
    reservations_answered answered = view_bench_requested(RESERVATIONS_TOOL_COUNT, 1, 1);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, stored_is(&answered, &not_recorded));
}

static void t_an_outcome_the_tool_cannot_give_is_not_shown(ctest_t *test) {
    reservations_answered list = view_bench_requested(RESERVATIONS_TOOL_LIST, 1, 1);
    reservations_answered get = view_bench_refused(RESERVATIONS_TOOL_GET, 1, RESERVATIONS_REJECT_FULL);
    reservations_answered write = reserve_view_bench_answered(RESERVATIONS_TOOL_UPDATE, RESERVATIONS_OUTCOME_READ, 1);
    reservations_answered silent = view_bench_refused(RESERVATIONS_TOOL_UPDATE, 1, 0);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, stored_is(&list, &not_available));
    CHECK(test, stored_is(&get, &not_available));
    CHECK(test, stored_is(&write, &not_recorded));
    CHECK(test, stored_is(&silent, &not_recorded));
}

static void t_a_reservation_that_is_not_held_is_not_shown(ctest_t *test) {
    reservations_answered get = reserve_view_bench_answered(RESERVATIONS_TOOL_GET, RESERVATIONS_OUTCOME_READ, 90);
    reservations_answered requested = view_bench_requested(RESERVATIONS_TOOL_UPDATE, 90, 1);
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, stored_is(&get, &not_available));
    CHECK(test, stored_is(&requested, &not_recorded));
}

static void t_a_missing_selector_or_scratch_is_not_available(ctest_t *test) {
    reservations_answered list = view_bench_list_event(VB_WINTER, false, 0);
    CHECK(test, reserve_view_bench_seed_pair());
    run.with_scratch = true;
    for (uint32_t reads = 0; reads < 3; reads++) {
        run.reads = reads;
        CHECK(test, reserve_view_bench_direct_is(&list, "", 0, &run));
        CHECK(test, view_bench_direct_reply(&run, &not_available));
    }
    run.reads = 3;
    run.with_scratch = false;
    CHECK(test, reserve_view_bench_direct_is(&list, "", 0, &run));
    CHECK(test, view_bench_direct_reply(&run, &not_available));
}

static void t_a_list_target_of_none_is_not_available(ctest_t *test) {
    reservations_answered list = view_bench_list_event(VB_WINTER, false, 0);
    CHECK(test, reserve_view_bench_seed_pair());
    list.target = RESERVATIONS_TARGET_NONE;
    CHECK(test, stored_is(&list, &not_available));
}

static void t_stored_nights_and_offsets_at_the_limits_give_an_answer(ctest_t *test) {
    reservations_answered high = view_bench_list_night(INT32_MAX, 0);
    reservations_answered low = view_bench_list_night(INT32_MIN, 0);
    reservations_answered far = view_bench_list_night(20808, UINT32_MAX);
    bool is_error = false;
    CHECK(test, reserve_view_bench_seed_pair());
    CHECK(test, view_bench_deliver(&high, "", true) == EVTEST_OK);
    CHECK(test, view_bench_deliver(&low, "", true) == EVTEST_OK);
    CHECK(test, view_bench_deliver(&far, "", true) == EVTEST_OK);
    CHECK(test, reserve_view_bench_rendered(&(core_str_t){0}, &is_error));
    CHECK(test, is_error);
    CHECK(test, view_bench_starts("offset: expected an integer from 0 to 0\n"));
}

static void t_stored_times_at_the_limits_print_inside_the_calendar(ctest_t *test) {
    view_bench_row odd = view_bench_ana();
    CHECK(test, reserve_view_bench_standard());
    odd.status = RESERVATIONS_STATUS_CANCELLED;
    odd.cancelled_utc = INT64_MAX;
    odd.updated_utc = INT64_MIN;
    CHECK(test, view_bench_put(&odd));
    CHECK(test, view_bench_outside(1, INT64_MAX, RESERVATIONS_CHANGE_NOTES));
    CHECK(test, view_bench_get_of(1));
    CHECK(test, view_bench_has("updated: -\n"));
    CHECK(test, view_bench_has("cancelled: 2199-12-31 "));
    CHECK(test, view_bench_has("changed on the website: 2199-12-31 "));
}

CTEST_SUITE("reservations_view_broken",
            {"a_request_that_cannot_be_submitted_is_not_recorded", t_a_request_that_cannot_be_submitted_is_not_recorded},
            {"a_text_length_unlike_the_tail_is_not_available", t_a_text_length_unlike_the_tail_is_not_available},
            {"a_tool_above_the_last_is_not_recorded", t_a_tool_above_the_last_is_not_recorded},
            {"an_outcome_the_tool_cannot_give_is_not_shown", t_an_outcome_the_tool_cannot_give_is_not_shown},
            {"a_reservation_that_is_not_held_is_not_shown", t_a_reservation_that_is_not_held_is_not_shown},
            {"a_missing_selector_or_scratch_is_not_available", t_a_missing_selector_or_scratch_is_not_available},
            {"a_list_target_of_none_is_not_available", t_a_list_target_of_none_is_not_available},
            {"stored_nights_and_offsets_at_the_limits_give_an_answer",
             t_stored_nights_and_offsets_at_the_limits_give_an_answer},
            {"stored_times_at_the_limits_print_inside_the_calendar", t_stored_times_at_the_limits_print_inside_the_calendar})
