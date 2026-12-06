#ifndef RS256_TESTS_VECTORS_H
#define RS256_TESTS_VECTORS_H

#include <stddef.h>
#include <stdint.h>

typedef struct vec_bytes_t {
    const uint8_t *bytes;
    size_t len;
} vec_bytes_t;

typedef struct vec_key_t {
    vec_bytes_t modulus;
    vec_bytes_t exponent;
} vec_key_t;

typedef enum vec_key_id_t { VEC_KEY_2048, VEC_KEY_3072, VEC_KEY_4096, VEC_KEY_2048_E3, VEC_KEY_COUNT } vec_key_id_t;

typedef enum vec_msg_id_t { VEC_MSG_EMPTY, VEC_MSG_ZERO, VEC_MSG_JWS, VEC_MSG_OTHER, VEC_MSG_PATTERN, VEC_MSG_COUNT } vec_msg_id_t;

typedef enum vec_forged_id_t {
    VEC_FORGED_GOOD_BLOCK,
    VEC_FORGED_WRONG_HASH_OID,
    VEC_FORGED_NO_NULL,
    VEC_FORGED_SHORT_PADDING,
    VEC_FORGED_PADDING_BYTE,
    VEC_FORGED_BLOCK_TYPE_2,
    VEC_FORGED_GARBAGE_AFTER_HASH,
    VEC_FORGED_OTHER_MESSAGE_HASH,
    VEC_FORGED_CUBE_ROOT,
    VEC_FORGED_COUNT
} vec_forged_id_t;

typedef struct vec_sig_t {
    vec_key_id_t key;
    vec_msg_id_t msg;
    vec_bytes_t sig;
} vec_sig_t;

vec_key_t vec_key(vec_key_id_t id);

vec_bytes_t vec_msg(vec_msg_id_t id);

size_t vec_valid_count(void);

const vec_sig_t *vec_valid(size_t index);

const vec_sig_t *vec_forged(vec_forged_id_t id);
#endif
