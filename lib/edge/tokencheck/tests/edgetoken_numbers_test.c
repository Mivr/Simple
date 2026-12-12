#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/view/caller/caller.h"

enum { VERDICT_COUNT = 16, CLASS_COUNT = 5, CALLER_MODE_LOG_VALUE = 2 };

static const char *const expected_words[VERDICT_COUNT] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static const int expected_classes[VERDICT_COUNT] = {0, 2, 2, 1, 1, 2, 1, 2, 1, 2, 1, 1, 1, 3, 3, 4};

static void t_every_verdict_keeps_its_stored_number(ctest_t *test) {
    CHECK_EQ_I64(test, EDGETOKEN_OK, 0);
    CHECK_EQ_I64(test, EDGETOKEN_E_ARG, 1);
    CHECK_EQ_I64(test, EDGETOKEN_E_CLOCK, 2);
    CHECK_EQ_I64(test, EDGETOKEN_E_SHAPE, 3);
    CHECK_EQ_I64(test, EDGETOKEN_E_ALG, 4);
    CHECK_EQ_I64(test, EDGETOKEN_E_NO_KEYS, 5);
    CHECK_EQ_I64(test, EDGETOKEN_E_KID_BAD, 6);
    CHECK_EQ_I64(test, EDGETOKEN_E_KID_UNKNOWN, 7);
    CHECK_EQ_I64(test, EDGETOKEN_E_SIGNATURE, 8);
    CHECK_EQ_I64(test, EDGETOKEN_E_INTERNAL, 9);
    CHECK_EQ_I64(test, EDGETOKEN_E_ISSUER, 10);
    CHECK_EQ_I64(test, EDGETOKEN_E_AUDIENCE, 11);
    CHECK_EQ_I64(test, EDGETOKEN_E_TIMES, 12);
    CHECK_EQ_I64(test, EDGETOKEN_E_NOT_YET, 13);
    CHECK_EQ_I64(test, EDGETOKEN_E_EXPIRED, 14);
    CHECK_EQ_I64(test, EDGETOKEN_E_EMAIL, 15);
    CHECK_EQ_I64(test, EDGETOKEN_E_EMAIL, HTTP_VERDICT_MAX);
}

static void t_every_class_identity_and_time_bit_keeps_its_stored_number(ctest_t *test) {
    CHECK_EQ_I64(test, EDGETOKEN_PASS, 0);
    CHECK_EQ_I64(test, EDGETOKEN_FORGED, 1);
    CHECK_EQ_I64(test, EDGETOKEN_UNCHECKABLE, 2);
    CHECK_EQ_I64(test, EDGETOKEN_STALE, 3);
    CHECK_EQ_I64(test, EDGETOKEN_NO_EMAIL, 4);
    CHECK_EQ_I64(test, EDGETOKEN_NO_EMAIL, HTTP_VERDICT_CLASS_MAX);
    CHECK_EQ_I64(test, EDGETOKEN_IDENTITY_NONE, 0);
    CHECK_EQ_I64(test, EDGETOKEN_IDENTITY_EMAIL, 1);
    CHECK_EQ_I64(test, EDGETOKEN_IDENTITY_SERVICE, 2);
    CHECK_EQ_I64(test, EDGETOKEN_HAS_EXP, 1);
    CHECK_EQ_I64(test, EDGETOKEN_HAS_NBF, 2);
}

static void t_every_limit_is_todays(ctest_t *test) {
    CHECK_EQ_I64(test, EDGETOKEN_SKEW_S, 60);
    CHECK_EQ_I64(test, EDGETOKEN_KEYS_MAX_AGE_S, 86400);
    CHECK_EQ_I64(test, EDGETOKEN_KEYS_MAX_AGE_S, SIGNIN_KEYS_MAX_AGE_S);
    CHECK_EQ_I64(test, EDGETOKEN_EMAIL_BYTES, 255);
    CHECK_EQ_I64(test, EDGETOKEN_CLIENT_ID_BYTES, 129);
    CHECK_EQ_I64(test, EDGETOKEN_AUDIENCE_MAX, 128);
    CHECK_EQ_I64(test, EDGETOKEN_ISSUER_MAX, 261);
    CHECK_EQ_I64(test, EDGETOKEN_SIGNATURE_MAX, 512);
    CHECK_EQ_I64(test, EDGETOKEN_SCRATCH_BYTES, 37376);
    CHECK_EQ_U64(test, sizeof(edgetoken_result_t), 536);
    CHECK_EQ_U64(test, sizeof((edgetoken_result_t){0}.kid), 129);
}

static void t_every_verdict_has_its_class_by_number(ctest_t *test) {
    for (int verdict = 0; verdict < VERDICT_COUNT; verdict++) {
        CHECK_EQ_I64(test, edgetoken_class((edgetoken_verdict_t)verdict), expected_classes[verdict]);
    }
}

static void t_every_verdict_has_its_word(ctest_t *test) {
    for (int verdict = 0; verdict < VERDICT_COUNT; verdict++) {
        CHECK_EQ_STR(test, edgetoken_word((edgetoken_verdict_t)verdict), expected_words[verdict]);
        CHECK_EQ_STR(test, edgetoken_word((edgetoken_verdict_t)verdict), caller_verdict_word((uint8_t)verdict));
    }
}

static void t_a_value_past_the_last_verdict_is_forged_and_unknown(ctest_t *test) {
    CHECK_EQ_I64(test, edgetoken_class((edgetoken_verdict_t)VERDICT_COUNT), EDGETOKEN_FORGED);
    CHECK_EQ_I64(test, edgetoken_class((edgetoken_verdict_t)1000), EDGETOKEN_FORGED);
    CHECK_EQ_I64(test, edgetoken_class((edgetoken_verdict_t)-1), EDGETOKEN_FORGED);
    CHECK_EQ_STR(test, edgetoken_word((edgetoken_verdict_t)VERDICT_COUNT), "unknown");
    CHECK_EQ_STR(test, edgetoken_word((edgetoken_verdict_t)-1), "unknown");
}

static void t_only_ok_passes(ctest_t *test) {
    size_t passing = 0;
    for (int verdict = 0; verdict <= VERDICT_COUNT; verdict++) {
        passing += edgetoken_class((edgetoken_verdict_t)verdict) == EDGETOKEN_PASS;
    }
    CHECK_EQ_U64(test, passing, 1);
}

static uint8_t admitted_kind(int verdict, int verdict_class) {
    caller_check check = {.present = 1, .checked = 1, .mode = CALLER_MODE_LOG_VALUE, .identity = 1};
    caller_parts parts = {core_str_from_cstr("5c1f0e7a"), core_str_from_cstr("ana@example.org"),
                          core_str_from_cstr("ana@example.org")};
    check.verdict = (uint8_t)verdict;
    check.verdict_class = (uint8_t)verdict_class;
    return caller_admit(&check, &parts, core_str_from_cstr("reader@example.org")).kind;
}

static void t_the_caller_view_accepts_every_verdict_with_its_class(ctest_t *test) {
    for (int verdict = 0; verdict < VERDICT_COUNT; verdict++) {
        int verdict_class = (int)edgetoken_class((edgetoken_verdict_t)verdict);
        CHECK_EQ_I64(test, admitted_kind(verdict, verdict_class), CALLER_ADMIT_EMAIL);
        CHECK_EQ_I64(test, admitted_kind(verdict, (verdict_class + 1) % CLASS_COUNT), CALLER_ADMIT_NONE);
    }
}

CTEST_SUITE("edgetoken_numbers", {"every_verdict_keeps_its_stored_number", t_every_verdict_keeps_its_stored_number},
            {"every_class_identity_and_time_bit_keeps_its_stored_number",
             t_every_class_identity_and_time_bit_keeps_its_stored_number},
            {"every_limit_is_todays", t_every_limit_is_todays},
            {"every_verdict_has_its_class_by_number", t_every_verdict_has_its_class_by_number},
            {"every_verdict_has_its_word", t_every_verdict_has_its_word},
            {"a_value_past_the_last_verdict_is_forged_and_unknown", t_a_value_past_the_last_verdict_is_forged_and_unknown},
            {"only_ok_passes", t_only_ok_passes},
            {"the_caller_view_accepts_every_verdict_with_its_class",
             t_the_caller_view_accepts_every_verdict_with_its_class})
