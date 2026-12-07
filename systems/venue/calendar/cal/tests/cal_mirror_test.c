#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { LOG_CAP = 128, EVENTS_OUTSIDE = 3, SERIES_OUTSIDE = 2, GAP_BOTH = CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST };

static const unsigned event_numbers[EVENTS_OUTSIDE] = {2, 4, 6};
static const unsigned event_series[EVENTS_OUTSIDE] = {20, 0, 99};
static const unsigned series_numbers[SERIES_OUTSIDE] = {20, 30};

static bench_fact fact_log[LOG_CAP];
static size_t logged;
static venue_calendar_calendar live_copy;
static venue_calendar_calendar once_copy;

static uint32_t note_outputs(void) {
    uint32_t count = bench_outputs();
    for (uint32_t index = 0; index < count && logged < LOG_CAP; index++) {
        if (bench_keep(index, &fact_log[logged])) logged++;
    }
    return count;
}

static uint32_t issue_gap(uint16_t kind, const uint8_t *after, const uint8_t *before) {
    calendar_drop_event_gap gap = {0};
    gap.bounds = (uint8_t)((after == NULL ? CALENDAR_GAP_FROM_LOWEST : 0) | (before == NULL ? CALENDAR_GAP_TO_HIGHEST : 0));
    if (after != NULL) memcpy(gap.after, after, 16);
    if (before != NULL) memcpy(gap.before, before, 16);
    if (bench_send_fixed(kind, &gap, sizeof gap) != EVTEST_OK) return UINT32_MAX;
    return note_outputs();
}

static uint32_t mirror_series(void) {
    uint8_t previous[16] = {0};
    uint8_t identity[16];
    uint32_t total = 0;
    for (unsigned index = 0; index < SERIES_OUTSIDE; index++) {
        bench_series_id(identity, series_numbers[index]);
        (void)bench_put_series(series_numbers[index], index == 0 ? "Invented Monthly" : "Invented Weekly");
        total += note_outputs();
        total += issue_gap(CALENDAR_DROP_SERIES_GAP, index == 0 ? NULL : previous, identity);
        memcpy(previous, identity, sizeof previous);
    }
    return total + issue_gap(CALENDAR_DROP_SERIES_GAP, previous, NULL);
}

static uint32_t mirror_one_event(unsigned index, const uint8_t *previous) {
    unsigned number = event_numbers[index];
    calendar_put_event core = bench_core(number, 1796414400 + 86400 * (int64_t)index, 1796443200 + 86400 * (int64_t)index, 1);
    uint32_t total;
    (void)bench_put_event(&core);
    total = note_outputs();
    (void)bench_put_text(CALENDAR_PUT_NAME, number, "Invented Night");
    total += note_outputs();
    (void)bench_put_text(CALENDAR_PUT_SLUG, number, "invented-night");
    total += note_outputs();
    (void)bench_put_event_series(number, event_series[index]);
    total += note_outputs();
    return total + issue_gap(CALENDAR_DROP_EVENT_GAP, previous, core.event_id);
}

static uint32_t mirror_pass(void) {
    uint8_t previous[16] = {0};
    uint32_t total = mirror_series();
    (void)bench_put_brand(1, "Invented House", "https://events.example/a/");
    total += note_outputs();
    for (unsigned index = 0; index < EVENTS_OUTSIDE; index++) {
        total += mirror_one_event(index, index == 0 ? NULL : previous);
        cal_bench_id(previous, event_numbers[index]);
    }
    return total + issue_gap(CALENDAR_DROP_EVENT_GAP, previous, NULL);
}

static bool plant_stale_records(void) {
    static const unsigned stale[] = {1, 3, 5, 7};
    logged = 0;
    if (!cal_bench_open()) return false;
    for (size_t index = 0; index < sizeof stale / sizeof stale[0]; index++) {
        if (!bench_seed_text(CALENDAR_EVENT_NAMED, stale[index], "Gone Outside")) return false;
        if (!bench_seed_series(stale[index] * 10 + 5, "Gone Series")) return false;
    }
    return true;
}

static bool replay_log(unsigned times) {
    if (!cal_bench_open()) return false;
    for (unsigned round = 0; round < times; round++) {
        for (size_t index = 0; index < logged; index++) {
            if (!cal_bench_fold_stored(fact_log[index].kind, fact_log[index].bytes, fact_log[index].length)) return false;
        }
    }
    return true;
}

static void t_a_mirror_pass_removes_what_disappeared_outside(ctest_t *test) {
    CHECK(test, plant_stale_records());
    CHECK_EQ_U64(test, mirror_pass(), logged);
    CHECK_EQ_U64(test, bench_calendar()->n_events, EVENTS_OUTSIDE);
    CHECK_EQ_U64(test, bench_calendar()->n_series, SERIES_OUTSIDE);
    CHECK(test, bench_entry(1) == NULL && bench_entry(7) == NULL);
    CHECK(test, bench_entry(6) != NULL && bench_entry(6)->series[15] == 99);
    CHECK_EQ_STR(test, bench_entry(2)->name, "Invented Night");
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 0);
}

static void t_a_second_identical_pass_appends_no_fact(ctest_t *test) {
    CHECK(test, plant_stale_records());
    CHECK(test, mirror_pass() > 0);
    memcpy(&once_copy, bench_calendar(), sizeof once_copy);
    logged = 0;
    CHECK_EQ_U64(test, mirror_pass(), 0);
    CHECK_EQ_MEM(test, bench_calendar(), sizeof once_copy, &once_copy, sizeof once_copy);
}

static void t_the_facts_of_a_pass_replay_into_the_same_bytes(ctest_t *test) {
    logged = 0;
    CHECK(test, cal_bench_open());
    CHECK(test, mirror_pass() > 0);
    memcpy(&live_copy, bench_calendar(), sizeof live_copy);
    CHECK(test, replay_log(1));
    CHECK_EQ_MEM(test, bench_calendar(), sizeof live_copy, &live_copy, sizeof live_copy);
}

static void t_the_facts_of_a_pass_applied_twice_equal_once(ctest_t *test) {
    logged = 0;
    CHECK(test, cal_bench_open());
    CHECK(test, mirror_pass() > 0);
    memcpy(&live_copy, bench_calendar(), sizeof live_copy);
    CHECK(test, replay_log(2));
    CHECK_EQ_MEM(test, bench_calendar(), sizeof live_copy, &live_copy, sizeof live_copy);
}

static void t_a_pass_that_lists_nothing_sweeps_with_both_bounds(ctest_t *test) {
    CHECK(test, plant_stale_records());
    CHECK_EQ_U64(test, issue_gap(CALENDAR_DROP_EVENT_GAP, NULL, NULL), 4);
    CHECK_EQ_U64(test, issue_gap(CALENDAR_DROP_SERIES_GAP, NULL, NULL), 4);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
    CHECK_EQ_U64(test, bench_calendar()->n_series, 0);
}

CTEST_SUITE("cal_mirror",
    {"a_mirror_pass_removes_what_disappeared_outside", t_a_mirror_pass_removes_what_disappeared_outside},
    {"a_second_identical_pass_appends_no_fact", t_a_second_identical_pass_appends_no_fact},
    {"the_facts_of_a_pass_replay_into_the_same_bytes", t_the_facts_of_a_pass_replay_into_the_same_bytes},
    {"the_facts_of_a_pass_applied_twice_equal_once", t_the_facts_of_a_pass_applied_twice_equal_once},
    {"a_pass_that_lists_nothing_sweeps_with_both_bounds", t_a_pass_that_lists_nothing_sweeps_with_both_bounds})
