#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

enum { BYTE_VALUES = 256, KNOWN_REASONS = 4 };

static const char *const verdict_words[KIT_VERDICTS] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static void t_refusal_texts_of_the_directory(ctest_t *test) {
    CHECK_EQ_STR(test, caller_refusal_text(CALLER_BAD_EMAIL), "Refused: the sign-in email cannot be used here.");
    CHECK_EQ_STR(test, caller_refusal_text(CALLER_FULL),
                 "Refused: the caller could not be added to the people list, because it is full.");
    CHECK_EQ_STR(test, caller_refusal_text(CALLER_NOT_ADDED), "Refused: the caller could not be added to the people list.");
}

static void t_reason_zero_is_no_people_list(ctest_t *test) {
    CHECK_EQ_STR(test, caller_refusal_text(0), "Refused: this server has no people list.");
}

static void t_unknown_reason_is_not_added(ctest_t *test) {
    for (unsigned reason = KNOWN_REASONS; reason < BYTE_VALUES; reason++) {
        CHECK_EQ_STR(test, caller_refusal_text((uint8_t)reason), "Refused: the caller could not be added to the people list.");
    }
}

static void t_verdict_words_are_tokencheck_words(ctest_t *test) {
    for (unsigned verdict = 0; verdict < KIT_VERDICTS; verdict++) {
        CHECK_EQ_STR(test, caller_verdict_word((uint8_t)verdict), verdict_words[verdict]);
    }
}

static void t_unknown_verdict_word_is_unknown(ctest_t *test) {
    for (unsigned verdict = KIT_VERDICTS; verdict < BYTE_VALUES; verdict++) {
        CHECK_EQ_STR(test, caller_verdict_word((uint8_t)verdict), "unknown");
    }
}

static void t_admission_texts_are_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, kit_no_caller,
                 "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in "
                 "proxy.");
    CHECK_EQ_U64(test, strlen(kit_no_caller), 107);
    CHECK_EQ_U64(test, strlen(kit_cannot_check), 75);
    CHECK_EQ_U64(test, strlen(kit_expired), 80);
    CHECK_EQ_U64(test, strlen(kit_no_email), 53);
    CHECK_EQ_U64(test, strlen(kit_other_service), 48);
    CHECK_EQ_U64(test, strlen(kit_reserved), 54);
}

CTEST_SUITE("caller_words", {"refusal_texts_of_the_directory", t_refusal_texts_of_the_directory},
            {"reason_zero_is_no_people_list", t_reason_zero_is_no_people_list},
            {"unknown_reason_is_not_added", t_unknown_reason_is_not_added},
            {"verdict_words_are_tokencheck_words", t_verdict_words_are_tokencheck_words},
            {"unknown_verdict_word_is_unknown", t_unknown_verdict_word_is_unknown},
            {"admission_texts_are_pinned", t_admission_texts_are_pinned})
