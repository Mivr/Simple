#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/keys/jwks.h"
#include "tools/parity/keys/other_jwks.h"
#include "tools/parity/keys/tests/keyfx.h"

static keyfx_row_t g_rows[KEYFX_ROWS_MAX];

static bool on_main(const keyfx_row_t *row) {
    return core_str_eq(row->keys, core_str_from_cstr("main"));
}

static void t_every_token_verifies_against_the_jwks(ctest_t *test) {
    static keyset_store_t store;
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    CHECK(test, keyfx_store(&store, keyfx_file(parity_jwks, parity_jwks_len)));
    CHECK(test, count >= 40u);
    for (size_t index = 0; index < count; index++) {
        if (on_main(&g_rows[index])) {
            CHECK_EQ_I64(test, keyfx_verify(&g_rows[index], keyfx_key_by_kid(&g_rows[index], &store)), RS256_OK);
        }
    }
}

static void t_a_second_key_token_fails_the_jwks_and_passes_its_own(ctest_t *test) {
    static keyset_store_t store;
    static keyset_store_t other;
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    size_t seen = 0;
    CHECK(test, keyfx_store(&store, keyfx_file(parity_jwks, parity_jwks_len)));
    CHECK(test, keyfx_store(&other, keyfx_file(parity_other_jwks, parity_other_jwks_len)));
    for (size_t index = 0; index < count; index++) {
        if (on_main(&g_rows[index])) {
            continue;
        }
        seen++;
        CHECK_EQ_I64(test, keyfx_verify(&g_rows[index], &other.key[0].key), RS256_OK);
        CHECK(test, keyfx_verify(&g_rows[index], keyfx_key_by_kid(&g_rows[index], &store)) != RS256_OK);
        CHECK(test, keyfx_verify(&g_rows[index], &store.key[0].key) != RS256_OK);
    }
    CHECK_EQ_U64(test, seen, 2u);
}

static void t_every_token_name_is_unique_and_every_odd_case_is_present(ctest_t *test) {
    static const char *const needed[] = {
        "email_not_an_address", "email_empty",       "email_missing",    "email_254",       "email_255",
        "service_reader",       "service_other",     "service_no_name",  "service_empty_name",
        "expired",              "not_yet_valid",     "second_key_own_kid", "second_key_main_kid",
        "wrong_issuer",         "wrong_audience",    "reader_54",        "reader_55",
    };
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    for (size_t index = 0; index < sizeof needed / sizeof needed[0]; index++) {
        CHECK(test, keyfx_row(g_rows, count, needed[index]) != NULL);
    }
    for (size_t index = 0; index < count; index++) {
        CHECK(test, keyfx_row_by_name(g_rows, index, g_rows[index].name) == NULL);
    }
}

CTEST_SUITE("keys_tokens", {"every_token_verifies_against_the_jwks", t_every_token_verifies_against_the_jwks},
            {"a_second_key_token_fails_the_jwks_and_passes_its_own", t_a_second_key_token_fails_the_jwks_and_passes_its_own},
            {"every_token_name_is_unique_and_every_odd_case_is_present",
             t_every_token_name_is_unique_and_every_odd_case_is_present})
