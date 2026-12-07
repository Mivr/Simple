#include <string.h>

#include "lib/view/caller/tests/kit.h"

const char kit_no_caller[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
const char kit_cannot_check[] = "Refused: the server cannot check sign-ins right now. Try again in a minute.";
const char kit_expired[] = "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.";
const char kit_no_email[] = "Refused: the sign-in carries no usable email address.";
const char kit_other_service[] = "Refused: this service token is not allowed here.";
const char kit_reserved[] = "Refused: this sign-in email is reserved for a service.";
const char kit_service_email[] = "reader@service.example";
const char kit_person_email[] = "ada@club.example";

uint8_t kit_class(uint8_t verdict) {
    switch (verdict) {
    case KIT_OK:
        return KIT_PASS;
    case KIT_ARG:
    case KIT_CLOCK:
    case KIT_NO_KEYS:
    case KIT_KID_UNKNOWN:
    case KIT_INTERNAL:
        return KIT_UNCHECKABLE;
    case KIT_NOT_YET:
    case KIT_EXPIRED:
        return KIT_STALE;
    case KIT_EMAIL:
        return KIT_NO_EMAIL;
    default:
        return KIT_FORGED;
    }
}

caller_check kit_check(uint8_t mode, uint8_t verdict, uint8_t identity) {
    caller_check check = {.present = 1, .checked = 1, .verdict = verdict, .mode = mode, .identity = identity};
    check.verdict_class = kit_class(verdict);
    return check;
}

core_str_t caller_kit_text(const char *text) {
    return (core_str_t){text, text == NULL ? 0 : strlen(text)};
}

caller_parts kit_parts(const char *email, const char *claim) {
    caller_parts parts = {.kid = caller_kit_text("key-one"), .email = caller_kit_text(email), .claim = caller_kit_text(claim)};
    return parts;
}

bool caller_kit_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}

bool kit_passes(caller_admission admission) {
    return admission.kind == CALLER_ADMIT_EMAIL || admission.kind == CALLER_ADMIT_SERVICE;
}
