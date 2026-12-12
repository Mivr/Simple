#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthchange/tests/monthchange_world.h"

enum { HOUR_S = 3600, UNKNOWN_S = 60, TWENTY_MINUTES_S = 1200, LATE_S = 85200, MICROS = 1000000 };

static uint32_t wake_now(void) {
    return monthchange_bench_raises()->wake_s;
}

static int64_t micros_at(const char *day) {
    return monthchange_bench_at(day) * MICROS;
}

static evtest_rc step_event_removed(const char *day) {
    calendar_drop_event dropped;
    memset(&dropped, 0, sizeof dropped);
    memcpy(dropped.event_id, "event-1", sizeof "event-1" - 1u);
    return monthchange_bench_step(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &dropped, sizeof dropped, micros_at(day));
}

static evtest_rc step_taken_up_to(const char *day) {
    money_sales_mark mark = {.up_to_utc = monthchange_bench_at(day)};
    return monthchange_bench_step(monthchange_bench_bound_kind(MONTHCHANGE_BIND_TAKEN_UP_TO), &mark, sizeof mark,
                                  micros_at(day));
}

static evtest_rc step_answered(const char *day) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call.ticket.caller = CALL_CALLER_PERSON;
    answered.call.address.system = 1;
    answered.call.address.slot = 1;
    answered.outcome = BOOKS_OUTCOME_READ;
    return monthchange_bench_step(BOOKS_ANSWERED_STATUS, &answered, sizeof answered, micros_at(day));
}

static void t_the_next_rule_wake_is_at_most_3600(ctest_t *test) {
    clockwake_need need;
    CHECK(test, world_clean_month() && monthchange_bench_with_world());
    need = monthchange_bench_need(micros_at("2026-12-05"));
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK(test, need.data_time);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_day_change_at_midnight_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, world_clean_month() && monthchange_bench_with_world());
    need = monthchange_bench_need(world_utc("2026-12-05", LATE_S) * MICROS);
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    CHECK(test, monthchange_bench_open());
    CHECK_EQ_I64(test, monthchange_bench_step(BOOKS_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), UNKNOWN_S);
}

static void t_a_raise_owed_posts_1(ctest_t *test) {
    clockwake_need need;
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    need = monthchange_bench_need(micros_at("2026-12-01"));
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
    CHECK_EQ_I64(test, monthchange_bench_start(micros_at("2026-12-01")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, world_clean_month() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_start(micros_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_tick_that_raises_waits_for_the_next_change(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    CHECK_EQ_U64(test, monthchange_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_a_rejected_raise_is_owed_again_and_posts_1(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    notify_rejected rejected = {.notification = 0, .kind = BOOKS_NOTIFY_CLOSED_CHANGED, .reason = 9};
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-01")), EVTEST_OK);
    monthchange_bench_subject(subject, "2026-10-01", 1);
    memcpy(rejected.subject, subject, BOOKS_SUBJECT_BYTES);
    CHECK_EQ_I64(test, monthchange_bench_step(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected,
                                              micros_at("2026-12-01")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_venue_change_without_a_closed_month_posts_nothing(ctest_t *test) {
    CHECK(test, world_clean_month() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-10")), EVTEST_OK);
    CHECK_EQ_I64(test, step_event_removed("2026-12-10"), EVTEST_OK);
    CHECK_EQ_I64(test, step_taken_up_to("2026-12-10"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_a_change_with_a_closed_month_in_the_window_posts_1(ctest_t *test) {
    CHECK(test, world_clean_month() && world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, monthchange_bench_with_world());
    monthchange_bench_window(true);
    CHECK_EQ_I64(test, monthchange_bench_tick(monthchange_bench_at("2026-12-10")), EVTEST_OK);
    CHECK_EQ_I64(test, step_event_removed("2026-12-10"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_I64(test, step_taken_up_to("2026-12-10"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_books_answer_posts_the_need_it_leaves(ctest_t *test) {
    CHECK(test, monthchange_changed_october() && monthchange_bench_with_world());
    CHECK_EQ_I64(test, step_answered("2027-03-01"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
    CHECK_EQ_I64(test, step_answered("2026-12-01"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_the_probe_reads_the_raise_book(ctest_t *test) {
    CHECK(test, strcmp(monthchange_clock_probe.selector, "books.monthchange_raises") == 0);
    CHECK_EQ_U64(test, monthchange_clock_probe.wake_offset, offsetof(monthchange_raises, wake_s));
    CHECK(test, monthchange_clock_probe.need == monthchange_need_view);
}

CTEST_SUITE("monthchange_wake",
            {"the_next_rule_wake_is_at_most_3600", t_the_next_rule_wake_is_at_most_3600},
            {"the_day_change_at_midnight_is_woken_for", t_the_day_change_at_midnight_is_woken_for},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"a_raise_owed_posts_1", t_a_raise_owed_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"the_tick_that_raises_waits_for_the_next_change", t_the_tick_that_raises_waits_for_the_next_change},
            {"a_rejected_raise_is_owed_again_and_posts_1", t_a_rejected_raise_is_owed_again_and_posts_1},
            {"a_venue_change_without_a_closed_month_posts_nothing",
             t_a_venue_change_without_a_closed_month_posts_nothing},
            {"a_change_with_a_closed_month_in_the_window_posts_1", t_a_change_with_a_closed_month_in_the_window_posts_1},
            {"a_books_answer_posts_the_need_it_leaves", t_a_books_answer_posts_the_need_it_leaves},
            {"the_probe_reads_the_raise_book", t_the_probe_reads_the_raise_book})
