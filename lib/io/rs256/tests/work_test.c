#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

enum { PEAK_4096_LIMIT = 16384, TOO_SMALL_FOR_4096 = 1024, TIMED_CALLS = 200 };

static const vec_sig_t *jws_by(vec_key_id_t key) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        if (vec_valid(index)->key == key && vec_valid(index)->msg == VEC_MSG_JWS) {
            return vec_valid(index);
        }
    }
    return vec_valid(0);
}

static size_t need_of(ctest_t *t, const vec_sig_t *vec) {
    size_t used = 0;
    CHECK_EQ_I64(t, fixture_verify_capped(vec, 0, RS256_WORK_BYTES, &used), RS256_OK);
    CHECK(t, fixture_canary_intact(0, RS256_WORK_BYTES));
    return used;
}

static void expect_exact_need(ctest_t *t, vec_key_id_t id) {
    const vec_sig_t *vec = jws_by(id);
    size_t need = need_of(t, vec);
    size_t used = 0;
    CHECK(t, need > 0 && need <= RS256_WORK_BYTES);
    CHECK_EQ_I64(t, fixture_verify_capped(vec, 0, need, &used), RS256_OK);
    CHECK_EQ_U64(t, used, need);
    CHECK(t, fixture_canary_intact(0, need));
    CHECK_EQ_I64(t, fixture_verify_capped(vec, 0, need - 1, &used), RS256_E_MEMORY);
    CHECK(t, used <= need - 1);
    CHECK(t, fixture_canary_intact(0, need - 1));
}

static void t_the_exact_need_works_and_one_byte_less_is_a_memory_error(ctest_t *t) {
    expect_exact_need(t, VEC_KEY_2048);
    expect_exact_need(t, VEC_KEY_3072);
    expect_exact_need(t, VEC_KEY_4096);
    expect_exact_need(t, VEC_KEY_2048_E3);
}

static void t_a_4096_bit_key_needs_at_most_16384_bytes(ctest_t *t) {
    size_t need_2048 = need_of(t, jws_by(VEC_KEY_2048));
    size_t need_4096 = need_of(t, jws_by(VEC_KEY_4096));
    CHECK(t, need_4096 <= PEAK_4096_LIMIT);
    CHECK(t, need_2048 < need_4096);
    fprintf(stderr, "work need: 2048 %zu, 3072 %zu, 4096 %zu bytes\n", need_2048, need_of(t, jws_by(VEC_KEY_3072)),
            need_4096);
}

static void t_the_need_depends_only_on_the_key_size(ctest_t *t) {
    size_t need_2048 = need_of(t, jws_by(VEC_KEY_2048));
    size_t need_4096 = need_of(t, jws_by(VEC_KEY_4096));
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        const vec_sig_t *vec = vec_valid(index);
        if (vec->key == VEC_KEY_2048) {
            CHECK_EQ_U64(t, need_of(t, vec), need_2048);
        }
        if (vec->key == VEC_KEY_4096) {
            CHECK_EQ_U64(t, need_of(t, vec), need_4096);
        }
    }
}

static void t_1024_bytes_for_a_4096_bit_key_is_a_memory_error(ctest_t *t) {
    size_t used = 0;
    CHECK_EQ_I64(t, fixture_verify_capped(jws_by(VEC_KEY_4096), 0, TOO_SMALL_FOR_4096, &used), RS256_E_MEMORY);
    CHECK(t, used <= TOO_SMALL_FOR_4096);
    CHECK(t, fixture_canary_intact(0, TOO_SMALL_FOR_4096));
}

static void t_no_work_memory_is_a_memory_error(ctest_t *t) {
    const vec_sig_t *vec = jws_by(VEC_KEY_2048);
    rs256_key_t *key = fixture_key(VEC_KEY_2048);
    vec_bytes_t msg = vec_msg(VEC_MSG_JWS);
    uint8_t one = 0;
    size_t used = 99;
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, vec->sig.len, NULL, 0, &used),
                 RS256_E_MEMORY);
    CHECK_EQ_U64(t, used, 0);
    CHECK_EQ_I64(t, rs256_verify(key, msg.bytes, msg.len, vec->sig.bytes, vec->sig.len, &one, 0, &used),
                 RS256_E_MEMORY);
    CHECK_EQ_U64(t, used, 0);
}

static void t_an_unaligned_work_buffer_loses_only_its_skew(ctest_t *t) {
    const vec_sig_t *vec = jws_by(VEC_KEY_4096);
    size_t need = need_of(t, vec);
    size_t offset;
    for (offset = 1; offset < 16; offset++) {
        size_t used = 0;
        CHECK_EQ_I64(t, fixture_verify_capped(vec, offset, need + 16 - offset, &used), RS256_OK);
        CHECK_EQ_U64(t, used, need + 16 - offset);
        CHECK(t, fixture_canary_intact(offset, need + 16 - offset));
        CHECK_EQ_I64(t, fixture_verify_capped(vec, offset, need + 15 - offset, &used), RS256_E_MEMORY);
        CHECK(t, fixture_canary_intact(offset, need + 15 - offset));
    }
}

static double milliseconds_per_call(ctest_t *t, vec_key_id_t id) {
    const vec_sig_t *vec = jws_by(id);
    struct timespec start;
    struct timespec end;
    size_t call;
    CHECK_EQ_I64(t, timespec_get(&start, TIME_UTC), TIME_UTC);
    for (call = 0; call < TIMED_CALLS; call++) {
        CHECK_EQ_I64(t, fixture_verify_vec(vec), RS256_OK);
    }
    CHECK_EQ_I64(t, timespec_get(&end, TIME_UTC), TIME_UTC);
    return ((double)(end.tv_sec - start.tv_sec) * 1e3 + (double)(end.tv_nsec - start.tv_nsec) / 1e6) / (double)TIMED_CALLS;
}

static void t_two_hundred_calls_per_key_size_verify(ctest_t *t) {
    double ms_2048 = milliseconds_per_call(t, VEC_KEY_2048);
    double ms_4096 = milliseconds_per_call(t, VEC_KEY_4096);
    fprintf(stderr, "verify time: 2048 %.4f ms, 4096 %.4f ms per call\n", ms_2048, ms_4096);
}

CTEST_SUITE("rs256_work",
            {"the_exact_need_works_and_one_byte_less_is_a_memory_error",
             t_the_exact_need_works_and_one_byte_less_is_a_memory_error},
            {"a_4096_bit_key_needs_at_most_16384_bytes", t_a_4096_bit_key_needs_at_most_16384_bytes},
            {"the_need_depends_only_on_the_key_size", t_the_need_depends_only_on_the_key_size},
            {"1024_bytes_for_a_4096_bit_key_is_a_memory_error", t_1024_bytes_for_a_4096_bit_key_is_a_memory_error},
            {"no_work_memory_is_a_memory_error", t_no_work_memory_is_a_memory_error},
            {"an_unaligned_work_buffer_loses_only_its_skew", t_an_unaligned_work_buffer_loses_only_its_skew},
            {"two_hundred_calls_per_key_size_verify", t_two_hundred_calls_per_key_size_verify})
