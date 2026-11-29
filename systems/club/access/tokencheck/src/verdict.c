#include "systems/club/access/tokencheck/tokencheck.h"

enum { AUDIENCE_FIRST_BYTE = 0x21, AUDIENCE_LAST_BYTE = 0x7E, VERDICT_COUNT = TOKENCHECK_E_EMAIL + 1 };

static const char *const verdict_words[VERDICT_COUNT] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static bool audience_ok(core_str_t audience) {
    if (audience.ptr == NULL || audience.len == 0 || audience.len > TOKENCHECK_AUDIENCE_MAX) {
        return false;
    }
    for (size_t at = 0; at < audience.len; at++) {
        unsigned char c = (unsigned char)audience.ptr[at];
        if (c < AUDIENCE_FIRST_BYTE || c > AUDIENCE_LAST_BYTE) {
            return false;
        }
    }
    return true;
}

bool tokencheck_config_ok(const tokencheck_config_t *config) {
    core_str_t host = {NULL, 0};
    if (config == NULL || !keywire_issuer_host(config->issuer, &host)) {
        return false;
    }
    return audience_ok(config->audience);
}

tokencheck_class_t tokencheck_class(tokencheck_verdict_t verdict) {
    switch (verdict) {
    case TOKENCHECK_OK:
        return TOKENCHECK_PASS;
    case TOKENCHECK_E_ARG:
    case TOKENCHECK_E_CLOCK:
    case TOKENCHECK_E_NO_KEYS:
    case TOKENCHECK_E_KID_UNKNOWN:
    case TOKENCHECK_E_INTERNAL:
        return TOKENCHECK_UNCHECKABLE;
    case TOKENCHECK_E_NOT_YET:
    case TOKENCHECK_E_EXPIRED:
        return TOKENCHECK_STALE;
    case TOKENCHECK_E_EMAIL:
        return TOKENCHECK_NO_EMAIL;
    default:
        return TOKENCHECK_FORGED;
    }
}

const char *tokencheck_word(tokencheck_verdict_t verdict) {
    unsigned int at = (unsigned int)verdict;
    return at < VERDICT_COUNT ? verdict_words[at] : "unknown";
}
