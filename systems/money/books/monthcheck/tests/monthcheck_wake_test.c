#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { HOUR_S = 3600, UNKNOWN_S = 60, TWENTY_MINUTES_S = 1200, LATE_S = 85200, REJECT_REASON = 9, MICROS = 1000000, TITLE_BYTES = 8 };

static uint8_t november[BOOKS_SUBJECT_BYTES];

static uint32_t wake_now(void) {
    return monthcheck_bench_raises()->wake_s;
}

static int64_t micros_at(const char *day) {
    return monthcheck_bench_at(day) * MICROS;
}

static evtest_rc step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = false};
    return monthcheck_bench_step(&event);
}

static bool raised_and_waiting(void) {
    bench_month_subject(november, "2026-11-01", 0);
    return monthcheck_bench_open() && monthcheck_bench_tick(monthcheck_bench_at("2026-12-09")) == EVTEST_OK &&
           monthcheck_bench_raised_about(BOOKS_NOTIFY_UNMATCHED, november) && wake_now() == HOUR_S;
}

static evtest_rc step_rejected(void) {
    notify_rejected rejected = {.notification = 0, .kind = BOOKS_NOTIFY_UNMATCHED, .reason = REJECT_REASON};
    memcpy(rejected.subject, november, BOOKS_SUBJECT_BYTES);
    return step_at(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, micros_at("2026-12-09"));
}

static evtest_rc step_opened(void) {
    _Alignas(8) unsigned char payload[sizeof(notify_opened) + TITLE_BYTES];
    notify_opened opened = {.kind = BOOKS_NOTIFY_UNMATCHED, .title_bytes = TITLE_BYTES, .night = 0, .amount_cents = 1};
    memcpy(opened.subject, november, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, "Opened!!", TITLE_BYTES);
    return step_at(MONEY_FOREIGN_NOTIFY_OPENED, payload, sizeof payload, micros_at("2026-12-09"));
}

static evtest_rc step_event_removed(const char *day) {
    calendar_drop_event dropped;
    memset(&dropped, 0, sizeof dropped);
    memcpy(dropped.event_id, "event-1", sizeof "event-1" - 1u);
    return step_at(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &dropped, sizeof dropped, micros_at(day));
}

static void t_the_next_rule_wake_is_at_most_3600(ctest_t *test) {
    clockwake_need need;
    CHECK(test, monthcheck_bench_open());
    need = monthcheck_bench_need(micros_at("2026-12-05"));
    CHECK_EQ_U64(test, need.seconds, HOUR_S);
    CHECK(test, need.data_time);
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_day_change_at_midnight_is_woken_for(ctest_t *test) {
    clockwake_need need;
    CHECK(test, monthcheck_bench_open());
    need = monthcheck_bench_need(world_utc("2026-12-05", LATE_S) * MICROS);
    CHECK_EQ_U64(test, need.seconds, TWENTY_MINUTES_S);
    CHECK(test, need.data_time);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, step_at(BOOKS_CLOCK_TICK, &tick, sizeof tick, INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), UNKNOWN_S);
}

static void t_a_raise_owed_posts_1(ctest_t *test) {
    clockwake_need need;
    CHECK(test, monthcheck_bench_open());
    need = monthcheck_bench_need(micros_at("2026-12-09"));
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
    CHECK_EQ_I64(test, monthcheck_bench_start(micros_at("2026-12-09")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_start(micros_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_the_tick_that_raises_the_last_owed_waits_for_the_next_change(ctest_t *test) {
    CHECK(test, raised_and_waiting());
}

static void t_a_tick_with_more_owed_wakes_in_1(ctest_t *test) {
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-11")), EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_rejected_raise_is_owed_again_and_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_rejected(), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_an_opened_raise_keeps_the_wake(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, step_opened(), EVTEST_OK);
    CHECK(test, monthcheck_raised(monthcheck_bench_raises(), BOOKS_NOTIFY_UNMATCHED, november));
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static void t_a_refused_raise_is_owed_again_and_posts_1(ctest_t *test) {
    CHECK(test, raised_and_waiting());
    CHECK_EQ_I64(test, monthcheck_bench_refusal(monthcheck_bench_seq_of(MONEY_FOREIGN_NOTIFY_RAISE), BENCH_SYSTEM),
                 EVTEST_OK);
    CHECK_EQ_U64(test, monthcheck_bench_count(BOOKS_RAISE_REFUSED), 1);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_sales_change_lifts_the_wake_to_1(ctest_t *test) {
    money_sales_mark mark = {.up_to_utc = monthcheck_bench_at("2026-12-05")};
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_I64(test, step_at(monthcheck_bench_bound_kind(MONTHCHECK_BIND_TAKEN_UP_TO), &mark, sizeof mark,
                               micros_at("2026-12-05")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_a_calendar_change_posts_nothing(ctest_t *test) {
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-05")), EVTEST_OK);
    CHECK_EQ_I64(test, step_event_removed("2026-12-05"), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), HOUR_S);
}

static uint32_t answer_wakes(const char *day) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    world_time(world_utc(day, WORLD_NOON));
    (void)world_send(BOOKS_ANSWERED_STATUS, &answered, sizeof answered);
    return world_wakes();
}

static void t_a_books_answer_posts_the_need_it_leaves(ctest_t *test) {
    world_use(WORLD_FIRST);
    world_reset();
    CHECK_EQ_U64(test, answer_wakes("2026-12-09"), 1);
    world_now()->mine.raises.wake_s = 1;
    CHECK_EQ_U64(test, answer_wakes("2026-12-09"), 0);
    world_now()->mine.raises.wake_s = HOUR_S;
    CHECK_EQ_U64(test, answer_wakes("2026-12-05"), 0);
}

static void t_a_lift_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    money_sales_mark mark = {.up_to_utc = monthcheck_bench_at("2026-12-11")};
    CHECK(test, monthcheck_bench_open());
    CHECK_EQ_I64(test, monthcheck_bench_tick(monthcheck_bench_at("2026-12-11")), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_I64(test, step_at(monthcheck_bench_bound_kind(MONTHCHECK_BIND_TAKEN_UP_TO), &mark, sizeof mark,
                               micros_at("2026-12-11")),
                 EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_the_probe_reads_the_raise_book(ctest_t *test) {
    CHECK(test, strcmp(monthcheck_clock_probe.selector, "books.monthcheck_raises") == 0);
    CHECK_EQ_U64(test, monthcheck_clock_probe.wake_offset, offsetof(monthcheck_raises, wake_s));
    CHECK(test, monthcheck_clock_probe.need == monthcheck_need_view);
}

CTEST_SUITE("monthcheck_wake", {"the_next_rule_wake_is_at_most_3600", t_the_next_rule_wake_is_at_most_3600},
            {"the_day_change_at_midnight_is_woken_for", t_the_day_change_at_midnight_is_woken_for},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"a_raise_owed_posts_1", t_a_raise_owed_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"the_tick_that_raises_the_last_owed_waits_for_the_next_change", t_the_tick_that_raises_the_last_owed_waits_for_the_next_change},
            {"a_tick_with_more_owed_wakes_in_1", t_a_tick_with_more_owed_wakes_in_1},
            {"a_rejected_raise_is_owed_again_and_posts_1", t_a_rejected_raise_is_owed_again_and_posts_1},
            {"an_opened_raise_keeps_the_wake", t_an_opened_raise_keeps_the_wake},
            {"a_refused_raise_is_owed_again_and_posts_1", t_a_refused_raise_is_owed_again_and_posts_1},
            {"a_sales_change_lifts_the_wake_to_1", t_a_sales_change_lifts_the_wake_to_1},
            {"a_calendar_change_posts_nothing", t_a_calendar_change_posts_nothing},
            {"a_books_answer_posts_the_need_it_leaves", t_a_books_answer_posts_the_need_it_leaves},
            {"a_lift_behind_a_wake_of_1_posts_nothing", t_a_lift_behind_a_wake_of_1_posts_nothing},
            {"the_probe_reads_the_raise_book", t_the_probe_reads_the_raise_book})
