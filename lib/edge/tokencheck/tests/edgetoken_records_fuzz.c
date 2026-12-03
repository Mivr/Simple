#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/tokencheck/tests/edgefx.h"

enum {
    EXPONENT_BYTES = 3,
    HEAD_BYTES = 5,
    BYTE_SHIFT = 8,
    COUNT_CHOICES = 7,
    AGE_CHOICES = 7,
    KNOWN_CHOICES = 4,
    FETCHED_CHOICES = 8,
    ISSUER_CHOICES = 6,
    TOKEN_CHOICES = 4
};

static const uint32_t key_counts[COUNT_CHOICES] = {0, 1, 2, EDGEFX_KEY_COUNT, KEYSET_KEYS_CAP, KEYSET_KEYS_CAP + 1,
                                                    UINT32_MAX};

static const int64_t fetched_times[FETCHED_CHOICES] = {
    EDGEFX_FETCHED, 0, -1, INT64_MIN, INT64_MAX, EDGEFX_NOW - EDGETOKEN_KEYS_MAX_AGE_S,
    EDGEFX_NOW - EDGETOKEN_KEYS_MAX_AGE_S - 1, 1};

static const uint32_t ages[AGE_CHOICES] = {EDGEFX_AGE, 0, 1, EDGETOKEN_KEYS_MAX_AGE_S - 1, EDGETOKEN_KEYS_MAX_AGE_S,
                                         EDGETOKEN_KEYS_MAX_AGE_S + 1, UINT32_MAX};

static const uint8_t age_marks[KNOWN_CHOICES] = {1, 0, 2, UINT8_MAX};

static const uint16_t issuer_lengths[ISSUER_CHOICES] = {21, 0, 20, SIGNIN_HOST_MAX, SIGNIN_HOST_MAX + 1, UINT16_MAX};

static const edgefx_token_t tokens[TOKEN_CHOICES] = {EDGEFX_OK_2048, EDGEFX_OK_4096, EDGEFX_OK_SERVICE,
                                                     EDGEFX_FORGED_ATTACKER};

static const uint8_t exponent_65537[EXPONENT_BYTES] = {1, 0, 1};

static signin_store g_pristine;
static keyset_key_t g_expected;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fold_extremes(signin_store *keys, const uint8_t *head) {
    keys->store.n_keys = key_counts[head[0] % COUNT_CHOICES];
    keys->age_s = ages[head[1] % AGE_CHOICES];
    keys->age_known = age_marks[head[1] / AGE_CHOICES % KNOWN_CHOICES];
    keys->store.fetched_utc = fetched_times[head[1] / (AGE_CHOICES * KNOWN_CHOICES) % FETCHED_CHOICES];
    keys->issuer_bytes = issuer_lengths[head[2] % ISSUER_CHOICES];
}

static void patch(signin_store *keys, const uint8_t *head, const uint8_t *bytes, size_t len) {
    size_t offset = ((size_t)head[3] << BYTE_SHIFT | head[4]) % sizeof *keys;
    size_t room = sizeof *keys - offset;
    memcpy((uint8_t *)keys + offset, bytes, len < room ? len : room);
}

static bool record_intact(const keyset_key_t *record, const char *kid, const uint8_t *modulus, size_t modulus_len) {
    keyset_key_t *expected = &g_expected;
    memset(expected, 0, sizeof *expected);
    memcpy(expected->kid, kid, strlen(kid));
    expected->kid_len = (uint8_t)strlen(kid);
    if (rs256_key_set(&expected->key, modulus, modulus_len, exponent_65537, EXPONENT_BYTES) != RS256_OK) {
        return false;
    }
    return record->kid_len == expected->kid_len && memcmp(record->kid, kid, expected->kid_len) == 0 &&
           memcmp(&record->key, &expected->key, sizeof expected->key) == 0;
}

static bool store_holds(const signin_store *keys, const char *kid, const uint8_t *modulus, size_t modulus_len) {
    uint32_t count = keys->store.n_keys;
    for (uint32_t index = 0; index < count && index < KEYSET_KEYS_CAP; index++) {
        if (record_intact(&keys->store.key[index], kid, modulus, modulus_len)) {
            return true;
        }
    }
    return false;
}

static bool pass_earned(const signin_store *keys, edgefx_token_t token) {
    bool issuer = keys->issuer_bytes == g_pristine.issuer_bytes &&
                  memcmp(keys->issuer, g_pristine.issuer, g_pristine.issuer_bytes) == 0;
    if (token == EDGEFX_OK_4096) {
        return issuer && store_holds(keys, edgefx_kid_4096, edgefx_n_k4096, sizeof edgefx_n_k4096);
    }
    if (token == EDGEFX_FORGED_ATTACKER) {
        return issuer && store_holds(keys, edgefx_kid_2048, edgefx_n_attacker, sizeof edgefx_n_attacker);
    }
    return issuer && store_holds(keys, edgefx_kid_2048, edgefx_n_k2048, sizeof edgefx_n_k2048);
}

static bool keys_fresh(const signin_store *keys) {
    return keys->age_known == 1 && keys->age_s < (uint32_t)EDGETOKEN_KEYS_MAX_AGE_S;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    signin_store *keys = edgefx_keys();
    edgetoken_verdict_t verdict;
    edgefx_token_t token;
    if (size < HEAD_BYTES) {
        return 0;
    }
    edgefx_fill_store(&g_pristine);
    edgefx_fill_store(keys);
    fold_extremes(keys, data);
    patch(keys, data, data + HEAD_BYTES, size - HEAD_BYTES);
    token = tokens[data[0] / COUNT_CHOICES % TOKEN_CHOICES];
    verdict = edgefx_check_id(token);
    require((unsigned int)verdict <= EDGETOKEN_E_EMAIL && verdict != EDGETOKEN_E_ARG);
    require(verdict != EDGETOKEN_E_CLOCK && verdict != EDGETOKEN_E_INTERNAL && edgefx_scratch_wiped());
    require(verdict != EDGETOKEN_OK || (pass_earned(keys, token) && keys_fresh(keys)));
    return 0;
}
