#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

enum { BYTE_VALUES = 256 };

static caller_admission admit(caller_check check, const char *email, const char *claim) {
    caller_parts parts = kit_parts(email, claim);
    return caller_admit(&check, &parts, caller_kit_text(kit_service_email));
}

static caller_admission admit_best(caller_check check) {
    return admit(check, kit_person_email, kit_person_email);
}

static void t_null_check_is_no_caller(ctest_t *test) {
    caller_parts parts = kit_parts(kit_person_email, kit_person_email);
    caller_admission admission = caller_admit(NULL, &parts, caller_kit_text(kit_service_email));
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_NONE);
    CHECK(test, caller_kit_is(admission.refusal, kit_no_caller));
}

static void t_null_parts_never_pass(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL);
    caller_admission admission = caller_admit(&check, NULL, caller_kit_text(kit_service_email));
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_REFUSED);
    CHECK(test, caller_kit_is(admission.refusal, kit_no_email));
    check = kit_check(KIT_MODE_LOG, KIT_SIGNATURE, KIT_IDENTITY_NONE);
    admission = caller_admit(&check, NULL, caller_kit_text(kit_service_email));
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_NONE);
}

static void t_unreadable_email_never_passes(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL);
    caller_parts parts = {.email = {NULL, 5}, .claim = {NULL, 5}};
    caller_admission admission = caller_admit(&check, &parts, caller_kit_text(kit_service_email));
    CHECK(test, caller_kit_is(admission.refusal, kit_no_email));
    check = kit_check(KIT_MODE_LOG, KIT_SIGNATURE, KIT_IDENTITY_NONE);
    CHECK_EQ_U64(test, caller_admit(&check, &parts, caller_kit_text(kit_service_email)).kind, CALLER_ADMIT_NONE);
    check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_READER);
    admission = caller_admit(&check, &parts, (core_str_t){NULL, 5});
    CHECK(test, caller_kit_is(admission.refusal, kit_other_service));
}

static void t_unreadable_service_email_never_passes_an_email(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL);
    caller_parts parts = kit_parts(kit_person_email, NULL);
    caller_admission admission = caller_admit(&check, &parts, (core_str_t){NULL, 5});
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_REFUSED);
    CHECK(test, caller_kit_is(admission.refusal, kit_cannot_check));
    admission = caller_admit(&check, &parts, (core_str_t){NULL, 0});
    CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_EMAIL);
}

static void t_checked_other_than_one_is_no_caller(ctest_t *test) {
    for (unsigned value = 0; value < BYTE_VALUES; value++) {
        caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL);
        check.checked = (uint8_t)value;
        CHECK(test, value == 1 || admit_best(check).kind == CALLER_ADMIT_NONE);
        check = kit_check(KIT_MODE_LOG, KIT_OK, KIT_IDENTITY_EMAIL);
        check.present = (uint8_t)value;
        CHECK(test, value == 1 || admit_best(check).kind == CALLER_ADMIT_NONE);
    }
}

static void t_unknown_mode_is_no_caller(ctest_t *test) {
    for (unsigned value = 0; value < BYTE_VALUES; value++) {
        caller_check check = kit_check((uint8_t)value, KIT_OK, KIT_IDENTITY_EMAIL);
        caller_admission admission = admit_best(check);
        if (value == KIT_MODE_ENFORCE || value == KIT_MODE_LOG) {
            CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_EMAIL);
        } else {
            CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_NONE);
            CHECK(test, caller_kit_is(admission.refusal, kit_no_caller));
        }
    }
}

static void t_unknown_verdict_never_passes(ctest_t *test) {
    for (unsigned value = KIT_VERDICTS; value < BYTE_VALUES; value++) {
        for (unsigned class = 0; class < BYTE_VALUES; class++) {
            caller_check check = kit_check(KIT_MODE_ENFORCE, (uint8_t)value, KIT_IDENTITY_EMAIL);
            check.verdict_class = (uint8_t)class;
            caller_admission admission = admit_best(check);
            CHECK(test, admission.kind == (class == KIT_FORGED ? CALLER_ADMIT_FORGED : CALLER_ADMIT_REFUSED));
            check.mode = KIT_MODE_LOG;
            CHECK_EQ_U64(test, admit_best(check).kind, CALLER_ADMIT_NONE);
        }
    }
}

static void t_class_other_than_the_verdicts_never_passes(ctest_t *test) {
    for (unsigned verdict = 0; verdict < KIT_VERDICTS; verdict++) {
        for (unsigned class = 0; class < BYTE_VALUES; class++) {
            caller_check check = kit_check(KIT_MODE_ENFORCE, (uint8_t)verdict, KIT_IDENTITY_EMAIL);
            if (class == check.verdict_class) {
                continue;
            }
            check.verdict_class = (uint8_t)class;
            CHECK(test, caller_kit_is(admit_best(check).refusal, kit_cannot_check));
            check.mode = KIT_MODE_LOG;
            CHECK_EQ_U64(test, admit_best(check).kind, CALLER_ADMIT_NONE);
        }
    }
}

static void t_unknown_identity_never_passes(ctest_t *test) {
    for (unsigned value = KIT_IDENTITY_OTHER + 1u; value < BYTE_VALUES; value++) {
        caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, (uint8_t)value);
        caller_admission admission = admit_best(check);
        CHECK_EQ_U64(test, admission.kind, CALLER_ADMIT_REFUSED);
        CHECK(test, caller_kit_is(admission.refusal, kit_no_email));
        check.mode = KIT_MODE_LOG;
        CHECK_EQ_U64(test, admit_best(check).kind, CALLER_ADMIT_NONE);
        check.verdict = KIT_SIGNATURE;
        check.verdict_class = KIT_FORGED;
        CHECK_EQ_U64(test, admit_best(check).kind, CALLER_ADMIT_NONE);
    }
}

CTEST_SUITE("caller_closed", {"null_check_is_no_caller", t_null_check_is_no_caller},
            {"null_parts_never_pass", t_null_parts_never_pass},
            {"unreadable_email_never_passes", t_unreadable_email_never_passes},
            {"unreadable_service_email_never_passes_an_email", t_unreadable_service_email_never_passes_an_email},
            {"checked_other_than_one_is_no_caller", t_checked_other_than_one_is_no_caller},
            {"unknown_mode_is_no_caller", t_unknown_mode_is_no_caller},
            {"unknown_verdict_never_passes", t_unknown_verdict_never_passes},
            {"class_other_than_the_verdicts_never_passes", t_class_other_than_the_verdicts_never_passes},
            {"unknown_identity_never_passes", t_unknown_identity_never_passes})
