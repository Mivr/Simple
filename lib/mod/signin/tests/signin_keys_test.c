#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"

static const int64_t second = SIGNIN_BENCH_SECOND;
static const char other_host[] = "other.sign.example";

static signin_store before;
static signin_bench_record record;
static _Alignas(8) unsigned char keys[SIGNIN_KEYS_MAX + KEYSET_KEY_RECORD_BYTES];

static void open_with_keys(ctest_t *test, uint32_t count) {
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, count, signin_bench_t0 + second), EVTEST_OK);
    memcpy(&before, signin_bench_keys(), sizeof before);
}

static bool unchanged(void) {
    return memcmp(signin_bench_keys(), &before, sizeof before) == 0;
}

static void t_keys_take_the_fetch_records_time(ctest_t *test) {
    const signin_store *held;
    open_with_keys(test, 2);
    held = signin_bench_keys();
    CHECK_EQ_U64(test, held->store.n_keys, 2);
    CHECK_EQ_I64(test, held->store.fetched_utc, signin_bench_t0 / second + 1);
    CHECK_EQ_U64(test, held->age_known, 1);
    CHECK_EQ_U64(test, held->age_s, 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, signin_bench_t0 + 7 * second + 999999), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, signin_bench_t0 / second + 7);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, 0);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, -5 * second), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, 999999), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_keys()->store.fetched_utc, 0);
}

static void t_keys_hold_the_records_of_the_fetch(ctest_t *test) {
    const signin_store *held;
    open_with_keys(test, 4);
    held = signin_bench_keys();
    signin_bench_keys_of(keys, 4, (uint32_t)((signin_bench_t0 + second) / second % 7));
    CHECK_EQ_U64(test, held->store.n_keys, 4);
    CHECK(test, memcmp(held->store.key, keys, 4u * KEYSET_KEY_RECORD_BYTES) == 0);
    CHECK_EQ_U64(test, held->issuer_bytes, strlen(signin_bench_host));
    CHECK(test, memcmp(held->issuer, signin_bench_host, held->issuer_bytes) == 0);
    CHECK(test, keyset_find(&held->store, (core_str_t){held->store.key[3].kid, held->store.key[3].kid_len}) != NULL);
}

static void t_a_fetch_replaces_the_store_whole(ctest_t *test) {
    const signin_store *held;
    static keyset_key_t empty;
    open_with_keys(test, 4);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 1, signin_bench_t0 + 2 * second), EVTEST_OK);
    held = signin_bench_keys();
    memset(&empty, 0, sizeof empty);
    CHECK_EQ_U64(test, held->store.n_keys, 1);
    CHECK(test, memcmp(&held->store.key[1], &empty, sizeof empty) == 0);
    CHECK(test, memcmp(&held->store.key[3], &empty, sizeof empty) == 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 0, signin_bench_t0 + 3 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->store.n_keys, 0);
    CHECK_EQ_U64(test, signin_bench_keys()->age_known, 1);
}

static void t_keys_of_another_issuer_change_nothing(ctest_t *test) {
    open_with_keys(test, 2);
    CHECK_EQ_I64(test, signin_bench_fetched(other_host, 1, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, signin_bench_fetched("team.sign.exampl", 1, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, signin_bench_fetched("TEAM.SIGN.EXAMPLE", 1, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, signin_bench_fetched("", 1, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_keys_before_any_issuer_change_nothing(ctest_t *test) {
    static signin_store zero;
    memset(&zero, 0, sizeof zero);
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0), EVTEST_OK);
    CHECK(test, memcmp(signin_bench_keys(), &zero, sizeof zero) == 0);
    CHECK_EQ_I64(test, signin_bench_fetched("", 2, signin_bench_t0), EVTEST_OK);
    CHECK(test, memcmp(signin_bench_keys(), &zero, sizeof zero) == 0);
}

static void fold_keys_part(ctest_t *test, uint32_t bytes) {
    signin_bench_keys_of(keys, 5, 3);
    signin_bench_fetched_record(&record, signin_bench_host, keys, bytes);
    if (record.length > SIGNIN_KEYS_FETCHED_BYTES + SIGNIN_KEYS_FETCHED_TAIL_MAX) {
        signin_bench_fold_directly(0, 1, &record, signin_bench_t0 + 9 * second);
    } else {
        CHECK_EQ_I64(test, signin_bench_fold(SIGNIN_BENCH_FETCHED, &record, signin_bench_t0 + 9 * second, true),
                     EVTEST_OK);
    }
    CHECK(test, unchanged());
}

static void t_refuses_keys_not_whole_records(ctest_t *test) {
    open_with_keys(test, 2);
    fold_keys_part(test, 1);
    fold_keys_part(test, 655);
    fold_keys_part(test, 657);
    fold_keys_part(test, 2623);
    fold_keys_part(test, 5u * KEYSET_KEY_RECORD_BYTES);
    fold_keys_part(test, 2624u + KEYSET_KEY_RECORD_BYTES / 2u);
}

static void t_an_issuer_takes_its_host(ctest_t *test) {
    static signin_store expected;
    CHECK(test, signin_bench_open());
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0), EVTEST_OK);
    memset(&expected, 0, sizeof expected);
    expected.issuer_bytes = (uint16_t)strlen(signin_bench_host);
    memcpy(expected.issuer, signin_bench_host, expected.issuer_bytes);
    CHECK(test, memcmp(signin_bench_keys(), &expected, sizeof expected) == 0);
    CHECK_EQ_U64(test, evtest_output_count(&signin_bench_kit()->bench), 0);
}

static void t_the_same_issuer_again_keeps_the_keys(ctest_t *test) {
    open_with_keys(test, 3);
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0 + 4 * second), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_another_issuer_empties_the_keys(ctest_t *test) {
    const signin_store *held;
    open_with_keys(test, 3);
    CHECK_EQ_I64(test, signin_bench_issuer(other_host, signin_bench_t0 + 4 * second), EVTEST_OK);
    held = signin_bench_keys();
    CHECK_EQ_U64(test, held->store.n_keys, 0);
    CHECK_EQ_U64(test, held->age_known, 0);
    CHECK_EQ_U64(test, held->issuer_bytes, strlen(other_host));
    CHECK(test, memcmp(held->issuer, other_host, held->issuer_bytes) == 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->store.n_keys, 0);
    CHECK_EQ_I64(test, signin_bench_fetched(other_host, 2, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->store.n_keys, 2);
}

static void t_an_issuer_out_of_range_changes_nothing(ctest_t *test) {
    static char long_host[SIGNIN_HOST_MAX + 1];
    open_with_keys(test, 2);
    signin_bench_issuer_record(&record, "", 0);
    CHECK_EQ_I64(test, signin_bench_step(SIGNIN_BENCH_ISSUER, &record, signin_bench_t0, false), EVTEST_OK);
    CHECK(test, unchanged());
    memset(long_host, 'h', sizeof long_host);
    signin_bench_issuer_record(&record, long_host, sizeof long_host);
    signin_bench_fold_directly(0, 0, &record, signin_bench_t0);
    CHECK(test, unchanged());
    signin_bench_issuer_record(&record, long_host, 20);
    record.length = sizeof(signin_issuer) + 19u;
    signin_bench_fold_directly(0, 0, &record, signin_bench_t0);
    CHECK(test, unchanged());
}

static void t_a_start_empties_the_key_store(ctest_t *test) {
    static signin_store zero;
    open_with_keys(test, 4);
    CHECK_EQ_I64(test, signin_bench_start(2, signin_bench_t0 + 3 * second), EVTEST_OK);
    memset(&zero, 0, sizeof zero);
    CHECK(test, memcmp(signin_bench_keys(), &zero, sizeof zero) == 0);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0 + 4 * second), EVTEST_OK);
    CHECK(test, memcmp(signin_bench_keys(), &zero, sizeof zero) == 0);
    CHECK_EQ_I64(test, signin_bench_issuer(signin_bench_host, signin_bench_t0 + 5 * second), EVTEST_OK);
    CHECK_EQ_I64(test, signin_bench_fetched(signin_bench_host, 2, signin_bench_t0 + 6 * second), EVTEST_OK);
    CHECK_EQ_U64(test, signin_bench_keys()->store.n_keys, 2);
}

static void t_the_keys_are_a_function_of_the_records(ctest_t *test) {
    open_with_keys(test, 3);
    CHECK_EQ_I64(test, signin_bench_tick(signin_bench_t0 + 2 * second, 4), EVTEST_OK);
    memcpy(&before, signin_bench_keys(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(signin_bench_kit()), EVTEST_OK);
    CHECK(test, unchanged());
}

CTEST_SUITE("signin_keys", {"keys_take_the_fetch_records_time", t_keys_take_the_fetch_records_time},
            {"keys_hold_the_records_of_the_fetch", t_keys_hold_the_records_of_the_fetch},
            {"a_fetch_replaces_the_store_whole", t_a_fetch_replaces_the_store_whole},
            {"keys_of_another_issuer_change_nothing", t_keys_of_another_issuer_change_nothing},
            {"keys_before_any_issuer_change_nothing", t_keys_before_any_issuer_change_nothing},
            {"refuses_keys_not_whole_records", t_refuses_keys_not_whole_records},
            {"an_issuer_takes_its_host", t_an_issuer_takes_its_host},
            {"the_same_issuer_again_keeps_the_keys", t_the_same_issuer_again_keeps_the_keys},
            {"another_issuer_empties_the_keys", t_another_issuer_empties_the_keys},
            {"an_issuer_out_of_range_changes_nothing", t_an_issuer_out_of_range_changes_nothing},
            {"a_start_empties_the_key_store", t_a_start_empties_the_key_store},
            {"the_keys_are_a_function_of_the_records", t_the_keys_are_a_function_of_the_records})
