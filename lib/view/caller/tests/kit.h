#ifndef LIB_VIEW_CALLER_TESTS_KIT_H
#define LIB_VIEW_CALLER_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/caller/caller.h"

enum { KIT_MODE_ENFORCE = 1, KIT_MODE_LOG = 2 };

enum { KIT_IDENTITY_NONE = 0, KIT_IDENTITY_EMAIL = 1, KIT_IDENTITY_READER = 2, KIT_IDENTITY_OTHER = 3 };

enum {
    KIT_OK = 0,
    KIT_ARG,
    KIT_CLOCK,
    KIT_SHAPE,
    KIT_ALG,
    KIT_NO_KEYS,
    KIT_KID_BAD,
    KIT_KID_UNKNOWN,
    KIT_SIGNATURE,
    KIT_INTERNAL,
    KIT_ISSUER,
    KIT_AUDIENCE,
    KIT_TIMES,
    KIT_NOT_YET,
    KIT_EXPIRED,
    KIT_EMAIL,
    KIT_VERDICTS
};

enum { KIT_PASS = 0, KIT_FORGED, KIT_UNCHECKABLE, KIT_STALE, KIT_NO_EMAIL };

extern const char kit_no_caller[];
extern const char kit_cannot_check[];
extern const char kit_expired[];
extern const char kit_no_email[];
extern const char kit_other_service[];
extern const char kit_reserved[];
extern const char kit_service_email[];
extern const char kit_person_email[];

uint8_t kit_class(uint8_t verdict);
caller_check kit_check(uint8_t mode, uint8_t verdict, uint8_t identity);
core_str_t caller_kit_text(const char *text);
caller_parts kit_parts(const char *email, const char *claim);
bool caller_kit_is(core_str_t text, const char *expected);
bool kit_passes(caller_admission admission);

#endif
