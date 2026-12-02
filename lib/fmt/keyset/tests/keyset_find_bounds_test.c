#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"

enum {
    LAST_RECORD = KEYSET_KEYS_CAP - 1,
    QUERY_ROOM = 255,
    GOOD_MODULUS_LEN = 256,
    KID_FILL = 'x'
};

static _Alignas(16) unsigned char g_whole_room[sizeof(keyset_store_t)];
static char g_query[QUERY_ROOM];

static core_str_t view(const char *text) { return core_str_from_cstr(text); }

static void fill_record(keyset_key_t *key, const char *kid) {
    memset(key, 0, sizeof *key);
    key->kid_len = (uint8_t)strlen(kid);
    memcpy(key->kid, kid, key->kid_len);
    key->key.n_len = GOOD_MODULUS_LEN;
    key->key.e = 3;
}

static keyset_store_t *store_ending_the_buffer(uint16_t last_modulus_len) {
    keyset_store_t *store = (keyset_store_t *)(void *)g_whole_room;
    memset(store, 0, sizeof *store);
    store->n_keys = KEYSET_KEYS_CAP;
    for (uint32_t index = 0; index < LAST_RECORD; index++) {
        char kid[] = "k?";
        kid[1] = (char)('0' + index);
        fill_record(&store->key[index], kid);
    }
    fill_record(&store->key[LAST_RECORD], "last");
    store->key[LAST_RECORD].key.n_len = last_modulus_len;
    return store;
}

static core_str_t query_of(size_t len) {
    memset(g_query, KID_FILL, sizeof g_query);
    return (core_str_t){g_query, len};
}

static void t_a_kid_len_above_128_is_never_found_and_not_read_past(ctest_t *test) {
    static const uint8_t lengths[] = {KEYSET_KID_BYTES + 1, 200, QUERY_ROOM};
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        keyset_store_t *store = store_ending_the_buffer(GOOD_MODULUS_LEN);
        keyset_key_t *last = &store->key[LAST_RECORD];
        memset(last->kid, KID_FILL, KEYSET_KID_BYTES);
        last->kid_len = lengths[index];
        CHECK(test, keyset_find(store, (core_str_t){last->kid, lengths[index]}) == NULL);
        CHECK(test, keyset_find(store, query_of(lengths[index])) == NULL);
        CHECK(test, keyset_find(store, query_of(KEYSET_KID_BYTES)) == NULL);
        CHECK(test, keyset_find(store, view("k1")) == &store->key[1].key);
    }
}

static void t_a_kid_len_of_128_is_found(ctest_t *test) {
    keyset_store_t *store = store_ending_the_buffer(GOOD_MODULUS_LEN);
    store->key[LAST_RECORD].kid_len = KEYSET_KID_BYTES;
    memset(store->key[LAST_RECORD].kid, KID_FILL, KEYSET_KID_BYTES);
    CHECK(test, keyset_find(store, query_of(KEYSET_KID_BYTES)) == &store->key[LAST_RECORD].key);
}

static void t_a_modulus_len_above_512_is_never_found_and_not_read_past(ctest_t *test) {
    static const uint16_t lengths[] = {RS256_MODULUS_MAX_BYTES + 1, 600, UINT16_MAX};
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        keyset_store_t *store = store_ending_the_buffer(lengths[index]);
        CHECK(test, keyset_find(store, view("last")) == NULL);
        CHECK(test, keyset_find(store, view("k2")) == &store->key[2].key);
    }
}

static void t_a_modulus_len_of_512_is_found(ctest_t *test) {
    keyset_store_t *store = store_ending_the_buffer(RS256_MODULUS_MAX_BYTES);
    CHECK(test, keyset_find(store, view("last")) == &store->key[LAST_RECORD].key);
}

static void t_a_key_count_above_4_finds_nothing_and_reads_no_fifth_record(ctest_t *test) {
    static const uint32_t counts[] = {KEYSET_KEYS_CAP + 1, 255, UINT32_MAX};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        keyset_store_t *store = store_ending_the_buffer(GOOD_MODULUS_LEN);
        store->n_keys = counts[index];
        CHECK(test, keyset_find(store, view("k0")) == NULL);
        CHECK(test, keyset_find(store, view("absent")) == NULL);
    }
}

CTEST_SUITE("keyset_find_bounds",
            {"a_kid_len_above_128_is_never_found_and_not_read_past",
             t_a_kid_len_above_128_is_never_found_and_not_read_past},
            {"a_kid_len_of_128_is_found", t_a_kid_len_of_128_is_found},
            {"a_modulus_len_above_512_is_never_found_and_not_read_past",
             t_a_modulus_len_above_512_is_never_found_and_not_read_past},
            {"a_modulus_len_of_512_is_found", t_a_modulus_len_of_512_is_found},
            {"a_key_count_above_4_finds_nothing_and_reads_no_fifth_record",
             t_a_key_count_above_4_finds_nothing_and_reads_no_fifth_record})
