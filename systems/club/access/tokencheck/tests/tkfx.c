#include <string.h>

#include "systems/club/access/tokencheck/tests/tkfx.h"

enum { GROUP_BYTES = 3, SEXTET_BITS = 6, SEXTET_MASK = 0x3F, BYTE_BITS = 8, EXPONENT_BYTES = 3 };

const char tkfx_issuer[] = "https://club-team.example.net";
const char tkfx_audience[] = "0f1e2d3c4b5a69788796a5b4c3d2e1f0";
const char tkfx_email[] = "ana@example.org";
const char tkfx_client_id[] = "4c3b2a19f8e7d6c5b4a3928170f6e5d4.access";
const char tkfx_kid_2048[] = "5c1f0e7a";
const char tkfx_kid_4096[] = "9d22a6b1";
const char tkfx_kid_long[] = "k0xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx-~!#"
                             "k0xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx-~!#";

static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const uint8_t exponent_65537[EXPONENT_BYTES] = {0x01, 0x00, 0x01};

static keywire_store_t g_keys;
static bool g_keys_ready;
static tokencheck_config_t g_config;
static tokencheck_result_t g_result;
static struct {
    _Alignas(16) uint8_t scratch[TOKENCHECK_SCRATCH_BYTES];
    uint8_t canary[TKFX_CANARY_BYTES];
} g_work;
static char g_edit[TKFX_EDIT_ROOM];
static size_t g_edit_len;
static char g_tail[TKFX_EDIT_ROOM];
static char g_encoded[TKFX_EDIT_ROOM];

core_str_t tkfx_view(const char *text) { return core_str_from_cstr(text); }

core_str_t tkfx_token(tkfx_token_t id) { return tkfx_view(tkfx_text(id)); }

static bool put_key(size_t at, const char *kid, const uint8_t *n, size_t n_len) {
    keywire_key_t *key = &g_keys.key[at];
    size_t kid_len = strlen(kid);
    memset(key, 0, sizeof *key);
    memcpy(key->kid, kid, kid_len);
    key->kid_len = (uint8_t)kid_len;
    return rs256_key_set(&key->key, n, n_len, exponent_65537, EXPONENT_BYTES) == RS256_OK;
}

keywire_store_t *tkfx_keys(void) {
    if (!g_keys_ready) {
        memset(&g_keys, 0, sizeof g_keys);
        g_keys_ready = put_key(TKFX_KEY_2048, tkfx_kid_2048, tkfx_n_k2048, sizeof tkfx_n_k2048) &&
                       put_key(TKFX_KEY_4096, tkfx_kid_4096, tkfx_n_k4096, sizeof tkfx_n_k4096) &&
                       put_key(TKFX_KEY_LONG, tkfx_kid_long, tkfx_n_k2048, sizeof tkfx_n_k2048);
        g_keys.n_keys = TKFX_KEY_LONG + 1;
        g_keys.fetched_utc = TKFX_FETCHED;
    }
    return &g_keys;
}

bool tkfx_put_key(size_t at, const char *kid, const uint8_t *n, size_t n_len) {
    return tkfx_keys() == &g_keys && put_key(at, kid, n, n_len);
}

const tokencheck_config_t *tkfx_config(void) {
    g_config.issuer = tkfx_view(tkfx_issuer);
    g_config.audience = tkfx_view(tkfx_audience);
    return &g_config;
}

tokencheck_verdict_t tkfx_check(core_str_t token, int64_t now_utc) {
    memset(&g_work, TKFX_CANARY, sizeof g_work);
    memset(&g_result, TKFX_CANARY, sizeof g_result);
    return tokencheck_run(token, tkfx_keys(), now_utc, tkfx_config(), g_work.scratch, sizeof g_work.scratch,
                          &g_result);
}

tokencheck_verdict_t tkfx_check_at(tkfx_token_t id, int64_t now_utc) { return tkfx_check(tkfx_token(id), now_utc); }

tokencheck_verdict_t tkfx_check_id(tkfx_token_t id) { return tkfx_check_at(id, TKFX_NOW); }

tokencheck_verdict_t tkfx_check_edit(void) { return tkfx_check(tkfx_edited(), TKFX_NOW); }

const tokencheck_result_t *tkfx_result(void) { return &g_result; }

uint8_t *tkfx_scratch(void) { return g_work.scratch; }

bool tkfx_scratch_wiped(void) {
    for (size_t at = 0; at < sizeof g_work.scratch; at++) {
        if (g_work.scratch[at] != 0) {
            return false;
        }
    }
    return tkfx_canaries_intact();
}

bool tkfx_canaries_intact(void) {
    for (size_t at = 0; at < TKFX_CANARY_BYTES; at++) {
        if (g_work.canary[at] != TKFX_CANARY) {
            return false;
        }
    }
    return true;
}

void tkfx_begin(tkfx_token_t id) {
    core_str_t token = tkfx_token(id);
    memcpy(g_edit, token.ptr, token.len);
    g_edit_len = token.len;
}

core_str_t tkfx_edited(void) { return (core_str_t){g_edit, g_edit_len}; }

static size_t dot_after(core_str_t text, size_t from) {
    for (size_t at = from; at < text.len; at++) {
        if (text.ptr[at] == '.') {
            return at;
        }
    }
    return text.len;
}

static core_str_t segment_of(core_str_t text, tkfx_segment_t segment) {
    size_t first = dot_after(text, 0);
    size_t second = dot_after(text, first + 1);
    if (segment == TKFX_HEADER) {
        return (core_str_t){text.ptr, first};
    }
    if (segment == TKFX_PAYLOAD) {
        return (core_str_t){text.ptr + first + 1, second - first - 1};
    }
    return (core_str_t){text.ptr + second + 1, text.len - second - 1};
}

core_str_t tkfx_segment(tkfx_token_t id, tkfx_segment_t segment) { return segment_of(tkfx_token(id), segment); }

void tkfx_append(core_str_t text) {
    size_t room = sizeof g_edit - g_edit_len;
    size_t n = text.len < room ? text.len : room;
    memcpy(g_edit + g_edit_len, text.ptr, n);
    g_edit_len += n;
}

void tkfx_set_byte(size_t at, char c) {
    if (at < g_edit_len) {
        g_edit[at] = c;
    }
}

void tkfx_truncate(size_t len) { g_edit_len = len < g_edit_len ? len : g_edit_len; }

void tkfx_replace(tkfx_segment_t segment, core_str_t text) {
    core_str_t old = segment_of(tkfx_edited(), segment);
    size_t start = (size_t)(old.ptr - g_edit);
    size_t tail = g_edit_len - start - old.len;
    memcpy(g_tail, old.ptr + old.len, tail);
    g_edit_len = start;
    tkfx_append(text);
    tkfx_append((core_str_t){g_tail, tail});
}

static void put_group(char *dst, size_t *len, const uint8_t *bytes, size_t n) {
    uint32_t bits = 0;
    for (size_t at = 0; at < GROUP_BYTES; at++) {
        bits = (bits << BYTE_BITS) | (at < n ? bytes[at] : 0u);
    }
    for (size_t at = 0; at < n + 1; at++) {
        size_t shift = (GROUP_BYTES * BYTE_BITS) - SEXTET_BITS * (at + 1);
        dst[(*len)++] = url_alphabet[(bits >> shift) & SEXTET_MASK];
    }
}

static core_str_t encoded(const uint8_t *raw, size_t len) {
    size_t out = 0;
    for (size_t at = 0; at < len && out + GROUP_BYTES + 1 <= sizeof g_encoded; at += GROUP_BYTES) {
        put_group(g_encoded, &out, raw + at, len - at < GROUP_BYTES ? len - at : GROUP_BYTES);
    }
    return (core_str_t){g_encoded, out};
}

void tkfx_replace_raw(tkfx_segment_t segment, const uint8_t *raw, size_t len) {
    tkfx_replace(segment, encoded(raw, len));
}

void tkfx_build(const char *header, const char *payload, const uint8_t *sig, size_t sig_len) {
    g_edit_len = 0;
    tkfx_append(encoded((const uint8_t *)header, strlen(header)));
    tkfx_append(tkfx_view("."));
    tkfx_append(encoded((const uint8_t *)payload, strlen(payload)));
    tkfx_append(tkfx_view("."));
    tkfx_append(encoded(sig, sig_len));
}
