#ifndef LIB_VIEW_CALLER_CALLER_H
#define LIB_VIEW_CALLER_CALLER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/http/catalog/http_catalog.h"

typedef enum caller_admit_kind {
    CALLER_ADMIT_NONE = 0,
    CALLER_ADMIT_FORGED,
    CALLER_ADMIT_REFUSED,
    CALLER_ADMIT_EMAIL,
    CALLER_ADMIT_SERVICE
} caller_admit_kind;

typedef struct caller_parts {
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
} caller_parts;

typedef struct caller_admission {
    uint8_t kind;
    uint8_t reader;
    uint8_t reserved[6];
    core_str_t refusal;
    core_str_t email;
} caller_admission;

caller_admission caller_admit(const caller_check *check, const caller_parts *parts, core_str_t service_email);
bool caller_name(core_str_t email, bool reader, core_buf_t *name);
bool caller_email_equal(core_str_t left, core_str_t right);
bool caller_email_reserved(core_str_t email, core_str_t service_email);
const char *caller_refusal_text(uint8_t reason);
const char *caller_verdict_word(uint8_t verdict);

#endif
