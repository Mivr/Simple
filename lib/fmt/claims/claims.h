#ifndef CLAIMS_H
#define CLAIMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    CLAIMS_TOKEN_MAX = 8192,
    CLAIMS_SEGMENT_MAX = 6144,
    CLAIMS_SCRATCH_BYTES = 2 * CLAIMS_SEGMENT_MAX
};

typedef enum claims_rc_t {
    CLAIMS_OK = 0,
    CLAIMS_E_ARG,
    CLAIMS_E_TOO_LONG,
    CLAIMS_E_SHAPE,
    CLAIMS_E_BASE64,
    CLAIMS_E_JSON,
    CLAIMS_E_MISSING,
    CLAIMS_E_NOT_STRING,
    CLAIMS_E_TWICE,
    CLAIMS_E_TOO_SMALL,
    CLAIMS_E_NOT_INTEGER
} claims_rc_t;

typedef enum claims_segment_t { CLAIMS_HEADER = 0, CLAIMS_PAYLOAD = 1 } claims_segment_t;

typedef struct claims_parts_t {
    core_str_t header;
    core_str_t payload;
    core_str_t signature;
    core_str_t signed_part;
} claims_parts_t;

claims_rc_t claims_split(core_str_t token, claims_parts_t *parts);

claims_rc_t claims_decode(core_str_t text, uint8_t *out, size_t cap, size_t *len);

claims_rc_t claims_string(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                          size_t scratch_cap, char *out, size_t cap, size_t *len);

claims_rc_t claims_i64(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                       size_t scratch_cap, int64_t *out);

claims_rc_t claims_has_string(core_str_t token, claims_segment_t segment, core_str_t name, core_str_t value,
                              void *scratch, size_t scratch_cap, bool *found);
#endif
