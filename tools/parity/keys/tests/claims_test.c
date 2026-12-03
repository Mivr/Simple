#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/keys/config.h"
#include "tools/parity/keys/tests/keyfx.h"

static keyfx_row_t g_rows[KEYFX_ROWS_MAX];

static core_str_t setting(const char *name) {
    return keyfx_setting(keyfx_file(parity_config, parity_config_len), name);
}

static const keyfx_row_t *token(const char *name) {
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    return keyfx_row(g_rows, count, name);
}

static bool claim_is(const char *name, const char *claim, core_str_t expected) {
    core_str_t found = keyfx_claim(token(name), claim);
    return found.ptr != NULL && core_str_eq(found, expected);
}

static bool claim_absent(const char *name, const char *claim) {
    return token(name) != NULL && keyfx_claim(token(name), claim).ptr == NULL;
}

static void t_an_email_claim_that_is_not_usable_is_as_the_name_says(ctest_t *test) {
    core_str_t found = keyfx_claim(token("email_not_an_address"), "email");
    CHECK(test, claim_is("email_empty", "email", core_str_from_cstr("")));
    CHECK(test, claim_is("email_not_an_address", "email", core_str_from_cstr("not-an-address")));
    CHECK(test, claim_absent("email_missing", "email"));
    CHECK(test, claim_absent("email_not_a_string", "email"));
    CHECK(test, found.ptr != NULL && memchr(found.ptr, '@', found.len) == NULL);
}

static void t_the_service_tokens_name_the_reader_or_not(ctest_t *test) {
    CHECK(test, claim_absent("service_reader", "email"));
    CHECK(test, claim_is("service_reader", "common_name", setting("reader_client_id")));
    CHECK(test, claim_absent("service_other", "email"));
    CHECK(test, !claim_is("service_other", "common_name", setting("reader_client_id")));
    CHECK(test, claim_absent("service_no_name", "common_name"));
    CHECK(test, claim_is("service_empty_name", "common_name", core_str_from_cstr("")));
    CHECK(test, claim_is("email_and_client", "common_name", setting("reader_client_id")));
}

static void t_the_issuer_and_audience_are_right_but_in_the_two_wrong_tokens(ctest_t *test) {
    CHECK(test, claim_is("caller01", "iss", setting("issuer")));
    CHECK(test, claim_is("second_key_own_kid", "iss", setting("issuer")));
    CHECK(test, !claim_is("wrong_issuer", "iss", setting("issuer")));
    CHECK(test, keyfx_has_audience(token("caller01"), setting("audience")));
    CHECK(test, keyfx_has_audience(token("wrong_issuer"), setting("audience")));
    CHECK(test, !keyfx_has_audience(token("wrong_audience"), setting("audience")));
    CHECK(test, claim_is("wrong_audience", "iss", setting("issuer")));
}

CTEST_SUITE("keys_claims",
            {"an_email_claim_that_is_not_usable_is_as_the_name_says", t_an_email_claim_that_is_not_usable_is_as_the_name_says},
            {"the_service_tokens_name_the_reader_or_not", t_the_service_tokens_name_the_reader_or_not},
            {"the_issuer_and_audience_are_right_but_in_the_two_wrong_tokens",
             t_the_issuer_and_audience_are_right_but_in_the_two_wrong_tokens})
