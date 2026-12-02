#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/view/caller/src/caller_internal.h"

static const char empty_text[] = "";
static const char unknown_word[] = "unknown";
static const char no_people_text[] = "Refused: this server has no people list.";
static const char bad_email_text[] = "Refused: the sign-in email cannot be used here.";
static const char list_full_text[] = "Refused: the caller could not be added to the people list, because it is full.";
static const char not_added_text[] = "Refused: the caller could not be added to the people list.";

static const char *const verdict_words[CALLER_VERDICTS] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static const uint8_t verdict_classes[CALLER_VERDICTS] = {
    CALLER_CLASS_PASS,        CALLER_CLASS_UNCHECKABLE, CALLER_CLASS_UNCHECKABLE, CALLER_CLASS_FORGED,
    CALLER_CLASS_FORGED,      CALLER_CLASS_UNCHECKABLE, CALLER_CLASS_FORGED,      CALLER_CLASS_UNCHECKABLE,
    CALLER_CLASS_FORGED,      CALLER_CLASS_UNCHECKABLE, CALLER_CLASS_FORGED,      CALLER_CLASS_FORGED,
    CALLER_CLASS_FORGED,      CALLER_CLASS_STALE,       CALLER_CLASS_STALE,       CALLER_CLASS_NO_EMAIL,
};

uint8_t caller_class_of_verdict(uint8_t verdict) {
    return verdict < CALLER_VERDICTS ? verdict_classes[verdict] : CALLER_CLASS_FORGED;
}

bool caller_text_readable(core_str_t text) {
    return text.len == 0 || text.ptr != NULL;
}

core_str_t caller_empty(void) {
    return (core_str_t){empty_text, 0};
}

const char *caller_verdict_word(uint8_t verdict) {
    return verdict < CALLER_VERDICTS ? verdict_words[verdict] : unknown_word;
}

const char *caller_refusal_text(uint8_t reason) {
    switch (reason) {
    case 0:
        return no_people_text;
    case CALLER_BAD_EMAIL:
        return bad_email_text;
    case CALLER_FULL:
        return list_full_text;
    default:
        return not_added_text;
    }
}
