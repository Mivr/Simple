#ifndef KEYWIRE_H
#define KEYWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/io/rs256/rs256.h"
#include "systems/club/base/kit/kit.h"

enum {
    KEYWIRE_KEYS_CAP = 4,
    KEYWIRE_KID_BYTES = 128,
    KEYWIRE_HOST_MAX = 253,
    KEYWIRE_DOC_MAX = 65536,
    KEYWIRE_STRING_SCRATCH = 1024,
    KEYWIRE_SCRATCH_BYTES = 2048,
    KEYWIRE_DEPTH_MAX = 16,
    KEYWIRE_OP_FETCH = 1
};

typedef enum {
    KEYWIRE_OK = 0,
    KEYWIRE_E_ARG,
    KEYWIRE_E_TOO_LARGE,
    KEYWIRE_E_JSON,
    KEYWIRE_E_SHAPE,
    KEYWIRE_E_DUPLICATE_KID,
    KEYWIRE_E_NO_KEYS
} keywire_doc_rc_t;

typedef struct {
    uint8_t kid_len;
    uint8_t reserved[7];
    char kid[KEYWIRE_KID_BYTES];
    rs256_key_t key;
} keywire_key_t;

typedef struct {
    uint32_t n_keys;
    uint32_t reserved;
    int64_t fetched_utc;
    keywire_key_t key[KEYWIRE_KEYS_CAP];
} keywire_store_t;

typedef struct {
    keywire_store_t store;
} keywire_session_t;

typedef struct {
    uint8_t usable;
    uint8_t skipped;
    uint8_t dropped;
    uint8_t reserved;
} keywire_doc_stats_t;

typedef struct {
    int64_t started_utc;
    uint8_t reserved[CLUB_NET_ARG_BYTES - 8];
} keywire_fetch_arg_t;

typedef struct {
    uint8_t n_keys;
    uint8_t n_skipped;
    uint8_t n_dropped;
    uint8_t doc_rc;
    uint8_t reserved[CLUB_NET_DONE_ARG_BYTES - 4];
} keywire_done_t;

_Static_assert(sizeof(keywire_key_t) == 656, "a stored key is 656 bytes");
_Static_assert(offsetof(keywire_key_t, kid) == 8, "keywire_key_t has no implicit padding");
_Static_assert(offsetof(keywire_key_t, key) == 136, "keywire_key_t has no implicit padding");
_Static_assert(sizeof(keywire_store_t) == 2640, "the key store is 2640 bytes");
_Static_assert(offsetof(keywire_store_t, fetched_utc) == 8, "keywire_store_t has no implicit padding");
_Static_assert(offsetof(keywire_store_t, key) == 16, "keywire_store_t has no implicit padding");
_Static_assert(sizeof(keywire_session_t) == 2640, "the adapter session is the key store");
_Static_assert(sizeof(keywire_doc_stats_t) == 4, "keywire_doc_stats_t is 4 bytes");
_Static_assert(sizeof(keywire_fetch_arg_t) == CLUB_NET_ARG_BYTES, "the fetch argument fills CLUB_NET_WANTED.arg");
_Static_assert(sizeof(keywire_done_t) == CLUB_NET_DONE_ARG_BYTES, "the done argument fills CLUB_NET_DONE.arg");
_Static_assert(KEYWIRE_KID_BYTES <= 255, "kid_len fits a byte");

bool keywire_issuer_host(core_str_t issuer, core_str_t *host);

bool keywire_kid_ok(core_str_t kid);

keywire_doc_rc_t keywire_parse_doc(core_str_t body, void *scratch, size_t scratch_cap, keywire_store_t *out,
                                   keywire_doc_stats_t *stats);

const rs256_key_t *keywire_find(const keywire_store_t *store, core_str_t kid);

const keywire_store_t *keywire_store(const void *session);

bool keywire_build(void *session, const club_config_t *config, const club_slices_t *slices,
                   const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request);

club_net_outcome_t keywire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status,
                                 core_str_t body, core_arena_t *arena, const club_commands_t *out,
                                 uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);
#endif
