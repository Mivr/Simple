#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/claims/src/internal.h"

static const core_str_t k_dot = {".", 1};

static bool only_sextets(core_str_t segment) {
    for (size_t at = 0; at < segment.len; at++) {
        if (claims_sextet((uint8_t)segment.ptr[at]) == CLAIMS_NOT_SEXTET) {
            return false;
        }
    }
    return true;
}

static bool shape_ok(const claims_parts_t *parts) {
    return parts->header.len > 0 && parts->payload.len > 0 && only_sextets(parts->header) &&
           only_sextets(parts->payload) && only_sextets(parts->signature);
}

claims_rc_t claims_split(core_str_t token, claims_parts_t *parts) {
    claims_parts_t found;
    core_str_t rest;
    if (parts == NULL || (token.ptr == NULL && token.len > 0)) {
        return CLAIMS_E_ARG;
    }
    if (token.len > CLAIMS_TOKEN_MAX) {
        return CLAIMS_E_TOO_LONG;
    }
    if (!core_str_split_once(token, k_dot, &found.header, &rest) ||
        !core_str_split_once(rest, k_dot, &found.payload, &found.signature)) {
        return CLAIMS_E_SHAPE;
    }
    found.signed_part = (core_str_t){token.ptr, found.header.len + 1 + found.payload.len};
    if (!shape_ok(&found)) {
        return CLAIMS_E_SHAPE;
    }
    *parts = found;
    return CLAIMS_OK;
}
