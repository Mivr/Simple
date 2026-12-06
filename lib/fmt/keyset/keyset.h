#ifndef KEYSET_H
#define KEYSET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/io/rs256/rs256.h"

enum {
    KEYSET_KEYS_CAP = 4,
    KEYSET_KID_BYTES = 128,
    KEYSET_HOST_MAX = 253,
    KEYSET_DOC_MAX = 65536,
    KEYSET_STRING_SCRATCH = 1024,
    KEYSET_SCRATCH_BYTES = 2048,
    KEYSET_DEPTH_MAX = 16,
    KEYSET_OP_FETCH = 1,
    KEYSET_ARG_BYTES = 56,
    KEYSET_DONE_ARG_BYTES = 48,
    KEYSET_KEY_RECORD_BYTES = 656
};

typedef enum keyset_doc_rc_t {
    KEYSET_OK = 0,
    KEYSET_E_ARG,
    KEYSET_E_TOO_LARGE,
    KEYSET_E_JSON,
    KEYSET_E_SHAPE,
    KEYSET_E_DUPLICATE_KID,
    KEYSET_E_NO_KEYS
} keyset_doc_rc_t;

typedef enum keyset_outcome_t {
    KEYSET_NET_OK = 0,
    KEYSET_NET_REFUSED,
    KEYSET_NET_UNREACHABLE,
    KEYSET_NET_TIMEOUT,
    KEYSET_NET_BAD_ANSWER,
    KEYSET_NET_TOO_LARGE,
    KEYSET_NET_UNAUTHORIZED,
    KEYSET_NET_LIMITED,
    KEYSET_NET_NOT_CONFIGURED
} keyset_outcome_t;

typedef struct keyset_key_t {
    uint8_t kid_len;
    uint8_t reserved[7];
    char kid[KEYSET_KID_BYTES];
    rs256_key_t key;
} keyset_key_t;

typedef struct keyset_store_t {
    uint32_t n_keys;
    uint32_t reserved;
    int64_t fetched_utc;
    keyset_key_t key[KEYSET_KEYS_CAP];
} keyset_store_t;

typedef struct keyset_session_t {
    keyset_store_t store;
} keyset_session_t;

typedef struct keyset_doc_stats_t {
    uint8_t usable;
    uint8_t skipped;
    uint8_t dropped;
    uint8_t reserved;
} keyset_doc_stats_t;

typedef struct keyset_fetch_arg_t {
    int64_t started_utc;
    uint8_t reserved[KEYSET_ARG_BYTES - 8];
} keyset_fetch_arg_t;

typedef struct keyset_done_t {
    uint8_t n_keys;
    uint8_t n_skipped;
    uint8_t n_dropped;
    uint8_t doc_rc;
    uint8_t reserved[KEYSET_DONE_ARG_BYTES - 4];
} keyset_done_t;

typedef struct keyset_scratch_t {
    void *bytes;
    size_t cap;
} keyset_scratch_t;

typedef struct keyset_config_t {
    void *ctx;
    core_str_t (*get)(void *ctx, core_str_t key);
} keyset_config_t;

typedef struct keyset_request_t {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} keyset_request_t;

typedef struct keyset_wanted_t {
    uint16_t operation;
    uint8_t reserved[6];
    uint8_t arg[KEYSET_ARG_BYTES];
} keyset_wanted_t;

typedef struct keyset_answer_t {
    const keyset_wanted_t *wanted;
    core_str_t body;
    uint16_t http_status;
} keyset_answer_t;

_Static_assert(sizeof(keyset_key_t) == KEYSET_KEY_RECORD_BYTES, "a stored key record is 656 bytes");
_Static_assert(_Alignof(keyset_key_t) == 4, "a stored key record is aligned as its rs256 key");
_Static_assert(offsetof(keyset_key_t, kid_len) == 0, "keyset_key_t: kid_len at 0");
_Static_assert(offsetof(keyset_key_t, reserved) == 1, "keyset_key_t: reserved at 1");
_Static_assert(offsetof(keyset_key_t, kid) == 8, "keyset_key_t: kid at 8");
_Static_assert(offsetof(keyset_key_t, key) == 136, "keyset_key_t: key at 136");
_Static_assert(offsetof(keyset_key_t, key.n_len) == 136, "keyset_key_t: key.n_len at 136");
_Static_assert(offsetof(keyset_key_t, key.reserved) == 138, "keyset_key_t: key.reserved at 138");
_Static_assert(offsetof(keyset_key_t, key.e) == 140, "keyset_key_t: key.e at 140");
_Static_assert(offsetof(keyset_key_t, key.n) == 144, "keyset_key_t: key.n at 144");
_Static_assert(offsetof(keyset_key_t, kid) + KEYSET_KID_BYTES == offsetof(keyset_key_t, key),
               "keyset_key_t: the key starts right after the kid");
_Static_assert(offsetof(keyset_key_t, kid) + KEYSET_KID_BYTES + sizeof(rs256_key_t) == KEYSET_KEY_RECORD_BYTES,
               "keyset_key_t: the fields fill the record with no implicit padding");
_Static_assert(sizeof(keyset_store_t) == 2640, "the key store is 2640 bytes");
_Static_assert(offsetof(keyset_store_t, reserved) == 4, "keyset_store_t: reserved at 4");
_Static_assert(offsetof(keyset_store_t, fetched_utc) == 8, "keyset_store_t: fetched_utc at 8");
_Static_assert(offsetof(keyset_store_t, key) == 16, "keyset_store_t: key at 16");
_Static_assert(sizeof(keyset_session_t) == 2640, "the session is the key store");
_Static_assert(sizeof(keyset_doc_stats_t) == 4, "keyset_doc_stats_t is 4 bytes");
_Static_assert(sizeof(keyset_fetch_arg_t) == KEYSET_ARG_BYTES, "the fetch argument fills the wanted argument");
_Static_assert(sizeof(keyset_done_t) == KEYSET_DONE_ARG_BYTES, "the done argument fills the done bytes");
_Static_assert(sizeof(keyset_wanted_t) == 64, "keyset_wanted_t is 64 bytes");
_Static_assert(offsetof(keyset_wanted_t, arg) == 8, "keyset_wanted_t: arg at 8");
_Static_assert(KEYSET_KID_BYTES <= 255, "kid_len fits a byte");

bool keyset_issuer_host(core_str_t issuer, core_str_t *host);

bool keyset_kid_ok(core_str_t kid);

keyset_doc_rc_t keyset_parse_doc(core_str_t body, keyset_scratch_t scratch, keyset_store_t *out,
                                 keyset_doc_stats_t *stats);

const rs256_key_t *keyset_find(const keyset_store_t *store, core_str_t kid);

const keyset_store_t *keyset_store(const keyset_session_t *session);

bool keyset_build(const keyset_config_t *config, const keyset_wanted_t *wanted, core_buf_t *scratch,
                  keyset_request_t *request);

keyset_outcome_t keyset_parse(keyset_session_t *session, const keyset_answer_t *answer, core_arena_t *arena,
                              uint8_t done_arg[KEYSET_DONE_ARG_BYTES]);
#endif
