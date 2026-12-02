#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"

static const char https_prefix[] = "https://";

enum { HTTPS_PREFIX_BYTES = sizeof https_prefix - 1, KID_FIRST_BYTE = 0x21, KID_LAST_BYTE = 0x7E };

static bool host_byte_ok(char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '.' || byte == '-';
}

static bool host_edge_ok(char byte) { return byte != '.' && byte != '-'; }

static bool host_name_ok(core_str_t name) {
    if (name.len == 0 || name.len > KEYSET_HOST_MAX) {
        return false;
    }
    if (!host_edge_ok(name.ptr[0]) || !host_edge_ok(name.ptr[name.len - 1])) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        if (!host_byte_ok(name.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool keyset_issuer_host(core_str_t issuer, core_str_t *host) {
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

bool keyset_kid_ok(core_str_t kid) {
    if (kid.ptr == NULL || kid.len == 0 || kid.len > KEYSET_KID_BYTES) {
        return false;
    }
    for (size_t index = 0; index < kid.len; index++) {
        unsigned char byte = (unsigned char)kid.ptr[index];
        if (byte < KID_FIRST_BYTE || byte > KID_LAST_BYTE) {
            return false;
        }
    }
    return true;
}

static bool kid_len_in_bounds(const keyset_key_t *key) { return key->kid_len <= KEYSET_KID_BYTES; }

static bool modulus_len_in_bounds(const keyset_key_t *key) { return key->key.n_len <= RS256_MODULUS_MAX_BYTES; }

static bool kid_matches(const keyset_key_t *key, core_str_t kid) {
    return kid_len_in_bounds(key) && key->kid_len == kid.len && memcmp(key->kid, kid.ptr, kid.len) == 0 &&
           modulus_len_in_bounds(key);
}

const rs256_key_t *keyset_find(const keyset_store_t *store, core_str_t kid) {
    if (store == NULL || store->n_keys > KEYSET_KEYS_CAP || kid.ptr == NULL || kid.len == 0) {
        return NULL;
    }
    for (uint32_t index = 0; index < store->n_keys; index++) {
        if (kid_matches(&store->key[index], kid)) {
            return &store->key[index].key;
        }
    }
    return NULL;
}

const keyset_store_t *keyset_store(const keyset_session_t *session) {
    if (session == NULL) {
        return NULL;
    }
    return &session->store;
}
