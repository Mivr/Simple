#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

enum { STRIDE_4096 = 7 };

static uint8_t copy[RS256_MODULUS_MAX_BYTES];

static const vec_sig_t *jws_by(vec_key_id_t key) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        if (vec_valid(index)->key == key && vec_valid(index)->msg == VEC_MSG_JWS) {
            return vec_valid(index);
        }
    }
    return vec_valid(0);
}

static void flip(uint8_t *bytes, size_t bit) {
    bytes[bit / 8] ^= (uint8_t)(1U << (bit % 8));
}

static void flip_signature_bits(ctest_t *t, vec_key_id_t id, size_t stride) {
    const vec_sig_t *vec = jws_by(id);
    rs256_key_t *key = fixture_key(id);
    size_t bit;
    for (bit = 0; bit < vec->sig.len * 8; bit += stride) {
        memcpy(copy, vec->sig.bytes, vec->sig.len);
        flip(copy, bit);
        CHECK_EQ_I64(t, fixture_verify(key, vec_msg(VEC_MSG_JWS), copy, vec->sig.len), RS256_E_BAD);
    }
}

static void t_every_flipped_signature_bit_of_a_2048_bit_key_is_bad(ctest_t *t) {
    flip_signature_bits(t, VEC_KEY_2048, 1);
}

static void t_every_seventh_flipped_signature_bit_of_a_4096_bit_key_is_bad(ctest_t *t) {
    flip_signature_bits(t, VEC_KEY_4096, STRIDE_4096);
}

static void t_every_flipped_message_bit_is_bad(ctest_t *t) {
    const vec_sig_t *vec = jws_by(VEC_KEY_2048);
    vec_bytes_t msg = vec_msg(VEC_MSG_JWS);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    vec_bytes_t changed = {copy, msg.len};
    size_t bit;
    for (bit = 0; bit < msg.len * 8; bit++) {
        memcpy(copy, msg.bytes, msg.len);
        flip(copy, bit);
        CHECK_EQ_I64(t, fixture_verify(key, changed, vec->sig.bytes, vec->sig.len), RS256_E_BAD);
    }
}

static rs256_rc_t verify_with_modulus(const uint8_t *modulus, size_t len, const vec_sig_t *vec) {
    vec_key_t key_vec = vec_key(VEC_KEY_2048);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    rs256_rc_t rc = rs256_key_set(key, modulus, len, key_vec.exponent.bytes, key_vec.exponent.len);
    return rc != RS256_OK ? rc : fixture_verify(key, vec_msg(VEC_MSG_JWS), vec->sig.bytes, vec->sig.len);
}

static void t_every_flipped_modulus_bit_is_bad_or_a_refused_key(ctest_t *t) {
    const vec_sig_t *vec = jws_by(VEC_KEY_2048);
    vec_key_t key_vec = vec_key(VEC_KEY_2048);
    size_t bit;
    for (bit = 0; bit < key_vec.modulus.len * 8; bit++) {
        memcpy(copy, key_vec.modulus.bytes, key_vec.modulus.len);
        flip(copy, bit);
        bool refusable = (copy[key_vec.modulus.len - 1] & 1U) == 0 || copy[0] == 0;
        CHECK_EQ_I64(t, verify_with_modulus(copy, key_vec.modulus.len, vec), refusable ? RS256_E_KEY : RS256_E_BAD);
    }
}

CTEST_SUITE("rs256_flip",
            {"every_flipped_signature_bit_of_a_2048_bit_key_is_bad",
             t_every_flipped_signature_bit_of_a_2048_bit_key_is_bad},
            {"every_seventh_flipped_signature_bit_of_a_4096_bit_key_is_bad",
             t_every_seventh_flipped_signature_bit_of_a_4096_bit_key_is_bad},
            {"every_flipped_message_bit_is_bad", t_every_flipped_message_bit_is_bad},
            {"every_flipped_modulus_bit_is_bad_or_a_refused_key", t_every_flipped_modulus_bit_is_bad_or_a_refused_key})
