#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"
#include "lib/mod/signin/tests/signin_model.h"

static const int64_t second = SIGNIN_BENCH_SECOND;

static signin_model model;
static signin_bench_record record;
static _Alignas(8) unsigned char keys[SIGNIN_KEYS_MAX + KEYSET_KEY_RECORD_BYTES];

static bool tick(int64_t time_us, uint32_t missed) {
    clock_tick event = {.missed = missed};
    memset(&record, 0, sizeof record);
    memcpy(record.bytes, &event, sizeof event);
    record.length = sizeof event;
    return signin_model_step(&model, SIGNIN_BENCH_TICK, &record, time_us);
}

static bool request(uint8_t verdict, bool refused, int64_t time_us) {
    signin_bench_call call = signin_bench_checked(verdict, 2, "5c1f0e7a");
    if (refused) signin_bench_refused_record(&record, &call);
    else signin_bench_received_record(&record, &call);
    return signin_model_step(&model, refused ? SIGNIN_BENCH_REFUSED : SIGNIN_BENCH_RECEIVED, &record, time_us);
}

static bool fetch(const char *issuer, uint32_t count, int64_t time_us) {
    signin_bench_keys_of(keys, count, 2);
    signin_bench_fetched_record(&record, issuer, keys, count * KEYSET_KEY_RECORD_BYTES);
    return signin_model_stored(&model, SIGNIN_BENCH_FETCHED, &record, time_us);
}

static bool issuer(const char *host, int64_t time_us) {
    signin_bench_issuer_record(&record, host, (uint32_t)strlen(host));
    return signin_model_step(&model, SIGNIN_BENCH_ISSUER, &record, time_us);
}

static bool second_of_the_hour(int64_t step) {
    int64_t time_us = signin_bench_t0 + step * second;
    if (!tick(time_us, step % 5 == 0 ? 3u : 0u)) return false;
    if (step % 7 == 0 && !request((uint8_t)(step % 16), step % 3 == 0, time_us)) return false;
    return step % 600 != 0 || fetch(signin_bench_host, (uint32_t)(step / 600 % 5), signin_bench_t0);
}

static void t_the_model_agrees_on_a_scripted_hour(ctest_t *test) {
    CHECK(test, signin_bench_open());
    signin_model_reset(&model);
    CHECK(test, issuer(signin_bench_host, signin_bench_t0));
    CHECK(test, request(5, false, signin_bench_t0));
    CHECK(test, fetch(signin_bench_host, 3, signin_bench_t0 + second));
    for (int64_t step = 2; step < 3600; step++) CHECK(test, second_of_the_hour(step));
    CHECK(test, signin_model_started(&model, 2, signin_bench_t0 + 3600 * second));
    CHECK(test, request(7, false, signin_bench_t0 + 3600 * second));
}

static bool stored_request(caller_check check, bool refused, int64_t time_us) {
    signin_bench_call call = signin_bench_checked(0, 2, "5c1f0e7a");
    call.check = check;
    if (refused) signin_bench_refused_record(&record, &call);
    else signin_bench_received_record(&record, &call);
    return signin_model_stored(&model, refused ? SIGNIN_BENCH_REFUSED : SIGNIN_BENCH_RECEIVED, &record, time_us);
}

static void t_stored_extremes_fold_then_a_delivery_reads_them(ctest_t *test) {
    caller_check check = {.present = 1, .checked = 1, .verdict = 255, .mode = 255, .identity = 255, .times = 255,
                          .exp_utc = INT64_MIN, .nbf_utc = INT64_MAX};
    CHECK(test, signin_bench_open());
    signin_model_reset(&model);
    for (uint32_t fold = 0; fold < 14; fold++) CHECK(test, stored_request(check, fold % 2u == 1u, INT64_MIN));
    memset(&record, 0, sizeof record);
    memcpy(record.bytes, &(clock_tick){.missed = UINT32_MAX}, sizeof(clock_tick));
    record.length = sizeof(clock_tick);
    CHECK(test, signin_model_stored(&model, SIGNIN_BENCH_TICK, &record, INT64_MAX));
    CHECK(test, signin_model_stored(&model, SIGNIN_BENCH_TICK, &record, INT64_MAX));
    CHECK_EQ_U64(test, signin_bench_limiter()->window_left_s, 0);
    CHECK(test, request(0, false, INT64_MAX));
    CHECK(test, request(5, true, INT64_MIN));
    CHECK_EQ_U64(test, signin_bench_limiter()->lines, 2);
}

static void t_stored_fetch_parts_past_every_bound_change_nothing(ctest_t *test) {
    static const uint32_t parts[] = {1, 655, 657, 1312 + 1, 2623, 2624 + 1};
    CHECK(test, signin_bench_open());
    signin_model_reset(&model);
    CHECK(test, issuer(signin_bench_host, signin_bench_t0));
    CHECK(test, fetch(signin_bench_host, 4, signin_bench_t0));
    for (uint32_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        signin_bench_fetched_record(&record, signin_bench_host, keys, parts[index]);
        CHECK(test, signin_model_stored(&model, SIGNIN_BENCH_FETCHED, &record, signin_bench_t0));
    }
    CHECK_EQ_U64(test, signin_bench_keys()->store.n_keys, 4);
}

CTEST_SUITE("signin_model", {"the_model_agrees_on_a_scripted_hour", t_the_model_agrees_on_a_scripted_hour},
            {"stored_extremes_fold_then_a_delivery_reads_them", t_stored_extremes_fold_then_a_delivery_reads_them},
            {"stored_fetch_parts_past_every_bound_change_nothing",
             t_stored_fetch_parts_past_every_bound_change_nothing})
