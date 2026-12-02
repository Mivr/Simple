#include "lib/edge/tokencheck/tokencheck.h"

enum { AUDIENCE_FIRST_BYTE = 0x21, AUDIENCE_LAST_BYTE = 0x7E, VERDICT_COUNT = EDGETOKEN_E_EMAIL + 1 };

static const char *const verdict_words[VERDICT_COUNT] = {
    "ok",        "arg",      "clock",  "shape",    "alg",   "no_keys", "kid_bad",  "kid_unknown",
    "signature", "internal", "issuer", "audience", "times", "not_yet", "expired", "email",
};

static const edgetoken_class_t verdict_classes[VERDICT_COUNT] = {
    EDGETOKEN_PASS,   EDGETOKEN_UNCHECKABLE, EDGETOKEN_UNCHECKABLE, EDGETOKEN_FORGED,
    EDGETOKEN_FORGED, EDGETOKEN_UNCHECKABLE, EDGETOKEN_FORGED,      EDGETOKEN_UNCHECKABLE,
    EDGETOKEN_FORGED, EDGETOKEN_UNCHECKABLE, EDGETOKEN_FORGED,      EDGETOKEN_FORGED,
    EDGETOKEN_FORGED, EDGETOKEN_STALE,       EDGETOKEN_STALE,       EDGETOKEN_NO_EMAIL,
};

static bool audience_ok(core_str_t audience) {
    if (audience.ptr == NULL || audience.len == 0 || audience.len > EDGETOKEN_AUDIENCE_MAX) {
        return false;
    }
    for (size_t index = 0; index < audience.len; index++) {
        unsigned char byte = (unsigned char)audience.ptr[index];
        if (byte < AUDIENCE_FIRST_BYTE || byte > AUDIENCE_LAST_BYTE) {
            return false;
        }
    }
    return true;
}

bool edgetoken_config_ok(const edgetoken_config_t *config) {
    core_str_t host = {NULL, 0};
    if (config == NULL || !keyset_issuer_host(config->issuer, &host)) {
        return false;
    }
    return audience_ok(config->audience);
}

edgetoken_class_t edgetoken_class(edgetoken_verdict_t verdict) {
    unsigned int index = (unsigned int)verdict;
    return index < VERDICT_COUNT ? verdict_classes[index] : EDGETOKEN_FORGED;
}

const char *edgetoken_word(edgetoken_verdict_t verdict) {
    unsigned int index = (unsigned int)verdict;
    return index < VERDICT_COUNT ? verdict_words[index] : "unknown";
}
