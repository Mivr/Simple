#include "lib/io/rs256/tests/fixture.h"

#include <string.h>

enum { WORK_SLACK = 16 };

static rs256_key_t keys[VEC_KEY_COUNT];
static _Alignas(16) uint8_t work_buffer[RS256_WORK_BYTES + WORK_SLACK + FIXTURE_CANARY_BYTES];

rs256_key_t *fixture_key(vec_key_id_t id) {
    rs256_key_t *key = &keys[id];
    vec_key_t vec = vec_key(id);
    memset(key, 0, sizeof *key);
    if (rs256_key_set(key, vec.modulus.bytes, vec.modulus.len, vec.exponent.bytes, vec.exponent.len) != RS256_OK) {
        memset(key, 0, sizeof *key);
    }
    return key;
}

rs256_rc_t fixture_verify(const rs256_key_t *key, vec_bytes_t msg, const uint8_t *sig, size_t sig_len) {
    size_t work_used = 0;
    return rs256_verify(key, msg.bytes, msg.len, sig, sig_len, work_buffer, RS256_WORK_BYTES, &work_used);
}

rs256_rc_t fixture_verify_vec(const vec_sig_t *vec) {
    return fixture_verify(fixture_key(vec->key), vec_msg(vec->msg), vec->sig.bytes, vec->sig.len);
}

rs256_rc_t fixture_verify_capped(const vec_sig_t *vec, size_t work_offset, size_t work_cap, size_t *work_used) {
    rs256_key_t *key = fixture_key(vec->key);
    vec_bytes_t msg = vec_msg(vec->msg);
    if (work_offset + work_cap + FIXTURE_CANARY_BYTES > sizeof work_buffer) {
        return RS256_E_ARG;
    }
    memset(work_buffer, 0, sizeof work_buffer);
    memset(work_buffer + work_offset + work_cap, FIXTURE_CANARY, FIXTURE_CANARY_BYTES);
    return rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, vec->sig.len, work_buffer + work_offset, work_cap,
                        work_used);
}

bool fixture_canary_intact(size_t work_offset, size_t work_cap) {
    const uint8_t *canary = work_buffer + work_offset + work_cap;
    size_t index;
    for (index = 0; index < FIXTURE_CANARY_BYTES; index++) {
        if (canary[index] != FIXTURE_CANARY) {
            return false;
        }
    }
    return true;
}
