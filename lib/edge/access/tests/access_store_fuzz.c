#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/access/tests/edgekit.h"

enum {
    HEAD_BYTES = 9,
    COUNT_CHOICES = 6,
    FETCHED_CHOICES = 6,
    AGE_CHOICES = 6,
    KNOWN_CHOICES = 4,
    ISSUER_CHOICES = 5,
    ROWS_CHOICES = 5,
    PATH_CHOICES = 5,
    REQUEST_CHOICES = 8,
    BYTE_SHIFT = 8,
    SPLIT = 2
};

typedef struct fuzz_request {
    const char *form;
    edgekit_token token;
} fuzz_request;

static const fuzz_request requests[REQUEST_CHOICES] = {
    {"post_mcp", EDGEKIT_PERSON}, {"post_mcp", EDGEKIT_READER}, {"post_mcp", EDGEKIT_BOTH},
    {"post_mcp", EDGEKIT_PERSON_BAD}, {"post_mcp", EDGEKIT_NONE}, {"get_mcp", EDGEKIT_PERSON},
    {"post_other", EDGEKIT_PERSON}, {"post_mcp", EDGEKIT_UNKNOWN_KID}};

static const uint32_t key_counts[COUNT_CHOICES] = {2, 0, 1, KEYSET_KEYS_CAP, KEYSET_KEYS_CAP + 1, UINT32_MAX};
static const int64_t fetched_times[FETCHED_CHOICES] = {EDGEKIT_FETCHED, 0, INT64_MIN, INT64_MAX,
                                                       EDGEKIT_NOW - EDGEKIT_DAY, EDGEKIT_NOW - EDGEKIT_DAY - 1};
static const uint32_t ages[AGE_CHOICES] = {EDGEKIT_NOW - EDGEKIT_FETCHED, 0, EDGEKIT_DAY - 1, EDGEKIT_DAY,
                                         EDGEKIT_DAY + 1, UINT32_MAX};
static const uint8_t age_marks[KNOWN_CHOICES] = {1, 0, 2, UINT8_MAX};
static const uint16_t issuer_lengths[ISSUER_CHOICES] = {21, 0, SIGNIN_HOST_MAX, SIGNIN_HOST_MAX + 1, UINT16_MAX};
static const uint8_t row_counts[ROWS_CHOICES] = {1, 0, ENDPOINTS_ROWS_MAX, ENDPOINTS_ROWS_MAX + 1, UINT8_MAX};
static const uint8_t path_lengths[PATH_CHOICES] = {4, 0, ENDPOINTS_PATH_MAX, ENDPOINTS_PATH_MAX + 1, UINT8_MAX};

static signin_store g_pristine;
static edgekit_outcome g_outcome;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fold_extremes(const uint8_t *head) {
    signin_store *keys = edgekit_keys();
    endpoints_rows *rows = edgekit_rows();
    keys->store.n_keys = key_counts[head[0] % COUNT_CHOICES];
    keys->age_s = ages[head[1] % AGE_CHOICES];
    keys->age_known = age_marks[head[1] / AGE_CHOICES % KNOWN_CHOICES];
    keys->store.fetched_utc = fetched_times[head[1] / (AGE_CHOICES * KNOWN_CHOICES) % FETCHED_CHOICES];
    keys->issuer_bytes = issuer_lengths[head[2] % ISSUER_CHOICES];
    rows->endpoint_count = row_counts[head[3] % ROWS_CHOICES];
    rows->endpoints[0].path_bytes = path_lengths[head[4] % PATH_CHOICES];
}

typedef struct fuzz_piece {
    const uint8_t *bytes;
    size_t len;
} fuzz_piece;

static void patch(void *target, size_t target_bytes, const uint8_t *place, fuzz_piece piece) {
    size_t offset = ((size_t)place[0] << BYTE_SHIFT | place[1]) % target_bytes;
    size_t room = target_bytes - offset;
    memcpy((uint8_t *)target + offset, piece.bytes, piece.len < room ? piece.len : room);
}

static bool same_key(const keyset_key_t *record, const keyset_key_t *pristine) {
    size_t kid = record->kid_len;
    size_t modulus = record->key.n_len;
    if (kid != pristine->kid_len || kid > KEYSET_KID_BYTES || modulus != pristine->key.n_len) {
        return false;
    }
    return modulus <= RS256_MODULUS_MAX_BYTES && record->key.e == pristine->key.e &&
           memcmp(record->kid, pristine->kid, kid) == 0 && memcmp(record->key.n, pristine->key.n, modulus) == 0;
}

static bool record_intact(const keyset_key_t *record) {
    for (uint32_t index = 0; index < g_pristine.store.n_keys && index < KEYSET_KEYS_CAP; index++) {
        if (same_key(record, &g_pristine.store.key[index])) {
            return true;
        }
    }
    return false;
}

static bool issuer_intact(const signin_store *keys) {
    return keys->issuer_bytes == g_pristine.issuer_bytes &&
           memcmp(keys->issuer, g_pristine.issuer, g_pristine.issuer_bytes) == 0;
}

static bool keys_fresh(const signin_store *keys) {
    return keys->age_known == 1 && keys->age_s < (uint32_t)EDGEKIT_DAY;
}

static bool kid_record_intact(const keyset_store_t *store) {
    for (uint32_t index = 0; index < store->n_keys && index < KEYSET_KEYS_CAP; index++) {
        core_str_t kid = {store->key[index].kid, store->key[index].kid_len};
        if (core_str_eq(g_outcome.kid, kid) && record_intact(&store->key[index])) {
            return true;
        }
    }
    return false;
}

static bool keys_earn_a_pass(void) {
    const signin_store *keys = edgekit_keys();
    return issuer_intact(keys) && keys_fresh(keys) && keys->store.n_keys <= KEYSET_KEYS_CAP &&
           kid_record_intact(&keys->store);
}

static bool rows_fit(const endpoints_rows *rows) {
    if (rows->endpoint_count > ENDPOINTS_ROWS_MAX) {
        return false;
    }
    for (uint8_t index = 0; index < rows->endpoint_count; index++) {
        if (rows->endpoints[index].path_bytes > ENDPOINTS_PATH_MAX) {
            return false;
        }
    }
    return true;
}

static bool rows_serve(const fuzz_request *request) {
    const endpoints_rows *rows = edgekit_rows();
    uint8_t bit = strcmp(request->form, "get_mcp") == 0 ? 2u : 1u;
    core_str_t path = core_str_from_cstr(strcmp(request->form, "post_other") == 0 ? "/other" : "/mcp");
    if (!rows_fit(rows)) {
        return false;
    }
    for (uint8_t index = 0; index < rows->endpoint_count; index++) {
        const endpoints_endpoint *row = &rows->endpoints[index];
        if (row->accepted != 0 && core_str_eq((core_str_t){row->path, row->path_bytes}, path)) {
            return (row->verbs & bit) != 0;
        }
    }
    return false;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const fuzz_request *request;
    edgekit_case item;
    size_t half;
    if (size < HEAD_BYTES) {
        return 0;
    }
    request = &requests[data[5] % REQUEST_CHOICES];
    item = edgekit_named(request->form, request->token, EDGEKIT_NORMAL, data[6] % SPLIT + 1);
    require(edgekit_build_case(&item));
    g_pristine = *edgekit_keys();
    fold_extremes(data);
    half = (size - HEAD_BYTES) / SPLIT;
    patch(edgekit_keys(), sizeof(signin_store), data + 7, (fuzz_piece){data + HEAD_BYTES, half});
    patch(edgekit_rows(), sizeof(endpoints_rows), data + 7, (fuzz_piece){data + HEAD_BYTES + half, size - HEAD_BYTES - half});
    (void)edgekit_run(&g_outcome);
    require((unsigned int)g_outcome.returned <= EDGE_REFUSED && g_outcome.returned != EDGE_NEED_MORE && edgekit_valid(&g_outcome));
    require(edgekit_zero(edgekit_frame()->bytes, EDGEKIT_READ_BYTES));
    require(g_outcome.check.verdict != 0 || g_outcome.check.checked == 0 || keys_earn_a_pass());
    require(g_outcome.returned != EDGE_RECEIVED || rows_serve(request));
    return 0;
}
