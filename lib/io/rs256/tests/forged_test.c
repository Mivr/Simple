#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

static void expect_bad(ctest_t *t, vec_forged_id_t id) {
    CHECK_EQ_I64(t, fixture_verify_vec(vec_forged(id)), RS256_E_BAD);
}

static void t_the_hand_built_correct_block_is_the_openssl_signature(ctest_t *t) {
    const vec_sig_t *good = vec_forged(VEC_FORGED_GOOD_BLOCK);
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        const vec_sig_t *vec = vec_valid(index);
        if (vec->key == VEC_KEY_2048 && vec->msg == VEC_MSG_JWS) {
            CHECK_EQ_MEM(t, good->sig.bytes, good->sig.len, vec->sig.bytes, vec->sig.len);
        }
    }
    CHECK_EQ_I64(t, fixture_verify_vec(good), RS256_OK);
}

static void t_a_digest_info_naming_sha224_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_WRONG_HASH_OID);
}

static void t_a_digest_info_without_the_null_parameter_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_NO_NULL);
}

static void t_padding_of_seven_ff_bytes_after_leading_zeros_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_SHORT_PADDING);
}

static void t_one_fe_byte_inside_the_padding_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_PADDING_BYTE);
}

static void t_block_type_2_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_BLOCK_TYPE_2);
}

static void t_garbage_after_the_hash_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_GARBAGE_AFTER_HASH);
}

static void t_a_correct_block_for_another_message_is_bad(ctest_t *t) {
    const vec_sig_t *forged = vec_forged(VEC_FORGED_OTHER_MESSAGE_HASH);
    rs256_key_t *key = fixture_key(forged->key);
    expect_bad(t, VEC_FORGED_OTHER_MESSAGE_HASH);
    CHECK_EQ_I64(t, fixture_verify(key, vec_msg(VEC_MSG_OTHER), forged->sig.bytes, forged->sig.len), RS256_OK);
}

static void t_a_cube_root_forgery_without_the_private_key_is_bad(ctest_t *t) {
    expect_bad(t, VEC_FORGED_CUBE_ROOT);
}

CTEST_SUITE("rs256_forged",
            {"the_hand_built_correct_block_is_the_openssl_signature",
             t_the_hand_built_correct_block_is_the_openssl_signature},
            {"a_digest_info_naming_sha224_is_bad", t_a_digest_info_naming_sha224_is_bad},
            {"a_digest_info_without_the_null_parameter_is_bad", t_a_digest_info_without_the_null_parameter_is_bad},
            {"padding_of_seven_ff_bytes_after_leading_zeros_is_bad",
             t_padding_of_seven_ff_bytes_after_leading_zeros_is_bad},
            {"one_fe_byte_inside_the_padding_is_bad", t_one_fe_byte_inside_the_padding_is_bad},
            {"block_type_2_is_bad", t_block_type_2_is_bad},
            {"garbage_after_the_hash_is_bad", t_garbage_after_the_hash_is_bad},
            {"a_correct_block_for_another_message_is_bad", t_a_correct_block_for_another_message_is_bad},
            {"a_cube_root_forgery_without_the_private_key_is_bad",
             t_a_cube_root_forgery_without_the_private_key_is_bad})
