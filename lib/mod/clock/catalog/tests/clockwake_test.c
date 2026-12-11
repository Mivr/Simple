#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clockwake.h"

enum { WAKE_KIND = 9, SINK_ROOM = 4 };

typedef struct sink {
    ev_out out;
    clock_wake wakes[SINK_ROOM];
    unsigned char place[sizeof(clock_wake)];
    uint16_t kinds[SINK_ROOM];
    uint32_t count;
    uint32_t reserved;
    bool full;
} sink;

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    sink *into = out->host;
    if (into->full || into->count == SINK_ROOM || len != sizeof(clock_wake)) return NULL;
    into->kinds[into->count] = kind;
    into->reserved++;
    return into->place;
}

static void sink_commit(ev_out *out) {
    sink *into = out->host;
    memcpy(&into->wakes[into->count], into->place, sizeof(clock_wake));
    into->count++;
}

static void sink_open(sink *into) {
    memset(into, 0, sizeof *into);
    into->out.reserve = sink_reserve;
    into->out.commit = sink_commit;
    into->out.host = into;
}

static clockwake_need need_of(uint32_t seconds, bool data_time) {
    clockwake_need need = {.seconds = seconds, .data_time = data_time};
    return need;
}

static void t_the_fold_keeps_the_least_nonzero_ask(ctest_t *test) {
    clock_wake wake = {.after_s = 30, .from_s = 0};
    CHECK_EQ_U64(test, clockwake_fold(0, &wake), 30);
    CHECK_EQ_U64(test, clockwake_fold(10, &wake), 10);
    CHECK_EQ_U64(test, clockwake_fold(40, &wake), 30);
    wake.after_s = 0;
    CHECK_EQ_U64(test, clockwake_fold(0, &wake), 1);
    CHECK_EQ_U64(test, clockwake_fold(5, &wake), 1);
}

static void t_a_data_time_is_capped_at_an_hour_and_60_while_unknown(ctest_t *test) {
    CHECK_EQ_U64(test, clockwake_data(90, true).seconds, 90);
    CHECK_EQ_U64(test, clockwake_data(7200, true).seconds, CLOCKWAKE_DATA_MAX_S);
    CHECK_EQ_U64(test, clockwake_data(0, true).seconds, 1);
    CHECK_EQ_U64(test, clockwake_data(-5, true).seconds, 1);
    CHECK_EQ_U64(test, clockwake_data(90, false).seconds, CLOCKWAKE_UNKNOWN_S);
    CHECK(test, clockwake_data(90, true).data_time);
    CHECK(test, clockwake_data(90, false).data_time);
    for (int64_t until_s = 1; until_s < CLOCKWAKE_DATA_MAX_S; until_s++) {
        CHECK_EQ_I64(test, (int64_t)clockwake_data(until_s, true).seconds, until_s);
    }
    CHECK_EQ_U64(test, clockwake_data(CLOCKWAKE_DATA_MAX_S, true).seconds, CLOCKWAKE_DATA_MAX_S);
}

static void t_the_least_need_wins_and_none_loses(ctest_t *test) {
    clockwake_need least = clockwake_least(need_of(0, false), need_of(7, true));
    CHECK_EQ_U64(test, least.seconds, 7);
    CHECK(test, least.data_time);
    least = clockwake_least(need_of(3, false), need_of(0, true));
    CHECK_EQ_U64(test, least.seconds, 3);
    CHECK(test, !least.data_time);
    least = clockwake_least(need_of(9, true), need_of(2, false));
    CHECK_EQ_U64(test, least.seconds, 2);
    CHECK(test, !least.data_time);
    CHECK_EQ_U64(test, clockwake_least(need_of(0, false), need_of(0, false)).seconds, 0);
    CHECK(test, !clockwake_least(need_of(4, true), need_of(4, false)).data_time);
    CHECK(test, !clockwake_least(need_of(4, false), need_of(4, true)).data_time);
    CHECK(test, clockwake_least(need_of(4, true), need_of(4, true)).data_time);
}

static void t_a_tick_step_posts_its_need_from_the_tick(ctest_t *test) {
    sink into;
    clock_tick tick = {.missed = 0, .at_s = 42, .asked_s = 41, .reserved = 0};
    sink_open(&into);
    CHECK(test, clockwake_after_tick(&into.out, WAKE_KIND, need_of(15, false), &tick));
    CHECK_EQ_U64(test, into.count, 1);
    CHECK_EQ_U64(test, into.kinds[0], WAKE_KIND);
    CHECK_EQ_U64(test, into.wakes[0].after_s, 15);
    CHECK_EQ_U64(test, into.wakes[0].from_s, 42);
    CHECK(test, clockwake_after_tick(&into.out, WAKE_KIND, need_of(0, false), &tick));
    CHECK_EQ_U64(test, into.count, 1);
}

static void t_another_step_posts_1_only_below_the_pending_ask(ctest_t *test) {
    sink into;
    sink_open(&into);
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(5, false), 0));
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(5, false), 5));
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(5, false), 9));
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(0, false), 0));
    CHECK_EQ_U64(test, into.count, 2);
    CHECK_EQ_U64(test, into.wakes[0].after_s, 1);
    CHECK_EQ_U64(test, into.wakes[0].from_s, 0);
    CHECK_EQ_U64(test, into.wakes[1].after_s, 1);
}

static void t_a_data_time_step_posts_the_data_time(ctest_t *test) {
    sink into;
    sink_open(&into);
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(600, true), 0));
    CHECK(test, clockwake_after_step(&into.out, WAKE_KIND, need_of(600, true), 300));
    CHECK_EQ_U64(test, into.count, 1);
    CHECK_EQ_U64(test, into.wakes[0].after_s, 600);
    CHECK_EQ_U64(test, into.wakes[0].from_s, 0);
}

static void t_the_start_step_posts_its_need_from_0(ctest_t *test) {
    sink into;
    sink_open(&into);
    CHECK(test, clockwake_after_start(&into.out, WAKE_KIND, need_of(25, false)));
    CHECK(test, clockwake_after_start(&into.out, WAKE_KIND, need_of(0, false)));
    CHECK_EQ_U64(test, into.count, 1);
    CHECK_EQ_U64(test, into.wakes[0].after_s, 25);
    CHECK_EQ_U64(test, into.wakes[0].from_s, 0);
}

static void t_a_refused_reserve_returns_false_and_posts_nothing(ctest_t *test) {
    sink into;
    clock_tick tick = {.missed = 0, .at_s = 3, .asked_s = 3, .reserved = 0};
    sink_open(&into);
    into.full = true;
    CHECK(test, !clockwake_after_tick(&into.out, WAKE_KIND, need_of(1, false), &tick));
    CHECK(test, !clockwake_after_step(&into.out, WAKE_KIND, need_of(1, false), 0));
    CHECK(test, !clockwake_after_start(&into.out, WAKE_KIND, need_of(1, false)));
    CHECK_EQ_U64(test, into.count, 0);
    CHECK_EQ_U64(test, into.reserved, 0);
}

CTEST_SUITE("clockwake",
            {"the_fold_keeps_the_least_nonzero_ask", t_the_fold_keeps_the_least_nonzero_ask},
            {"a_data_time_is_capped_at_an_hour_and_60_while_unknown",
             t_a_data_time_is_capped_at_an_hour_and_60_while_unknown},
            {"the_least_need_wins_and_none_loses", t_the_least_need_wins_and_none_loses},
            {"a_tick_step_posts_its_need_from_the_tick", t_a_tick_step_posts_its_need_from_the_tick},
            {"another_step_posts_1_only_below_the_pending_ask", t_another_step_posts_1_only_below_the_pending_ask},
            {"a_data_time_step_posts_the_data_time", t_a_data_time_step_posts_the_data_time},
            {"the_start_step_posts_its_need_from_0", t_the_start_step_posts_its_need_from_0},
            {"a_refused_reserve_returns_false_and_posts_nothing", t_a_refused_reserve_returns_false_and_posts_nothing})
