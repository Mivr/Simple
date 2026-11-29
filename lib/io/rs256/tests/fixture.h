#ifndef RS256_TESTS_FIXTURE_H
#define RS256_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/vectors.h"

enum { FIXTURE_CANARY = 0xA5, FIXTURE_CANARY_BYTES = 64 };

rs256_key_t *fixture_key(vec_key_id_t id);

rs256_rc_t fixture_verify(const rs256_key_t *key, vec_bytes_t msg, const uint8_t *sig, size_t sig_len);

rs256_rc_t fixture_verify_vec(const vec_sig_t *vec);

rs256_rc_t fixture_verify_capped(const vec_sig_t *vec, size_t work_offset, size_t work_cap, size_t *work_used);

bool fixture_canary_intact(size_t work_offset, size_t work_cap);
#endif
