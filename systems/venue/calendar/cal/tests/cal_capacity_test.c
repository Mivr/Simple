#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"
#include "systems/venue/calendar/cal/tests/cal_direct.h"

enum { NEW_NUMBER = 9000 };

static bool fill_with_events(unsigned count) {
    return cal_bench_open() && bench_seed_brand(1) && cal_bench_fill_events(count);
}

static bool put_core(unsigned number, int64_t end) {
    calendar_put_event core = bench_core(number, 0, end, 1);
    return bench_put_event(&core) == EVTEST_OK;
}

static bool put_text(uint16_t kind, unsigned number, const char *text) {
    return bench_put_text(kind, number, text) == EVTEST_OK;
}

static bool rejected_full(unsigned number) {
    uint8_t identity[16];
    cal_bench_id(identity, number);
    return bench_only_rejected(CALENDAR_REJECTED_FULL, identity);
}

static void t_last_free_slot_is_accepted(ctest_t *test) {
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP - 1));
    CHECK(test, put_core(NEW_NUMBER, 10));
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 0);
}

static void t_new_id_on_full_calendar_is_rejected_full(ctest_t *test) {
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK(test, put_core(NEW_NUMBER, 10));
    CHECK(test, rejected_full(NEW_NUMBER));
    CHECK(test, put_text(CALENDAR_PUT_NAME, NEW_NUMBER + 1, "x"));
    CHECK(test, rejected_full(NEW_NUMBER + 1));
    CHECK(test, put_text(CALENDAR_PUT_SLUG, NEW_NUMBER + 2, "x"));
    CHECK(test, rejected_full(NEW_NUMBER + 2));
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 3);
    CHECK(test, bench_entry(NEW_NUMBER) == NULL);
}

static void t_full_refuses(ctest_t *test) {
    uint8_t identity[16];
    cal_bench_id(identity, NEW_NUMBER);
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK(test, put_core(NEW_NUMBER, 10));
    CHECK(test, rejected_full(NEW_NUMBER));
    CHECK_EQ_I64(test, bench_put_event_series(NEW_NUMBER, 7), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_FULL, identity));
    CHECK_EQ_I64(test, bench_put_event_series(NEW_NUMBER, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_drop_event(NEW_NUMBER), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 2);
}

static void t_known_id_on_full_calendar_still_updates(ctest_t *test) {
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK(test, put_core(5, 99));
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK(test, put_text(CALENDAR_PUT_NAME, 5, "Five"));
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_NAMED));
    CHECK_EQ_I64(test, bench_entry(5)->core.end_utc, 99);
}

static void t_invalid_data_on_full_calendar_reports_the_data(ctest_t *test) {
    calendar_put_event bad = bench_core(NEW_NUMBER, 10, 5, 1);
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK_EQ_I64(test, bench_put_event(&bad), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TIME, bad.event_id));
}

static void t_drop_frees_a_slot_for_a_new_id(ctest_t *test) {
    CHECK(test, fill_with_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK_EQ_I64(test, cal_bench_drop_event(7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_REMOVED));
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP - 1);
    CHECK(test, put_core(NEW_NUMBER, 10));
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK(test, bench_entry(NEW_NUMBER) != NULL);
}

static void t_drop_of_unknown_id_emits_nothing(ctest_t *test) {
    CHECK(test, fill_with_events(3));
    CHECK_EQ_I64(test, cal_bench_drop_event(42), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_drop_event(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 1);
    CHECK_EQ_I64(test, cal_bench_drop_event(1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 2);
}

static void t_name_before_core_creates_a_draft_entry(ctest_t *test) {
    CHECK(test, fill_with_events(0));
    CHECK(test, put_text(CALENDAR_PUT_NAME, 8, "Early Name"));
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_NAMED));
    CHECK_EQ_U64(test, bench_calendar()->n_events, 1);
    CHECK_EQ_U64(test, bench_entry(8)->core.status, 0);
    CHECK(test, put_core(8, 10));
    CHECK_EQ_STR(test, bench_entry(8)->name, "Early Name");
    CHECK_EQ_U64(test, bench_calendar()->n_events, 1);
}

static void t_facts_unknown_types_and_null_args_emit_nothing(ctest_t *test) {
    calendar_put_event core = bench_core(1, 0, 10, 1);
    calendar_event_set fact;
    const direct_sink *sink;
    direct_call without = {.kind = CALENDAR_PUT_EVENT, .payload = &core, .payload_bytes = sizeof core};
    CHECK(test, fill_with_events(0));
    memcpy(&fact, &core, sizeof fact);
    CHECK_EQ_I64(test, bench_send_fixed(CALENDAR_EVENT_SET, &fact, sizeof fact), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, evtest_kit_deliver(cal_bench_kit(), &(evtest_event){.kind = CALENDAR_EVENT_SET, .len = sizeof fact,
                                                                        .payload = &fact}), EVTEST_NOT_HANDLED);
    sink = cal_direct_run(&without);
    CHECK_EQ_U64(test, sink->reserves, 0);
    without.kind = CALENDAR_EVENT_SET;
    without.calendar = bench_calendar();
    sink = cal_direct_run(&without);
    CHECK_EQ_U64(test, sink->reserves, 0);
}

CTEST_SUITE("cal_capacity",
    {"last_free_slot_is_accepted", t_last_free_slot_is_accepted},
    {"new_id_on_full_calendar_is_rejected_full", t_new_id_on_full_calendar_is_rejected_full},
    {"full_refuses", t_full_refuses},
    {"known_id_on_full_calendar_still_updates", t_known_id_on_full_calendar_still_updates},
    {"invalid_data_on_full_calendar_reports_the_data", t_invalid_data_on_full_calendar_reports_the_data},
    {"drop_frees_a_slot_for_a_new_id", t_drop_frees_a_slot_for_a_new_id},
    {"drop_of_unknown_id_emits_nothing", t_drop_of_unknown_id_emits_nothing},
    {"name_before_core_creates_a_draft_entry", t_name_before_core_creates_a_draft_entry},
    {"facts_unknown_types_and_null_args_emit_nothing", t_facts_unknown_types_and_null_args_emit_nothing})
