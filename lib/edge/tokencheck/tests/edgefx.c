#include <string.h>

#include "lib/edge/tokencheck/tests/edgefx.h"

enum { EXPONENT_BYTES = 3 };

const char edgefx_issuer[] = "https://club-team.example.net";
const char edgefx_issuer_host[] = "club-team.example.net";
const char edgefx_audience[] = "0f1e2d3c4b5a69788796a5b4c3d2e1f0";
const char edgefx_email[] = "ana@example.org";
const char edgefx_client_id[] = "4c3b2a19f8e7d6c5b4a3928170f6e5d4.access";
const char edgefx_kid_2048[] = "5c1f0e7a";
const char edgefx_kid_4096[] = "9d22a6b1";
const char edgefx_kid_long[] = "k0xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx-~!#"
                               "k0xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx-~!#";

static const uint8_t exponent_65537[EXPONENT_BYTES] = {0x01, 0x00, 0x01};

static signin_store g_keys;
static bool g_keys_ready;
static edgetoken_config_t g_config;
static edgetoken_result_t g_result;
static struct {
    _Alignas(16) uint8_t scratch[EDGETOKEN_SCRATCH_BYTES];
    uint8_t canary[EDGEFX_CANARY_BYTES];
} g_work;

core_str_t edgefx_view(const char *text) { return core_str_from_cstr(text); }

core_str_t edgefx_token(edgefx_token_t token) { return edgefx_view(edgefx_text(token)); }

static bool put_record(keyset_key_t *record, const char *kid, const uint8_t *modulus, size_t modulus_len) {
    size_t kid_len = strlen(kid);
    memset(record, 0, sizeof *record);
    memcpy(record->kid, kid, kid_len);
    record->kid_len = (uint8_t)kid_len;
    return rs256_key_set(&record->key, modulus, modulus_len, exponent_65537, EXPONENT_BYTES) == RS256_OK;
}

void edgefx_fill_store(signin_store *keys) {
    size_t host_len = strlen(edgefx_issuer_host);
    keyset_store_t *store = &keys->store;
    bool filled;
    memset(keys, 0, sizeof *keys);
    memcpy(keys->issuer, edgefx_issuer_host, host_len);
    keys->issuer_bytes = (uint16_t)host_len;
    filled = put_record(&store->key[EDGEFX_KEY_2048], edgefx_kid_2048, edgefx_n_k2048, sizeof edgefx_n_k2048) &&
             put_record(&store->key[EDGEFX_KEY_4096], edgefx_kid_4096, edgefx_n_k4096, sizeof edgefx_n_k4096) &&
             put_record(&store->key[EDGEFX_KEY_LONG], edgefx_kid_long, edgefx_n_k2048, sizeof edgefx_n_k2048);
    store->n_keys = filled ? EDGEFX_KEY_COUNT : 0;
    store->fetched_utc = EDGEFX_FETCHED;
    keys->age_known = 1;
    keys->age_s = EDGEFX_AGE;
}

signin_store *edgefx_keys(void) {
    if (!g_keys_ready) {
        edgefx_fill_store(&g_keys);
        g_keys_ready = true;
    }
    return &g_keys;
}

bool edgefx_put_key(size_t index, const char *kid, const uint8_t *modulus, size_t modulus_len) {
    return index < KEYSET_KEYS_CAP && put_record(&edgefx_keys()->store.key[index], kid, modulus, modulus_len);
}

const edgetoken_config_t *edgefx_config(void) {
    g_config.issuer = edgefx_view(edgefx_issuer);
    g_config.audience = edgefx_view(edgefx_audience);
    return &g_config;
}

edgetoken_verdict_t edgefx_check(core_str_t token, int64_t now_utc) {
    edgetoken_input_t input = {token, edgefx_keys(), edgefx_config(), now_utc};
    memset(&g_work, EDGEFX_CANARY, sizeof g_work);
    memset(&g_result, EDGEFX_CANARY, sizeof g_result);
    return edgetoken_run(&input, g_work.scratch, sizeof g_work.scratch, &g_result);
}

edgetoken_verdict_t edgefx_check_at(edgefx_token_t token, int64_t now_utc) {
    return edgefx_check(edgefx_token(token), now_utc);
}

edgetoken_verdict_t edgefx_check_id(edgefx_token_t token) { return edgefx_check_at(token, EDGEFX_NOW); }

edgetoken_verdict_t edgefx_check_edit(void) { return edgefx_check(edgefx_edited(), EDGEFX_NOW); }

const edgetoken_result_t *edgefx_result(void) { return &g_result; }

uint8_t *edgefx_scratch(void) { return g_work.scratch; }

bool edgefx_all_bytes(const void *bytes, size_t len, uint8_t value) {
    const uint8_t *cursor = bytes;
    for (size_t index = 0; index < len; index++) {
        if (cursor[index] != value) {
            return false;
        }
    }
    return true;
}

bool edgefx_scratch_wiped(void) {
    return edgefx_all_bytes(g_work.scratch, sizeof g_work.scratch, 0) && edgefx_canaries_intact();
}

bool edgefx_canaries_intact(void) { return edgefx_all_bytes(g_work.canary, sizeof g_work.canary, EDGEFX_CANARY); }
