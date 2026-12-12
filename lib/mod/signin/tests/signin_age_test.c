#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"

static const int64_t second = SIGNIN_BENCH_SECOND;

static signin_bench_record record;
static _Alignas(8) unsigned char keys[SIGNIN_KEYS_MAX + KEYSET_KEY_RECORD_BYTES];

static void open_fetched(ctest_t *test) {
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0 + second / 2), EVTEST_OK);
}

static uint32_t age(void) {
    return signin_bench_keys()->age_s;
}

static void t_the_key_age_counts_ticks(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_U64(test, age(), 0);
    for (int64_t tick = 1; tick <= 5; tick++) {
        CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + tick * second, 0), EVTEST_OK);
        CHECK_EQ_U64(test, age(), (uint64_t)tick);
    }
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 9 * second, 3), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 9);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, signin_bench_t0 + 9 * second), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 0);
}

static void t_the_key_age_ignores_the_wall_clock(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 - 86400 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 1);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 2 * 86400 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 2);
    CHECK_EQ_I64(test, signin_bench_tick(INT64_MIN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 3);
    CHECK_EQ_I64(test, signin_bench_tick(INT64_MAX, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 4);
    CHECK_EQ_I64(test, signin_bench_tick(0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 5);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, signin_bench_t0 / second);
}

static void t_a_fetch_during_a_stall_counts_its_age_from_the_fetch(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0 + 86000 * second), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 0);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 86400 * second, 86398), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 400);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 86410 * second, 9), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 410);
}

static void t_the_first_tick_after_a_fetch_never_counts_more_than_its_seconds(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 3600 * second, 4), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 5);
}

static void t_keys_after_a_start_are_of_unknown_age(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_start(2, signin_bench_t0 + 2 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 0);
    CHECK_EQ_U64(test, age(), 0);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 3 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 0);
    CHECK_EQ_U64(test, age(), 0);
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0 + 4 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
}

static void fold_refused_part(ctest_t *test, const char *issuer, uint32_t bytes) {
    static signin_store before;
    memcpy(&before, signin_bench_keys(), sizeof before);
    signin_bench_keys_of(keys, 5, 1);
    signin_bench_fetched_record(&record, issuer, keys, bytes);
    if (record.length > SIGNIN_KEYS_FETCHED_BYTES + SIGNIN_KEYS_FETCHED_TAIL_MAX) {
        signin_bench_fold_directly(0, 1, &record, signin_bench_t0 + 8 * second);
    } else {
        CHECK_EQ_I64(test, signin_bench_fold(SIGNIN_BENCH_FETCHED, &record, signin_bench_t0 + 8 * second, true),
                     EVTEST_OK);
    }
    CHECK(test, memcmp(signin_bench_keys(), &before, sizeof before) == 0);
}

static void t_a_refused_part_leaves_the_age(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 7 * second, 6), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 7);
    fold_refused_part(test, signin_bench_host, 655);
    fold_refused_part(test, signin_bench_host, 5u * KEYSET_KEY_RECORD_BYTES);
    fold_refused_part(test, "other.sign.example", KEYSET_KEY_RECORD_BYTES);
    CHECK_EQ_U64(test, age(), 7);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 8 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 8);
}

static void t_a_long_stall_ages_the_keys_at_the_first_tick(ctest_t *test) {
    open_fetched(test);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 86400 * second, 86399), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 86400);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 86401 * second, UINT32_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, age(), UINT32_MAX);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 86402 * second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), UINT32_MAX);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
}

static void t_the_key_age_saturates_at_the_top(ctest_t *test) {
    static signin_store held;
    open_fetched(test);
    memcpy(&held, signin_bench_keys(), sizeof held);
    held.age_s = UINT32_MAX - 1u;
    CHECK_EQ_I64(test, evtest_kit_preset(signin_bench_kit(), "signin.keys", &held, sizeof held), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, age(), UINT32_MAX);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 2 * second, 5), EVTEST_OK);
    CHECK_EQ_U64(test, age(), UINT32_MAX);
}

static void t_a_store_of_unknown_age_does_not_count(ctest_t *test) {
    static signin_store held;
    open_fetched(test);
    memcpy(&held, signin_bench_keys(), sizeof held);
    held.age_known = 2;
    held.age_s = 40;
    CHECK_EQ_I64(test, evtest_kit_preset(signin_bench_kit(), "signin.keys", &held, sizeof held), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + second, 9), EVTEST_OK);
    CHECK_EQ_U64(test, age(), 40);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 2);
}

CTEST_SUITE("signin_age", {"a_fetch_during_a_stall_counts_its_age_from_the_fetch", t_a_fetch_during_a_stall_counts_its_age_from_the_fetch},
            {"the_first_tick_after_a_fetch_never_counts_more_than_its_seconds",
             t_the_first_tick_after_a_fetch_never_counts_more_than_its_seconds},
            {"the_key_age_counts_ticks", t_the_key_age_counts_ticks},
            {"the_key_age_ignores_the_wall_clock", t_the_key_age_ignores_the_wall_clock},
            {"keys_after_a_start_are_of_unknown_age", t_keys_after_a_start_are_of_unknown_age},
            {"a_refused_part_leaves_the_age", t_a_refused_part_leaves_the_age},
            {"a_long_stall_ages_the_keys_at_the_first_tick", t_a_long_stall_ages_the_keys_at_the_first_tick},
            {"the_key_age_saturates_at_the_top", t_the_key_age_saturates_at_the_top},
            {"a_store_of_unknown_age_does_not_count", t_a_store_of_unknown_age_does_not_count})
