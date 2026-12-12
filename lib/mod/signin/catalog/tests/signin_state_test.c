#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

static void t_store_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(signin_store), 2904);
    CHECK_EQ_U64(test, offsetof(signin_store, issuer_bytes), 0);
    CHECK_EQ_U64(test, offsetof(signin_store, age_known), 2);
    CHECK_EQ_U64(test, offsetof(signin_store, reserved), 3);
    CHECK_EQ_U64(test, offsetof(signin_store, age_s), 4);
    CHECK_EQ_U64(test, SIGNIN_STORE_RESERVED_BYTES, 1);
    CHECK_EQ_U64(test, offsetof(signin_store, issuer), 8);
    CHECK_EQ_U64(test, offsetof(signin_store, issuer_pad), 261);
    CHECK_EQ_U64(test, offsetof(signin_store, store), 264);
    CHECK_EQ_U64(test, sizeof(((signin_store *)0)->store), sizeof(keyset_store_t));
    CHECK_EQ_U64(test, sizeof(((signin_store *)0)->issuer), SIGNIN_HOST_MAX);
}

static void t_store_holds_a_keyset_store_of_four_key_records(ctest_t *test) {
    signin_store store;
    CHECK_EQ_U64(test, sizeof store.store, 2640);
    CHECK_EQ_U64(test, sizeof store.store.key[0], KEYSET_KEY_RECORD_BYTES);
    CHECK_EQ_U64(test, sizeof store.store.key / sizeof store.store.key[0], SIGNIN_KEY_COUNT_MAX);
    CHECK_EQ_U64(test, SIGNIN_KEYS_MAX, SIGNIN_KEY_COUNT_MAX * sizeof(keyset_key_t));
}

static void t_zeroed_store_is_the_empty_state(ctest_t *test) {
    signin_store store;
    memset(&store, 0, sizeof store);
    CHECK_EQ_U64(test, store.issuer_bytes, 0);
    CHECK_EQ_U64(test, store.age_known, 0);
    CHECK_EQ_U64(test, store.age_s, 0);
    CHECK_EQ_U64(test, store.store.n_keys, 0);
    CHECK_EQ_I64(test, store.store.fetched_utc, 0);
    CHECK_EQ_U64(test, (unsigned char)store.issuer[0], 0);
    CHECK_EQ_U64(test, store.store.key[0].kid_len, 0);
}

static void t_pace_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(signin_pace), 328);
    CHECK_EQ_U64(test, offsetof(signin_pace, start_age_s), 0);
    CHECK_EQ_U64(test, offsetof(signin_pace, ok_age_s), 4);
    CHECK_EQ_U64(test, offsetof(signin_pace, failure_age_s), 8);
    CHECK_EQ_U64(test, offsetof(signin_pace, wake_s), 12);
    CHECK_EQ_U64(test, offsetof(signin_pace, start_fresh), 16);
    CHECK_EQ_U64(test, offsetof(signin_pace, ok_fresh), 17);
    CHECK_EQ_U64(test, offsetof(signin_pace, failure_fresh), 18);
    CHECK_EQ_U64(test, offsetof(signin_pace, mark_reserved), 19);
    CHECK_EQ_U64(test, offsetof(signin_pace, start_s), 20);
    CHECK_EQ_U64(test, offsetof(signin_pace, last_call), 24);
    CHECK_EQ_U64(test, offsetof(signin_pace, in_flight), 28);
    CHECK_EQ_U64(test, offsetof(signin_pace, fetches), 32);
    CHECK_EQ_U64(test, offsetof(signin_pace, failed_fetches), 36);
    CHECK_EQ_U64(test, offsetof(signin_pace, retry_after_s), 40);
    CHECK_EQ_U64(test, offsetof(signin_pace, last_http_status), 44);
    CHECK_EQ_U64(test, offsetof(signin_pace, issuer_bytes), 46);
    CHECK_EQ_U64(test, offsetof(signin_pace, last_outcome), 48);
    CHECK_EQ_U64(test, offsetof(signin_pace, failures), 49);
    CHECK_EQ_U64(test, offsetof(signin_pace, asked), 50);
    CHECK_EQ_U64(test, offsetof(signin_pace, reason), 51);
    CHECK_EQ_U64(test, offsetof(signin_pace, n_keys), 52);
    CHECK_EQ_U64(test, offsetof(signin_pace, n_skipped), 53);
    CHECK_EQ_U64(test, offsetof(signin_pace, hold_slots), 54);
}

static void t_pace_tail_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(signin_pace, reserved), 55);
    CHECK_EQ_U64(test, offsetof(signin_pace, issuer), 56);
    CHECK_EQ_U64(test, offsetof(signin_pace, issuer_pad), 309);
    CHECK_EQ_U64(test, offsetof(signin_pace, ok_s), 312);
    CHECK_EQ_U64(test, offsetof(signin_pace, ok_reserved), 316);
    CHECK_EQ_U64(test, offsetof(signin_pace, go_seq), 320);
}

static void t_pace_fills_its_size_with_no_implicit_padding(ctest_t *test) {
    size_t sum = 11 * sizeof(uint32_t) + sizeof(uint64_t) + 2 * sizeof(uint16_t) + 10 * sizeof(uint8_t);
    sum += SIGNIN_PACE_MARK_RESERVED_BYTES + SIGNIN_PACE_RESERVED_BYTES + SIGNIN_HOST_MAX + SIGNIN_PACE_PAD_BYTES;
    sum += SIGNIN_PACE_OK_RESERVED_BYTES;
    CHECK_EQ_U64(test, sum, sizeof(signin_pace));
}

static void t_store_fills_its_size_with_no_implicit_padding(ctest_t *test) {
    size_t sum = sizeof(uint16_t) + sizeof(uint8_t) + SIGNIN_STORE_RESERVED_BYTES + sizeof(uint32_t);
    sum += SIGNIN_HOST_MAX + SIGNIN_STORE_PAD_BYTES + sizeof(keyset_store_t);
    CHECK_EQ_U64(test, sum, sizeof(signin_store));
}

static void t_limiter_size_and_offsets_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(signin_limiter), 24);
    CHECK_EQ_U64(test, offsetof(signin_limiter, window_left_s), 0);
    CHECK_EQ_U64(test, offsetof(signin_limiter, lines), 4);
    CHECK_EQ_U64(test, offsetof(signin_limiter, suppressed), 8);
    CHECK_EQ_U64(test, offsetof(signin_limiter, fresh), 12);
    CHECK_EQ_U64(test, offsetof(signin_limiter, reserved), 13);
    CHECK_EQ_U64(test, sizeof(((signin_limiter *)0)->reserved), 3);
    CHECK_EQ_U64(test, offsetof(signin_limiter, wake_s), 16);
    CHECK_EQ_U64(test, offsetof(signin_limiter, wake_reserved), 20);
}

static void t_zeroed_pace_is_the_empty_state(ctest_t *test) {
    signin_pace pace;
    memset(&pace, 0, sizeof pace);
    CHECK_EQ_U64(test, pace.issuer_bytes, 0);
    CHECK_EQ_U64(test, pace.in_flight, 0);
    CHECK_EQ_U64(test, pace.last_call, 0);
    CHECK_EQ_U64(test, pace.asked, 0);
    CHECK_EQ_U64(test, pace.go_seq, 0);
    CHECK_EQ_U64(test, pace.failures, 0);
    CHECK_EQ_U64(test, pace.fetches, 0);
    CHECK_EQ_U64(test, pace.ok_age_s, 0);
    CHECK_EQ_U64(test, pace.start_age_s, 0);
    CHECK_EQ_U64(test, pace.failure_age_s, 0);
}

static void t_pace_holds_the_longest_issuer_host(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(((signin_pace *)0)->issuer), SIGNIN_HOST_MAX);
    CHECK_EQ_U64(test, sizeof(((signin_store *)0)->issuer), SIGNIN_HOST_MAX);
}

CTEST_SUITE("signin_state",
            {"store_size_and_offsets_equal_the_plan", t_store_size_and_offsets_equal_the_plan},
            {"store_holds_a_keyset_store_of_four_key_records", t_store_holds_a_keyset_store_of_four_key_records},
            {"zeroed_store_is_the_empty_state", t_zeroed_store_is_the_empty_state},
            {"pace_size_and_offsets_equal_the_plan", t_pace_size_and_offsets_equal_the_plan},
            {"pace_tail_offsets_equal_the_plan", t_pace_tail_offsets_equal_the_plan},
            {"pace_fills_its_size_with_no_implicit_padding", t_pace_fills_its_size_with_no_implicit_padding},
            {"store_fills_its_size_with_no_implicit_padding", t_store_fills_its_size_with_no_implicit_padding},
            {"limiter_size_and_offsets_equal_the_plan", t_limiter_size_and_offsets_equal_the_plan},
            {"zeroed_pace_is_the_empty_state", t_zeroed_pace_is_the_empty_state},
            {"pace_holds_the_longest_issuer_host", t_pace_holds_the_longest_issuer_host})
