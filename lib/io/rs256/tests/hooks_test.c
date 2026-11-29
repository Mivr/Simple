#include <stdint.h>
#include <string.h>

#include "mbedtls/bignum.h"
#include "mbedtls/platform.h"

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

enum { COUNTING_POOL_BYTES = 4096, GROW_LIMBS = 4 };

static _Alignas(16) uint8_t counting_pool[COUNTING_POOL_BYTES];
static size_t counting_pool_used;
static size_t counting_callocs;
static size_t counting_frees;

static void *counting_calloc(size_t count, size_t size) {
    size_t bytes;
    counting_callocs++;
    if (size != 0 && count > COUNTING_POOL_BYTES / size) {
        return NULL;
    }
    bytes = (count * size + 15U) / 16U * 16U;
    if (bytes > COUNTING_POOL_BYTES - counting_pool_used) {
        return NULL;
    }
    counting_pool_used += bytes;
    return memset(counting_pool + counting_pool_used - bytes, 0, bytes);
}

static void counting_free(void *payload) {
    if (payload != NULL) {
        counting_frees++;
    }
}

static void install_counting_hooks(ctest_t *t) {
    counting_pool_used = 0;
    counting_callocs = 0;
    counting_frees = 0;
    CHECK_EQ_I64(t, mbedtls_platform_set_calloc_free(counting_calloc, counting_free), 0);
}

static int grow_fresh_mpi(void) {
    mbedtls_mpi mpi;
    int ret;
    mbedtls_mpi_init(&mpi);
    ret = mbedtls_mpi_grow(&mpi, GROW_LIMBS);
    mbedtls_mpi_free(&mpi);
    return ret;
}

static const vec_sig_t *valid_4096(void) {
    size_t index;
    for (index = 0; index < vec_valid_count(); index++) {
        if (vec_valid(index)->key == VEC_KEY_4096) {
            return vec_valid(index);
        }
    }
    return vec_valid(0);
}

static void t_installed_hooks_are_never_called_by_verify(ctest_t *t) {
    install_counting_hooks(t);
    CHECK_EQ_I64(t, grow_fresh_mpi(), 0);
    CHECK_EQ_U64(t, counting_callocs, 1);
    CHECK_EQ_U64(t, counting_frees, 1);
    install_counting_hooks(t);
    CHECK_EQ_I64(t, fixture_verify_vec(valid_4096()), RS256_OK);
    CHECK_EQ_I64(t, fixture_verify_vec(vec_forged(VEC_FORGED_GARBAGE_AFTER_HASH)), RS256_E_BAD);
    CHECK_EQ_U64(t, counting_callocs, 0);
    CHECK_EQ_U64(t, counting_frees, 0);
}

static void t_after_verify_every_mbedtls_allocation_fails(ctest_t *t) {
    CHECK_EQ_I64(t, fixture_verify_vec(valid_4096()), RS256_OK);
    CHECK_EQ_I64(t, grow_fresh_mpi(), MBEDTLS_ERR_MPI_ALLOC_FAILED);
    CHECK(t, mbedtls_calloc(1, 16) == NULL);
}

static void t_after_every_failure_after_the_hooks_every_allocation_fails(ctest_t *t) {
    size_t used = 0;
    CHECK_EQ_I64(t, fixture_verify_capped(valid_4096(), 0, 1024, &used), RS256_E_MEMORY);
    CHECK_EQ_I64(t, grow_fresh_mpi(), MBEDTLS_ERR_MPI_ALLOC_FAILED);
    CHECK_EQ_I64(t, fixture_verify_vec(vec_forged(VEC_FORGED_BLOCK_TYPE_2)), RS256_E_BAD);
    CHECK_EQ_I64(t, grow_fresh_mpi(), MBEDTLS_ERR_MPI_ALLOC_FAILED);
}

static void t_early_refusals_leave_the_installed_hooks_alone(ctest_t *t) {
    const vec_sig_t *vec = valid_4096();
    rs256_key_t *key = fixture_key(VEC_KEY_4096);
    install_counting_hooks(t);
    CHECK_EQ_I64(t, fixture_verify(key, vec_msg(vec->msg), vec->sig.bytes, vec->sig.len - 1), RS256_E_LENGTH);
    key->e = 2;
    CHECK_EQ_I64(t, fixture_verify(key, vec_msg(vec->msg), vec->sig.bytes, vec->sig.len), RS256_E_KEY);
    CHECK_EQ_I64(t, grow_fresh_mpi(), 0);
    CHECK_EQ_U64(t, counting_callocs, 1);
}

static void t_hooks_installed_after_verify_serve_again(ctest_t *t) {
    CHECK_EQ_I64(t, fixture_verify_vec(valid_4096()), RS256_OK);
    install_counting_hooks(t);
    CHECK_EQ_I64(t, grow_fresh_mpi(), 0);
    CHECK_EQ_U64(t, counting_callocs, 1);
    CHECK_EQ_I64(t, fixture_verify_vec(valid_4096()), RS256_OK);
    CHECK_EQ_U64(t, counting_callocs, 1);
}

CTEST_SUITE("rs256_hooks", {"installed_hooks_are_never_called_by_verify", t_installed_hooks_are_never_called_by_verify},
            {"after_verify_every_mbedtls_allocation_fails", t_after_verify_every_mbedtls_allocation_fails},
            {"after_every_failure_after_the_hooks_every_allocation_fails",
             t_after_every_failure_after_the_hooks_every_allocation_fails},
            {"early_refusals_leave_the_installed_hooks_alone", t_early_refusals_leave_the_installed_hooks_alone},
            {"hooks_installed_after_verify_serve_again", t_hooks_installed_after_verify_serve_again})
