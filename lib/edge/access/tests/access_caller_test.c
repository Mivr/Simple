#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { ENFORCE = EDGEKIT_MODE_ENFORCE, LOG = EDGEKIT_MODE_LOG, HAS_EXP = 1, HAS_BOTH = 3 };

static edgekit_outcome g_outcome;

static const edgekit_outcome *served(edgekit_token token, edgekit_variant variant, uint8_t mode) {
    edgekit_case item = edgekit_named("post_mcp", token, variant, mode);
    if (!edgekit_run_case(&item, &g_outcome)) {
        memset(&g_outcome, 0, sizeof g_outcome);
    }
    return &g_outcome;
}

static bool text_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static void t_a_person_is_identity_1_with_the_verified_email(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_PERSON, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->returned, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome->check.identity, 1);
    CHECK_EQ_U64(test, outcome->check.verdict, 0);
    CHECK_EQ_U64(test, outcome->check.times, HAS_BOTH);
    CHECK_EQ_I64(test, outcome->check.exp_utc, EDGEKIT_EXP);
    CHECK_EQ_I64(test, outcome->check.nbf_utc, EDGEKIT_NBF);
    CHECK(test, text_is(outcome->email, edgekit_email));
    CHECK_EQ_U64(test, outcome->claim.len, 0);
    CHECK(test, text_is(outcome->kid, edgekit_kid));
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_EMAIL);
    CHECK_EQ_U64(test, served(EDGEKIT_BOTH, EDGEKIT_NORMAL, ENFORCE)->check.identity, 1);
}

static void t_the_readers_service_token_is_identity_2(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_READER, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->check.identity, 2);
    CHECK_EQ_U64(test, outcome->check.times, HAS_EXP);
    CHECK_EQ_I64(test, outcome->check.nbf_utc, 0);
    CHECK_EQ_U64(test, outcome->email.len + outcome->claim.len, 0);
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_SERVICE);
    CHECK(test, text_is(outcome->admission.email, edgekit_reader_email));
}

static void t_another_service_or_no_reader_id_is_identity_3(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_OTHER, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->check.identity, 3);
    CHECK(test, text_is(outcome->admission.refusal, "Refused: this service token is not allowed here."));
    CHECK_EQ_U64(test, served(EDGEKIT_READER, EDGEKIT_NO_READER, ENFORCE)->check.identity, 3);
    CHECK(test, edgekit_build_case(&(edgekit_case){0, EDGEKIT_READER, EDGEKIT_NORMAL, ENFORCE}));
    edgekit_config()->reader_client_id = (core_str_t){NULL, 39};
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.check.identity, 3);
}

static void t_a_reserved_email_is_stored_and_refused_by_the_caller_view(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_RESERVED, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->check.identity, 1);
    CHECK(test, text_is(outcome->email, "Invoice-Reader@service.invalid"));
    CHECK(test, text_is(outcome->admission.refusal, "Refused: this sign-in email is reserved for a service."));
    outcome = served(EDGEKIT_RESERVED, EDGEKIT_NORMAL, LOG);
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_EMAIL);
    CHECK(test, text_is(outcome->admission.email, "Invoice-Reader@service.invalid"));
}

static void t_log_mode_stores_the_checked_email_on_ok_and_the_claim_otherwise(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_PERSON, EDGEKIT_NORMAL, LOG);
    CHECK(test, text_is(outcome->email, edgekit_email));
    CHECK_EQ_U64(test, outcome->claim.len, 0);
    outcome = served(EDGEKIT_PERSON, EDGEKIT_EXPIRED, LOG);
    CHECK_EQ_U64(test, outcome->check.verdict, 14);
    CHECK_EQ_U64(test, outcome->email.len, 0);
    CHECK(test, text_is(outcome->claim, edgekit_email));
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_EMAIL);
    outcome = served(EDGEKIT_PERSON, EDGEKIT_EXPIRED, ENFORCE);
    CHECK_EQ_U64(test, outcome->claim.len + outcome->email.len, 0);
    CHECK(test, text_is(outcome->admission.refusal, "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry."));
    CHECK_EQ_U64(test, served(EDGEKIT_READER, EDGEKIT_NORMAL, LOG)->admission.kind, CALLER_ADMIT_NONE);
}

static void t_without_a_token_nothing_is_checked(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_NONE, EDGEKIT_NORMAL, LOG);
    CHECK_EQ_U64(test, outcome->returned, EDGE_RECEIVED);
    CHECK_EQ_U64(test, outcome->check.present, 0);
    CHECK_EQ_U64(test, outcome->check.checked, 0);
    CHECK_EQ_U64(test, outcome->check.mode, LOG);
    CHECK_EQ_U64(test, outcome->kid.len + outcome->email.len + outcome->claim.len, 0);
    CHECK_EQ_U64(test, outcome->admission.kind, CALLER_ADMIT_NONE);
}

static void t_keys_that_cannot_check_store_the_verdict_and_the_kid(ctest_t *test) {
    const edgekit_outcome *outcome = served(EDGEKIT_UNKNOWN_KID, EDGEKIT_NORMAL, ENFORCE);
    CHECK_EQ_U64(test, outcome->check.verdict, 7);
    CHECK(test, text_is(outcome->kid, "9d22a6b1"));
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_EMPTY_STORE, ENFORCE)->check.verdict, 5);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_FOREIGN_KEYS, ENFORCE)->check.verdict, 5);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_DAY_OLD, ENFORCE)->check.verdict, 5);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_NO_STORE, ENFORCE)->check.verdict, 1);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_WRONG_ISSUER, ENFORCE)->returned, EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.check.verdict, 10);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_WRONG_AUDIENCE, LOG)->check.verdict, 11);
    CHECK_EQ_U64(test, served(EDGEKIT_PERSON, EDGEKIT_NOT_YET, LOG)->check.verdict, 13);
}

CTEST_SUITE("access_caller",
            {"a_person_is_identity_1_with_the_verified_email", t_a_person_is_identity_1_with_the_verified_email},
            {"the_readers_service_token_is_identity_2", t_the_readers_service_token_is_identity_2},
            {"another_service_or_no_reader_id_is_identity_3", t_another_service_or_no_reader_id_is_identity_3},
            {"a_reserved_email_is_stored_and_refused_by_the_caller_view",
             t_a_reserved_email_is_stored_and_refused_by_the_caller_view},
            {"log_mode_stores_the_checked_email_on_ok_and_the_claim_otherwise",
             t_log_mode_stores_the_checked_email_on_ok_and_the_claim_otherwise},
            {"without_a_token_nothing_is_checked", t_without_a_token_nothing_is_checked},
            {"keys_that_cannot_check_store_the_verdict_and_the_kid",
             t_keys_that_cannot_check_store_the_verdict_and_the_kid})
