#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

enum { RECORD_ROOM = 8 + SIGNIN_HOST_MAX + 5 * KEYSET_KEY_RECORD_BYTES };

static signin_fetch_doc doc;
static signin_store before;
static _Alignas(8) unsigned char record[RECORD_ROOM];

static const signin_fetch_bench_ledger *book(void) {
    return signin_fetch_bench_book();
}

static bool fetch_kids(const char *const *kids, uint32_t count, uint16_t status) {
    signin_fetch_doc_of(&doc, kids, count);
    return signin_fetch_bench_answer(status, doc.text, doc.bytes) == EVTEST_OK;
}

static bool fetch_again(const char *const *kids, uint32_t count, uint16_t status) {
    if (signin_fetch_bench_fetch_now() != EVTEST_OK || signin_fetch_bench_tick(0) != EVTEST_OK) return false;
    if (signin_fetch_bench_tick(0) != EVTEST_OK || !signin_fetch_bench_in_flight()) return false;
    return fetch_kids(kids, count, status);
}

static bool holds(const char *kid) {
    const keyset_store_t *store = &signin_fetch_bench_keys()->store;
    return keyset_find(store, (core_str_t){kid, strlen(kid)}) != NULL;
}

static uint32_t fetched_record(const char *issuer, uint32_t keys_bytes) {
    signin_keys_fetched fixed;
    uint32_t issuer_bytes = (uint32_t)strlen(issuer);
    memset(&fixed, 0, sizeof fixed);
    fixed.issuer_bytes = (uint16_t)issuer_bytes;
    fixed.keys_bytes = keys_bytes;
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, issuer, issuer_bytes);
    for (uint32_t index = 0; index < keys_bytes; index++) record[sizeof fixed + issuer_bytes + index] = 0x21;
    return (uint32_t)sizeof fixed + issuer_bytes + keys_bytes;
}

static void t_refuses_keys_not_whole_records(ctest_t *test) {
    static const char *const kids[] = {"key-one", "key-two"};
    static const uint32_t parts[] = {1, 655, 657, 2623, 5u * KEYSET_KEY_RECORD_BYTES};
    CHECK(test, signin_fetch_bench_begin());
    CHECK(test, fetch_kids(kids, 2, 200));
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
    memcpy(&before, signin_fetch_bench_keys(), sizeof before);
    for (uint32_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        uint32_t bytes = fetched_record(signin_fetch_bench_host, parts[index]);
        evtest_rc folded = signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_FETCHED, record, bytes, true);
        CHECK_EQ_I64(test, folded, parts[index] > SIGNIN_KEYS_MAX ? EVTEST_INVALID : EVTEST_OK);
        CHECK_EQ_MEM(test, signin_fetch_bench_keys(), sizeof before, &before, sizeof before);
    }
    CHECK_EQ_I64(test, signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_FETCHED, record,
                                               fetched_record("other.team.example", 656), true),
                 EVTEST_OK);
    CHECK_EQ_MEM(test, signin_fetch_bench_keys(), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(test, signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_FETCHED, record,
                                               fetched_record(signin_fetch_bench_host, 656), true),
                 EVTEST_OK);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 1);
}

static void t_emits_only_the_records_it_read(ctest_t *test) {
    static const char *const kids[] = {"k1", "k2", "k3", "k4"};
    signin_keys_fetched fixed;
    keyset_key_t key;
    for (uint32_t count = 1; count <= 4u; count++) {
        CHECK(test, signin_fetch_bench_begin());
        CHECK(test, fetch_kids(kids, count, 200));
        memcpy(&fixed, book()->last_fetched, sizeof fixed);
        CHECK_EQ_U64(test, fixed.keys_bytes, count * KEYSET_KEY_RECORD_BYTES);
        CHECK_EQ_U64(test, book()->fetched_bytes, sizeof fixed + fixed.issuer_bytes + fixed.keys_bytes);
        memcpy(&key, book()->last_fetched + sizeof fixed + fixed.issuer_bytes + (count - 1u) * sizeof key, sizeof key);
        CHECK_EQ_U64(test, key.kid_len, 2);
        CHECK_EQ_U64(test, key.kid[1], (uint64_t)('0' + count));
        CHECK_EQ_U64(test, key.key.n_len, SIGNIN_FETCH_DOC_MODULUS);
        CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, count);
    }
}

static void t_a_failed_fetch_keeps_the_keys(ctest_t *test) {
    static const char *const kids[] = {"key-one", "key-two"};
    static const uint16_t failures[] = {500, 401, 429};
    CHECK(test, signin_fetch_bench_begin());
    CHECK(test, fetch_kids(kids, 2, 200));
    memcpy(&before, signin_fetch_bench_keys(), sizeof before);
    for (uint32_t index = 0; index < sizeof failures / sizeof failures[0]; index++) {
        CHECK(test, fetch_again(kids + 1, 1, failures[index]));
        CHECK_EQ_U64(test, book()->last_ended.outcome != OUTCALL_OUTCOME_OK, 1);
        CHECK_EQ_U64(test, book()->fetched, 1);
        CHECK_EQ_MEM(test, &signin_fetch_bench_keys()->store, sizeof before.store, &before.store, sizeof before.store);
    }
    CHECK(test, fetch_again(kids, 0, 200));
    CHECK_EQ_U64(test, book()->last_ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->failures, 4);
}

static void t_a_withdrawn_key_is_dropped(ctest_t *test) {
    static const char *const first[] = {"key-one", "key-two"};
    static const char *const second[] = {"key-two", "key-three"};
    CHECK(test, signin_fetch_bench_begin());
    CHECK(test, fetch_kids(first, 2, 200));
    CHECK(test, holds("key-one"));
    CHECK(test, fetch_again(second, 2, 200));
    CHECK_EQ_U64(test, book()->fetched, 2);
    CHECK(test, !holds("key-one"));
    CHECK(test, holds("key-two"));
    CHECK(test, holds("key-three"));
    CHECK_EQ_U64(test, signin_fetch_bench_keys()->store.n_keys, 2);
    CHECK_EQ_U64(test, signin_fetch_bench_pace()->fetches, 2);
}

CTEST_SUITE("signin_fetch_keys", {"refuses_keys_not_whole_records", t_refuses_keys_not_whole_records},
            {"emits_only_the_records_it_read", t_emits_only_the_records_it_read},
            {"a_failed_fetch_keeps_the_keys", t_a_failed_fetch_keeps_the_keys},
            {"a_withdrawn_key_is_dropped", t_a_withdrawn_key_is_dropped})
