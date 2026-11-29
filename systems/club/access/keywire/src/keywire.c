#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/club/access/keywire/keywire.h"

static const char https_prefix[] = "https://";

enum { HTTPS_PREFIX_BYTES = sizeof https_prefix - 1, KID_FIRST_BYTE = 0x21, KID_LAST_BYTE = 0x7E };

static bool host_byte_ok(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

static bool host_edge_ok(char c) { return c != '.' && c != '-'; }

static bool host_name_ok(core_str_t name) {
    if (name.len == 0 || name.len > KEYWIRE_HOST_MAX) {
        return false;
    }
    if (!host_edge_ok(name.ptr[0]) || !host_edge_ok(name.ptr[name.len - 1])) {
        return false;
    }
    for (size_t at = 0; at < name.len; at++) {
        if (!host_byte_ok(name.ptr[at])) {
            return false;
        }
    }
    return true;
}

bool keywire_issuer_host(core_str_t issuer, core_str_t *host) {
    core_str_t name;
    if (host == NULL || (issuer.ptr == NULL && issuer.len > 0)) {
        return false;
    }
    if (!core_str_starts_with(issuer, core_str_from_cstr(https_prefix))) {
        return false;
    }
    name = (core_str_t){issuer.ptr + HTTPS_PREFIX_BYTES, issuer.len - HTTPS_PREFIX_BYTES};
    if (!host_name_ok(name)) {
        return false;
    }
    *host = name;
    return true;
}

bool keywire_kid_ok(core_str_t kid) {
    if (kid.ptr == NULL || kid.len == 0 || kid.len > KEYWIRE_KID_BYTES) {
        return false;
    }
    for (size_t at = 0; at < kid.len; at++) {
        unsigned char c = (unsigned char)kid.ptr[at];
        if (c < KID_FIRST_BYTE || c > KID_LAST_BYTE) {
            return false;
        }
    }
    return true;
}

static bool kid_matches(const keywire_key_t *key, core_str_t kid) {
    return key->kid_len == kid.len && memcmp(key->kid, kid.ptr, kid.len) == 0;
}

const rs256_key_t *keywire_find(const keywire_store_t *store, core_str_t kid) {
    if (store == NULL || store->n_keys > KEYWIRE_KEYS_CAP || kid.ptr == NULL || kid.len == 0) {
        return NULL;
    }
    for (uint32_t at = 0; at < store->n_keys; at++) {
        if (kid_matches(&store->key[at], kid)) {
            return &store->key[at].key;
        }
    }
    return NULL;
}

const keywire_store_t *keywire_store(const void *session) {
    if (session == NULL) {
        return NULL;
    }
    return &((const keywire_session_t *)session)->store;
}
