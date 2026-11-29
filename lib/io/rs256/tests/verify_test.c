#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

static _Alignas(16) uint8_t work[RS256_WORK_BYTES];
static uint8_t sig[RS256_MODULUS_MAX_BYTES + 1];

static const vec_sig_t *valid_for(vec_key_id_t key, vec_msg_id_t msg) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        if (vec_valid(index)->key == key && vec_valid(index)->msg == msg) {
            return vec_valid(index);
        }
    }
    return vec_valid(0);
}

static void add_one(uint8_t *bytes, size_t len) {
    size_t index = len;
    while (index > 0) {
        index--;
        bytes[index] = (uint8_t)(bytes[index] + 1U);
        if (bytes[index] != 0) {
            return;
        }
    }
}

static rs256_rc_t verify_jws_with(vec_key_id_t id, const uint8_t *signature, size_t len) {
    rs256_key_t *key = fixture_key(id);
    return fixture_verify(key, vec_msg(VEC_MSG_JWS), signature, len);
}

static void t_every_valid_vector_verifies(ctest_t *t) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        CHECK_EQ_I64(t, fixture_verify_vec(vec_valid(index)), RS256_OK);
    }
}

static void t_every_valid_signature_fails_for_every_other_message(ctest_t *t) {
    size_t index;
    vec_msg_id_t msg;
    for (index = 0; index < vec_valid_count(); index++) {
        const vec_sig_t *vec = vec_valid(index);
        rs256_key_t *key = fixture_key(vec->key);
        for (msg = VEC_MSG_EMPTY; msg < VEC_MSG_COUNT; msg++) {
            rs256_rc_t want = msg == vec->msg ? RS256_OK : RS256_E_BAD;
            CHECK_EQ_I64(t, fixture_verify(key, vec_msg(msg), vec->sig.bytes, vec->sig.len), want);
        }
    }
}

static void t_a_null_message_of_length_zero_is_the_empty_message(ctest_t *t) {
    const vec_sig_t *vec = valid_for(VEC_KEY_2048, VEC_MSG_EMPTY);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    size_t used = 0;
    CHECK_EQ_I64(t, rs256_verify(key, NULL, 0, vec->sig.bytes, vec->sig.len, work, sizeof work, &used), RS256_OK);
    CHECK(t, used > 0);
    CHECK_EQ_I64(t, rs256_verify(key, NULL, 0, vec->sig.bytes, vec->sig.len, work, sizeof work, NULL), RS256_OK);
}

static void t_null_arguments_are_refused_before_the_key_is_looked_at(ctest_t *t) {
    const vec_sig_t *vec = valid_for(VEC_KEY_2048, VEC_MSG_JWS);
    vec_bytes_t msg = vec_msg(VEC_MSG_JWS);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    size_t used = 99;
    memset(key, 0xEE, sizeof *key);
    CHECK_EQ_I64(t, rs256_verify(NULL, msg.bytes, msg.len, vec->sig.bytes, 256, work, sizeof work, &used), RS256_E_ARG);
    CHECK_EQ_U64(t, used, 0);
    used = 99;
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, NULL, 256, work, sizeof work, &used), RS256_E_ARG);
    CHECK_EQ_U64(t, used, 0);
    CHECK_EQ_I64(t, rs256_verify(key, NULL, 1, vec->sig.bytes, 256, work, sizeof work, &used), RS256_E_ARG);
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, 256, NULL, 1, &used), RS256_E_ARG);
    CHECK_EQ_U64(t, used, 0);
}

static void t_a_bad_key_is_refused_before_the_signature_length(ctest_t *t) {
    const vec_sig_t *vec = valid_for(VEC_KEY_2048, VEC_MSG_JWS);
    vec_bytes_t msg = vec_msg(VEC_MSG_JWS);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    size_t used = 99;
    key->n_len = 255;
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, 255, work, sizeof work, &used),
                 RS256_E_KEY);
    CHECK_EQ_U64(t, used, 0);
    key = fixture_key(VEC_KEY_2048);
    key->e = 4;
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, 1, work, sizeof work, &used), RS256_E_KEY);
    key = fixture_key(VEC_KEY_2048);
    key->reserved[0] = 1;
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, 256, work, sizeof work, &used),
                 RS256_E_KEY);
}

static void t_a_signature_one_byte_short_or_long_is_a_length_error(ctest_t *t) {
    vec_key_id_t ids[] = {VEC_KEY_2048, VEC_KEY_3072, VEC_KEY_4096};
    size_t index;
    size_t used = 99;
    for (index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        const vec_sig_t *vec = valid_for(ids[index], VEC_MSG_JWS);
        rs256_key_t *key = fixture_key(ids[index]);
        vec_bytes_t msg = vec_msg(VEC_MSG_JWS);
        memset(sig, 0, sizeof sig);
        memcpy(sig + 1, vec->sig.bytes, vec->sig.len);
        CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, sig, vec->sig.len + 1, work, sizeof work, &used),
                     RS256_E_LENGTH);
        CHECK_EQ_U64(t, used, 0);
        CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, vec->sig.len - 1, work, sizeof work,
                                     &used),
                     RS256_E_LENGTH);
        CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, 0, work, sizeof work, &used),
                     RS256_E_LENGTH);
    }
}

static void t_a_signature_equal_to_or_above_the_modulus_is_bad(ctest_t *t) {
    vec_key_id_t ids[] = {VEC_KEY_2048, VEC_KEY_3072, VEC_KEY_4096, VEC_KEY_2048_E3};
    size_t index;
    for (index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        vec_key_t vec = vec_key(ids[index]);
        memcpy(sig, vec.modulus.bytes, vec.modulus.len);
        CHECK_EQ_I64(t, verify_jws_with(ids[index], sig, vec.modulus.len), RS256_E_BAD);
        add_one(sig, vec.modulus.len);
        CHECK_EQ_I64(t, verify_jws_with(ids[index], sig, vec.modulus.len), RS256_E_BAD);
        memset(sig, 0xFF, vec.modulus.len);
        CHECK_EQ_I64(t, verify_jws_with(ids[index], sig, vec.modulus.len), RS256_E_BAD);
    }
}

static void t_zero_one_and_the_modulus_minus_one_are_bad(ctest_t *t) {
    vec_key_t vec = vec_key(VEC_KEY_2048);
    memset(sig, 0, 256);
    CHECK_EQ_I64(t, verify_jws_with(VEC_KEY_2048, sig, 256), RS256_E_BAD);
    sig[255] = 1;
    CHECK_EQ_I64(t, verify_jws_with(VEC_KEY_2048, sig, 256), RS256_E_BAD);
    memcpy(sig, vec.modulus.bytes, 256);
    sig[255] = (uint8_t)(sig[255] - 1U);
    CHECK_EQ_I64(t, verify_jws_with(VEC_KEY_2048, sig, 256), RS256_E_BAD);
}

static void t_a_signature_under_another_key_of_the_same_size_is_bad(ctest_t *t) {
    const vec_sig_t *by_65537 = valid_for(VEC_KEY_2048, VEC_MSG_JWS);
    const vec_sig_t *by_3 = valid_for(VEC_KEY_2048_E3, VEC_MSG_JWS);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    CHECK_EQ_I64(t, verify_jws_with(VEC_KEY_2048_E3, by_65537->sig.bytes, 256), RS256_E_BAD);
    CHECK_EQ_I64(t, verify_jws_with(VEC_KEY_2048, by_3->sig.bytes, 256), RS256_E_BAD);
    key->e = 3;
    CHECK_EQ_I64(t, fixture_verify(key, vec_msg(VEC_MSG_JWS), by_65537->sig.bytes, 256), RS256_E_BAD);
}

CTEST_SUITE("rs256_verify", {"every_valid_vector_verifies", t_every_valid_vector_verifies},
            {"every_valid_signature_fails_for_every_other_message",
             t_every_valid_signature_fails_for_every_other_message},
            {"a_null_message_of_length_zero_is_the_empty_message", t_a_null_message_of_length_zero_is_the_empty_message},
            {"null_arguments_are_refused_before_the_key_is_looked_at",
             t_null_arguments_are_refused_before_the_key_is_looked_at},
            {"a_bad_key_is_refused_before_the_signature_length", t_a_bad_key_is_refused_before_the_signature_length},
            {"a_signature_one_byte_short_or_long_is_a_length_error",
             t_a_signature_one_byte_short_or_long_is_a_length_error},
            {"a_signature_equal_to_or_above_the_modulus_is_bad", t_a_signature_equal_to_or_above_the_modulus_is_bad},
            {"zero_one_and_the_modulus_minus_one_are_bad", t_zero_one_and_the_modulus_minus_one_are_bad},
            {"a_signature_under_another_key_of_the_same_size_is_bad",
             t_a_signature_under_another_key_of_the_same_size_is_bad})
