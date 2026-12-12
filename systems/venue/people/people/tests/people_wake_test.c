#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static uint32_t wakes(void) {
    return evtest_wake_count(&people_bench_kit()->bench);
}

static evtest_wake_record only_wake(ctest_t *test) {
    evtest_wake_record wake;
    memset(&wake, 0, sizeof wake);
    CHECK_EQ_U64(test, wakes(), 1);
    CHECK(test, evtest_wake(&people_bench_kit()->bench, 0, &wake));
    return wake;
}

static uint32_t held(void) {
    return people_bench_seed()->wake_s;
}

static bool start(uint64_t starts) {
    return evtest_kit_start(people_bench_kit(), starts, 7000) == EVTEST_OK;
}

static void t_seeding_posts_1_until_done(ctest_t *test) {
    evtest_wake_record wake;
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    wake = only_wake(test);
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, held(), 1);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_seed()->done, 1);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, held(), 0);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(3);
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_seed()->done, 1);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, held(), 0);
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(3));
    CHECK_EQ_U64(test, only_wake(test).after_s, 1);
}

static void t_a_tick_after_the_seed_is_done_posts_nothing(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, held(), 0);
}

CTEST_SUITE("people_wake", {"seeding_posts_1_until_done", t_seeding_posts_1_until_done},
            {"started_posts_need", t_started_posts_need},
            {"a_tick_after_the_seed_is_done_posts_nothing", t_a_tick_after_the_seed_is_done_posts_nothing})
