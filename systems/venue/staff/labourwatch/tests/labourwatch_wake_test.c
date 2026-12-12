#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { HOUR_S = 3600, UNKNOWN_S = 60, TWENTY_MINUTES_S = 1200, TITLE_TAIL = 8, PACKED_BYTES = 64, LATE = 23, NEW_CONTRACT = 9 };

static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static bool short_rest_open(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest();
}

static uint32_t wake_now(void) {
    return bench_raises()->wake_s;
}

static int64_t raised_at_us(void) {
    return labourwatch_bench_us(bench_noon("2026-11-24"));
}

static bool raised_and_waiting(void) {
    return short_rest_open() && labourwatch_bench_tick(bench_noon("2026-11-24")) == EVTEST_OK &&
           labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding) && wake_now() == HOUR_S;
}

static evtest_rc step_opened(void) {
    _Alignas(8) unsigned char packed[PACKED_BYTES];
    notify_opened opened = {.kind = NOTIFY_KIND_LABOUR_FINDING, .title_bytes = TITLE_TAIL};
    memcpy(opened.subject, finding, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "Opened!!", TITLE_TAIL);
    return labourwatch_bench_step(VENUE_FOREIGN_NOTIFY_OPENED, packed, sizeof opened + TITLE_TAIL, raised_at_us());
}

static evtest_rc step_rejected(void) {
    notify_rejected rejected = {.notification = 0, .kind = NOTIFY_KIND_LABOUR_FINDING,
                                .reason = NOTIFY_REJECT_LIST_FULL};
    memcpy(rejected.subject, finding, NOTIFY_SUBJECT_BYTES);
    return labourwatch_bench_step(VENUE_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, raised_at_us());
}

static evtest_rc step_event_moved(void) {
    calendar_event_set fact = {.start_utc = bench_noon("2026-11-30"), .end_utc = bench_noon("2026-11-30") + HOUR_S,
                               .brand = 1};
    fact.event_id[0] = 1;
    return labourwatch_bench_step(labourwatch_bench_event_set_kind(), &fact, sizeof fact, raised_at_us());
}

static void t_the_next_rule_wake_is_at_most_3600(ctest_t *test) {
    clockwake_need need;
    CHECK(test, labourwatch_bench_scene());
    need = labourwatch_bench_need(labourwatch_bench_us(bench_noon("2026-11-10")));
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK(test, need.data_time);
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-10")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_night_change_at_noon_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, labourwatch_bench_scene());
    need = labourwatch_bench_need(labourwatch_bench_us(labourwatch_bench_at("2026-11-10", 11, 40)));
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_the_day_change_at_midnight_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, labourwatch_bench_scene());
    need = labourwatch_bench_need(labourwatch_bench_us(labourwatch_bench_at("2026-11-10", LATE, 40)));
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene());
    CHECK_EQ_I64(test, labourwatch_bench_tick_us(INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), UNKNOWN_S);
}

static void t_a_raise_owed_posts_1(ctest_t *test) {
    clockwake_need need;
    CHECK(test, short_rest_open());
    need = labourwatch_bench_need(raised_at_us());
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
    CHECK_EQ_I64(test, labourwatch_bench_start(raised_at_us()), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_the_tick_that_raises_the_last_owed_waits_for_the_next_change(ctest_t *test) {
    CHECK(test, raised_and_waiting());
}

static void t_a_tick_with_more_owed_wakes_in_1(ctest_t *test) {
    CHECK(test, short_rest_open() && bench_unstaffed_final_night());
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25")), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_rejected_raise_is_owed_again_and_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_rejected(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_an_opened_raise_changes_no_need_and_posts_nothing(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_opened(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_calendar_change_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_event_moved(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_change_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    staff_contract contract;
    CHECK(test, raised_and_waiting());
    contract = labourwatch_bench_contract(BENCH_DIA, STAFF_KIND_PART_TIME, "2026-10-01", BENCH_PART_DAILY);
    contract.contract = NEW_CONTRACT;
    CHECK_EQ_I64(test, labourwatch_bench_step(STAFF_CONTRACTS_CONTRACT_SET, &contract, sizeof contract, raised_at_us()),
                 EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_I64(test, step_event_moved(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_the_probe_names_the_raise_book_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(labourwatch_clock_probe.selector, "staff.labourwatch_raises") == 0);
    CHECK_EQ_U64(test, labourwatch_clock_probe.wake_offset, offsetof(labourwatch_raises, wake_s));
    CHECK(test, labourwatch_clock_probe.need == labourwatch_need_view);
}

CTEST_SUITE("labourwatch_wake", {"the_next_rule_wake_is_at_most_3600", t_the_next_rule_wake_is_at_most_3600},
            {"the_night_change_at_noon_is_woken_for", t_the_night_change_at_noon_is_woken_for},
            {"the_day_change_at_midnight_is_woken_for", t_the_day_change_at_midnight_is_woken_for},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"a_raise_owed_posts_1", t_a_raise_owed_posts_1},
            {"the_tick_that_raises_the_last_owed_waits_for_the_next_change",
             t_the_tick_that_raises_the_last_owed_waits_for_the_next_change},
            {"a_tick_with_more_owed_wakes_in_1", t_a_tick_with_more_owed_wakes_in_1},
            {"a_rejected_raise_is_owed_again_and_posts_1", t_a_rejected_raise_is_owed_again_and_posts_1},
            {"an_opened_raise_changes_no_need_and_posts_nothing", t_an_opened_raise_changes_no_need_and_posts_nothing},
            {"a_calendar_change_posts_1", t_a_calendar_change_posts_1},
            {"a_change_behind_a_wake_of_1_posts_nothing", t_a_change_behind_a_wake_of_1_posts_nothing},
            {"the_probe_names_the_raise_book_and_its_wake", t_the_probe_names_the_raise_book_and_its_wake})
