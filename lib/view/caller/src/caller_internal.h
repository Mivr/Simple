#ifndef LIB_VIEW_CALLER_SRC_CALLER_INTERNAL_H
#define LIB_VIEW_CALLER_SRC_CALLER_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/caller/caller.h"

enum { CALLER_MODE_ENFORCE = 1, CALLER_MODE_LOG = 2 };

enum { CALLER_IDENTITY_EMAIL = 1, CALLER_IDENTITY_READER = 2, CALLER_IDENTITY_OTHER = 3 };

enum {
    CALLER_CLASS_PASS = 0,
    CALLER_CLASS_FORGED = 1,
    CALLER_CLASS_UNCHECKABLE = 2,
    CALLER_CLASS_STALE = 3,
    CALLER_CLASS_NO_EMAIL = 4,
    CALLER_CLASS_UNKNOWN = 5
};

enum { CALLER_VERDICT_OK = 0, CALLER_VERDICTS = HTTP_VERDICT_MAX + 1 };

uint8_t caller_class_of_verdict(uint8_t verdict);
bool caller_text_readable(core_str_t text);
core_str_t caller_empty(void);

#endif
