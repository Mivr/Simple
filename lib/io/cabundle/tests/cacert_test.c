/* cabundle: the embedded CA bundle is a NUL-terminated PEM slice within its size limit. Public header only. */
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/cabundle/cacert.h"

#define CA_MAX 229376u
#define CA_SIZE 200116u

static void t_length_excludes_the_terminator(ctest_t *t) {
    CHECK_EQ_U64(t, cabundle_cacert_len, CA_SIZE);
    CHECK(t, cabundle_cacert_len > 0);
    CHECK(t, cabundle_cacert_len + 1u <= CA_MAX);
    CHECK(t, cabundle_cacert_len <= CA_MAX);
}

static void t_last_byte_is_nul_and_only_that_one(ctest_t *t) {
    CHECK_EQ_U64(t, cabundle_cacert[cabundle_cacert_len], 0);
    CHECK(t, memchr(cabundle_cacert, 0, cabundle_cacert_len) == NULL);
    CHECK_EQ_U64(t, strlen((const char *)cabundle_cacert), cabundle_cacert_len);
}

static void t_content_is_pem(ctest_t *t) {
    CHECK(t, memcmp(cabundle_cacert, "##", 2) == 0);
    CHECK(t, strstr((const char *)cabundle_cacert, "-----BEGIN CERTIFICATE-----") != NULL);
    CHECK(t, strstr((const char *)cabundle_cacert, "-----END CERTIFICATE-----") != NULL);
}

CTEST_SUITE("cabundle",
    {"length_excludes_the_terminator", t_length_excludes_the_terminator},
    {"last_byte_is_nul_and_only_that_one", t_last_byte_is_nul_and_only_that_one},
    {"content_is_pem", t_content_is_pem})
