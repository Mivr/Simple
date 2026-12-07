#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

enum { INPUTS = 10 };

static bool open_with_state(void) {
    calendar_put_event core = bench_core(1, 1000, 2000, 1);
    return cal_bench_open() && bench_seed_brand(1) && bench_seed_event(&core) && bench_seed_series(1, "Invented Series");
}

static void t_the_module_handles_the_ten_inputs_and_reads_the_calendar(ctest_t *test) {
    CHECK_EQ_U64(test, cal_module.handler_count, INPUTS);
    CHECK_EQ_U64(test, cal_module.read_count, 1);
    CHECK_EQ_U64(test, cal_module.state_bytes, 0);
    CHECK_EQ_U64(test, cal_module.selector_count, 0);
    CHECK_EQ_STR(test, cal_module.name, "calendar.cal");
    CHECK_EQ_STR(test, cal_module.reads[0].selector, "venue.calendar");
}

static bool answered_by_one(evtest_rc result, uint16_t kind) {
    return result == EVTEST_OK && cal_bench_only_kind(kind);
}

static void t_every_input_that_changes_something_emits_its_fact_in_the_step(ctest_t *test) {
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    CHECK(test, open_with_state());
    CHECK(test, answered_by_one(bench_put_event(&core), CALENDAR_EVENT_SET));
    CHECK(test, answered_by_one(bench_put_text(CALENDAR_PUT_NAME, 2, "Invented Night"), CALENDAR_EVENT_NAMED));
    CHECK(test, answered_by_one(bench_put_text(CALENDAR_PUT_SLUG, 2, "invented-night"), CALENDAR_EVENT_SLUGGED));
    CHECK(test, answered_by_one(bench_put_brand(2, "Second", "https://events.example/b/"), CALENDAR_BRAND_SET));
    CHECK(test, answered_by_one(bench_put_event_series(2, 1), CALENDAR_EVENT_SERIES_SET));
    CHECK(test, answered_by_one(bench_put_series(2, "Invented Weekly"), CALENDAR_SERIES_SET));
}

static void t_every_removing_input_emits_its_removal_in_the_step(ctest_t *test) {
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    CHECK(test, open_with_state());
    CHECK(test, bench_seed_event(&core) && bench_seed_series(2, "Invented Weekly"));
    CHECK(test, answered_by_one(bench_drop_series(2), CALENDAR_SERIES_REMOVED));
    CHECK(test, answered_by_one(cal_bench_drop_event(2), CALENDAR_EVENT_REMOVED));
    CHECK(test, answered_by_one(bench_event_gap(0, 0, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST), CALENDAR_EVENT_REMOVED));
    CHECK(test, answered_by_one(bench_series_gap(0, 0, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST), CALENDAR_SERIES_REMOVED));
}

static void t_every_refusable_input_is_refused_in_its_step(ctest_t *test) {
    calendar_put_event bad = bench_core(2, 9, 1, 1);
    calendar_drop_event_gap gap = {.bounds = 4};
    uint8_t zero[16] = {0};
    CHECK(test, open_with_state());
    CHECK(test, answered_by_one(bench_put_event(&bad), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_put_text(CALENDAR_PUT_NAME, 2, "\xff"), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_put_text(CALENDAR_PUT_SLUG, 2, "\xff"), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_put_brand(0, "x", "y"), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_put_series(0, "x"), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_send_fixed(CALENDAR_DROP_EVENT_GAP, &gap, sizeof gap), CALENDAR_REJECTED));
    CHECK(test, answered_by_one(bench_send_fixed(CALENDAR_DROP_SERIES_GAP, &gap, sizeof gap), CALENDAR_REJECTED));
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 7);
    CHECK_EQ_MEM(test, cal_bench_rejected(0).subject, 16, zero, 16);
}

static void t_a_refused_step_leaves_the_calendar_as_it_was(ctest_t *test) {
    static venue_calendar_calendar before;
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    CHECK(test, open_with_state());
    memcpy(&before, bench_calendar(), sizeof before);
    cal_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_outputs(), 1);
    CHECK_EQ_MEM(test, bench_calendar(), sizeof before, &before, sizeof before);
    cal_bench_refusing(false);
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK(test, bench_entry(2) != NULL);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    static venue_calendar_calendar before;
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    CHECK(test, open_with_state());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_text(CALENDAR_PUT_NAME, 2, "Invented Night"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_series_gap(0, 0, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST), EVTEST_OK);
    memcpy(&before, bench_calendar(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(cal_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_calendar(), sizeof before, &before, sizeof before);
}

static void t_a_step_of_unknown_time_is_handled_as_any_other(ctest_t *test) {
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    CHECK(test, open_with_state());
    cal_bench_set_time(INT64_MIN);
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, cal_bench_time(0), INT64_MIN);
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    calendar_put_event core = bench_core(2, 1000, 2000, 1);
    calendar_put_event again = bench_core(2, 1000, 2500, 1);
    CHECK(test, open_with_state());
    cal_bench_set_time(5000000);
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    cal_bench_set_time(1000000);
    CHECK_EQ_I64(test, bench_put_event(&again), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, bench_entry(2)->core.end_utc, 2500);
}

static void t_a_call_without_the_calendar_state_emits_nothing(ctest_t *test) {
    static const unsigned char zeros[DIRECT_RECORD_BYTES] = {0};
    const direct_sink *sink;
    CHECK(test, open_with_state());
    for (uint32_t index = 0; index < cal_module.handler_count; index++) {
        direct_call call = {.kind = cal_module.handlers[index].kind, .payload = zeros,
                            .payload_bytes = cal_module.handlers[index].least};
        sink = cal_direct_run(&call);
        CHECK_EQ_U64(test, sink->reserves, 0);
    }
}

CTEST_SUITE("cal_open",
    {"the_module_handles_the_ten_inputs_and_reads_the_calendar",
     t_the_module_handles_the_ten_inputs_and_reads_the_calendar},
    {"every_input_that_changes_something_emits_its_fact_in_the_step",
     t_every_input_that_changes_something_emits_its_fact_in_the_step},
    {"every_removing_input_emits_its_removal_in_the_step", t_every_removing_input_emits_its_removal_in_the_step},
    {"every_refusable_input_is_refused_in_its_step",
     t_every_refusable_input_is_refused_in_its_step},
    {"a_refused_step_leaves_the_calendar_as_it_was", t_a_refused_step_leaves_the_calendar_as_it_was},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_step_of_unknown_time_is_handled_as_any_other", t_a_step_of_unknown_time_is_handled_as_any_other},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"a_call_without_the_calendar_state_emits_nothing", t_a_call_without_the_calendar_state_emits_nothing})
