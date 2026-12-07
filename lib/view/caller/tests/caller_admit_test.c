#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

static caller_admission enforce(uint8_t verdict, uint8_t identity, const char *email) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, verdict, identity);
    caller_parts parts = kit_parts(email, NULL);
    return caller_admit(&check, &parts, caller_kit_text(kit_service_email));
}

static caller_admission logged(uint8_t verdict, uint8_t identity, const char *email, const char *claim) {
    caller_check check = kit_check(KIT_MODE_LOG, verdict, identity);
    caller_parts parts = kit_parts(email, claim);
    return caller_admit(&check, &parts, caller_kit_text(kit_service_email));
}

static void expect_refused(ctest_t *test, caller_admission admission, uint8_t kind, const char *text) {
    CHECK_EQ_U64(test, admission.kind, kind);
    CHECK_EQ_U64(test, admission.reader, 0);
    CHECK_EQ_MEM(test, admission.refusal.ptr, admission.refusal.len, text, strlen(text));
    CHECK_EQ_U64(test, admission.email.len, 0);
    CHECK(test, admission.email.ptr != NULL && admission.refusal.ptr != NULL);
}

static void expect_email(ctest_t *test, caller_admission admission, const char *email) {
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_EMAIL);
    CHECK_EQ_U64(test, admission.reader, 0);
    CHECK_EQ_MEM(test, admission.email.ptr, admission.email.len, email, strlen(email));
    CHECK_EQ_U64(test, admission.refusal.len, 0);
}

static void t_no_check_is_no_caller(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL);
    caller_parts parts = kit_parts(kit_person_email, NULL);
    check.checked = 0;
    expect_refused(test, caller_admit(&check, &parts, caller_kit_text(kit_service_email)), CALLER_ADMIT_NONE, kit_no_caller);
    check.present = 0;
    expect_refused(test, caller_admit(&check, &parts, caller_kit_text(kit_service_email)), CALLER_ADMIT_NONE, kit_no_caller);
}

static void t_no_mode_is_no_caller(ctest_t *test) {
    caller_check check = kit_check(0, KIT_OK, KIT_IDENTITY_EMAIL);
    caller_parts parts = kit_parts(kit_person_email, kit_person_email);
    expect_refused(test, caller_admit(&check, &parts, caller_kit_text(kit_service_email)), CALLER_ADMIT_NONE, kit_no_caller);
}

static void t_zeroed_block_is_no_caller(ctest_t *test) {
    caller_check check;
    caller_parts parts = kit_parts(kit_person_email, kit_person_email);
    memset(&check, 0, sizeof check);
    expect_refused(test, caller_admit(&check, &parts, caller_kit_text(kit_service_email)), CALLER_ADMIT_NONE, kit_no_caller);
}

static void t_enforce_ok_email_admits_the_email(ctest_t *test) {
    expect_email(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, kit_person_email), kit_person_email);
    expect_email(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, "Ada@Club.Example"), "Ada@Club.Example");
}

static void t_enforce_ok_reserved_email_is_refused(ctest_t *test) {
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, kit_service_email), CALLER_ADMIT_REFUSED, kit_reserved);
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, "Reader@SERVICE.example"), CALLER_ADMIT_REFUSED,
                   kit_reserved);
}

static void t_enforce_ok_reader_is_the_service(ctest_t *test) {
    caller_admission admission = enforce(KIT_OK, KIT_IDENTITY_READER, NULL);
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_SERVICE);
    CHECK_EQ_U64(test, admission.reader, 1);
    CHECK_EQ_MEM(test, admission.email.ptr, admission.email.len, kit_service_email, strlen(kit_service_email));
    CHECK_EQ_U64(test, admission.refusal.len, 0);
    CHECK_EQ_MEM(test, admission.reserved, sizeof admission.reserved, "\0\0\0\0\0\0", 6);
}

static void t_enforce_ok_reader_without_service_email_is_refused(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_READER);
    caller_parts parts = kit_parts(NULL, NULL);
    expect_refused(test, caller_admit(&check, &parts, caller_kit_text("")), CALLER_ADMIT_REFUSED, kit_other_service);
}

static void t_enforce_ok_other_service_is_refused(ctest_t *test) {
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_OTHER, NULL), CALLER_ADMIT_REFUSED, kit_other_service);
}

static void t_enforce_ok_without_identity_is_refused(ctest_t *test) {
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_NONE, kit_person_email), CALLER_ADMIT_REFUSED, kit_no_email);
}

static void t_enforce_ok_empty_email_is_refused(ctest_t *test) {
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, ""), CALLER_ADMIT_REFUSED, kit_no_email);
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, NULL), CALLER_ADMIT_REFUSED, kit_no_email);
}

static void expect_email_of_254_bytes_passes(ctest_t *test) {
    char email[HTTP_EMAIL_MAX + 2];
    memset(email, 'a', sizeof email - 1u);
    memcpy(email + HTTP_EMAIL_MAX - 12, "@example.org", 12);
    email[HTTP_EMAIL_MAX] = 0;
    expect_email(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, email), email);
}

static void expect_email_of_255_bytes_is_refused(ctest_t *test) {
    char email[HTTP_EMAIL_MAX + 2];
    memset(email, 'a', sizeof email - 1u);
    memcpy(email + HTTP_EMAIL_MAX - 11, "@example.org", 13);
    CHECK_EQ_U64(test, strlen(email), HTTP_EMAIL_MAX + 1);
    expect_refused(test, enforce(KIT_OK, KIT_IDENTITY_EMAIL, email), CALLER_ADMIT_REFUSED, kit_no_email);
}

static void t_enforce_email_of_254_bytes_passes_and_255_is_refused(ctest_t *test) {
    expect_email_of_254_bytes_passes(test);
    expect_email_of_255_bytes_is_refused(test);
}

static void t_enforce_forged_verdicts_are_forged(ctest_t *test) {
    static const uint8_t forged[] = {KIT_SHAPE, KIT_ALG, KIT_KID_BAD, KIT_SIGNATURE, KIT_ISSUER, KIT_AUDIENCE, KIT_TIMES};
    for (size_t place = 0; place < sizeof forged; place++) {
        expect_refused(test, enforce(forged[place], KIT_IDENTITY_NONE, kit_person_email), CALLER_ADMIT_FORGED, "");
    }
}

static void t_enforce_stale_verdicts_are_expired(ctest_t *test) {
    expect_refused(test, enforce(KIT_NOT_YET, KIT_IDENTITY_NONE, NULL), CALLER_ADMIT_REFUSED, kit_expired);
    expect_refused(test, enforce(KIT_EXPIRED, KIT_IDENTITY_NONE, NULL), CALLER_ADMIT_REFUSED, kit_expired);
}

static void t_enforce_email_verdict_is_no_email(ctest_t *test) {
    expect_refused(test, enforce(KIT_EMAIL, KIT_IDENTITY_NONE, NULL), CALLER_ADMIT_REFUSED, kit_no_email);
}

static void t_enforce_uncheckable_verdicts_cannot_check(ctest_t *test) {
    static const uint8_t uncheckable[] = {KIT_ARG, KIT_CLOCK, KIT_NO_KEYS, KIT_KID_UNKNOWN, KIT_INTERNAL};
    for (size_t place = 0; place < sizeof uncheckable; place++) {
        caller_admission admission = enforce(uncheckable[place], KIT_IDENTITY_NONE, NULL);
        expect_refused(test, admission, CALLER_ADMIT_REFUSED, kit_cannot_check);
    }
}

static void t_log_not_ok_admits_the_claim(ctest_t *test) {
    for (uint8_t verdict = KIT_ARG; verdict < KIT_VERDICTS; verdict++) {
        expect_email(test, logged(verdict, KIT_IDENTITY_NONE, NULL, "Bo@Club.Example"), "Bo@Club.Example");
    }
}

static void t_log_ok_admits_the_verified_email(ctest_t *test) {
    expect_email(test, logged(KIT_OK, KIT_IDENTITY_EMAIL, kit_person_email, NULL), kit_person_email);
}

static void t_log_ok_service_is_no_caller(ctest_t *test) {
    expect_refused(test, logged(KIT_OK, KIT_IDENTITY_READER, NULL, NULL), CALLER_ADMIT_NONE, kit_no_caller);
    expect_refused(test, logged(KIT_OK, KIT_IDENTITY_OTHER, NULL, NULL), CALLER_ADMIT_NONE, kit_no_caller);
}

static void t_log_without_claim_is_no_caller(ctest_t *test) {
    expect_refused(test, logged(KIT_SIGNATURE, KIT_IDENTITY_NONE, NULL, NULL), CALLER_ADMIT_NONE, kit_no_caller);
    expect_refused(test, logged(KIT_SIGNATURE, KIT_IDENTITY_NONE, NULL, ""), CALLER_ADMIT_NONE, kit_no_caller);
}

static void expect_claim_of_254_bytes_passes(ctest_t *test) {
    char claim[HTTP_CLAIM_MAX + 2];
    memset(claim, 'b', sizeof claim - 1u);
    claim[HTTP_CLAIM_MAX] = 0;
    expect_email(test, logged(KIT_EXPIRED, KIT_IDENTITY_NONE, NULL, claim), claim);
}

static void expect_claim_of_255_bytes_is_no_caller(ctest_t *test) {
    char claim[HTTP_CLAIM_MAX + 2];
    memset(claim, 'b', sizeof claim - 1u);
    claim[HTTP_CLAIM_MAX + 1] = 0;
    expect_refused(test, logged(KIT_EXPIRED, KIT_IDENTITY_NONE, NULL, claim), CALLER_ADMIT_NONE, kit_no_caller);
}

static void t_log_claim_of_254_bytes_passes_and_255_is_no_caller(ctest_t *test) {
    expect_claim_of_254_bytes_passes(test);
    expect_claim_of_255_bytes_is_no_caller(test);
}

static void t_log_reserved_claim_is_admitted_as_today(ctest_t *test) {
    expect_email(test, logged(KIT_SIGNATURE, KIT_IDENTITY_NONE, NULL, kit_service_email), kit_service_email);
}

CTEST_SUITE("caller_admit", {"no_check_is_no_caller", t_no_check_is_no_caller},
            {"no_mode_is_no_caller", t_no_mode_is_no_caller}, {"zeroed_block_is_no_caller", t_zeroed_block_is_no_caller},
            {"enforce_ok_email_admits_the_email", t_enforce_ok_email_admits_the_email},
            {"enforce_ok_reserved_email_is_refused", t_enforce_ok_reserved_email_is_refused},
            {"enforce_ok_reader_is_the_service", t_enforce_ok_reader_is_the_service},
            {"enforce_ok_reader_without_service_email_is_refused", t_enforce_ok_reader_without_service_email_is_refused},
            {"enforce_ok_other_service_is_refused", t_enforce_ok_other_service_is_refused},
            {"enforce_ok_without_identity_is_refused", t_enforce_ok_without_identity_is_refused},
            {"enforce_ok_empty_email_is_refused", t_enforce_ok_empty_email_is_refused},
            {"enforce_email_of_254_bytes_passes_and_255_is_refused", t_enforce_email_of_254_bytes_passes_and_255_is_refused},
            {"enforce_forged_verdicts_are_forged", t_enforce_forged_verdicts_are_forged},
            {"enforce_stale_verdicts_are_expired", t_enforce_stale_verdicts_are_expired},
            {"enforce_email_verdict_is_no_email", t_enforce_email_verdict_is_no_email},
            {"enforce_uncheckable_verdicts_cannot_check", t_enforce_uncheckable_verdicts_cannot_check},
            {"log_not_ok_admits_the_claim", t_log_not_ok_admits_the_claim},
            {"log_ok_admits_the_verified_email", t_log_ok_admits_the_verified_email},
            {"log_ok_service_is_no_caller", t_log_ok_service_is_no_caller},
            {"log_without_claim_is_no_caller", t_log_without_claim_is_no_caller},
            {"log_claim_of_254_bytes_passes_and_255_is_no_caller", t_log_claim_of_254_bytes_passes_and_255_is_no_caller},
            {"log_reserved_claim_is_admitted_as_today", t_log_reserved_claim_is_admitted_as_today})
