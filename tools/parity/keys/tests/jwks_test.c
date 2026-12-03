#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/keys/config.h"
#include "tools/parity/keys/jwks.h"
#include "tools/parity/keys/other_jwks.h"
#include "tools/parity/keys/tests/keyfx.h"

static void t_the_jwks_holds_one_rs256_key(ctest_t *test) {
    static keyset_store_t store;
    core_str_t kid = keyfx_setting(keyfx_file(parity_config, parity_config_len), "kid");
    CHECK(test, keyfx_store(&store, keyfx_file(parity_jwks, parity_jwks_len)));
    CHECK_EQ_U64(test, store.n_keys, 1u);
    CHECK_EQ_U64(test, store.key[0].key.n_len, 256u);
    CHECK_EQ_U64(test, store.key[0].key.e, 65537u);
    CHECK(test, core_str_eq((core_str_t){store.key[0].kid, store.key[0].kid_len}, kid));
    CHECK(test, strstr((const char *)parity_jwks, "\"alg\": \"RS256\"") != NULL);
}

static void t_the_second_key_is_another_key_under_another_kid(ctest_t *test) {
    static keyset_store_t main_store;
    static keyset_store_t other_store;
    CHECK(test, keyfx_store(&main_store, keyfx_file(parity_jwks, parity_jwks_len)));
    CHECK(test, keyfx_store(&other_store, keyfx_file(parity_other_jwks, parity_other_jwks_len)));
    CHECK_EQ_U64(test, other_store.n_keys, 1u);
    CHECK(test, memcmp(main_store.key[0].key.n, other_store.key[0].key.n, 256u) != 0);
    CHECK(test, memcmp(main_store.key[0].kid, other_store.key[0].kid, 8u) != 0);
}

CTEST_SUITE("keys_jwks", {"the_jwks_holds_one_rs256_key", t_the_jwks_holds_one_rs256_key},
            {"the_second_key_is_another_key_under_another_kid", t_the_second_key_is_another_key_under_another_kid})
