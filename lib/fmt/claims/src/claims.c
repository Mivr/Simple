#include "lib/fmt/claims/claims.h"

claims_rc_t claims_split(core_str_t token, claims_parts_t *parts) {
    (void)token;
    (void)parts;
    return CLAIMS_E_ARG;
}

claims_rc_t claims_decode(core_str_t text, uint8_t *out, size_t cap, size_t *len) {
    (void)text;
    (void)out;
    (void)cap;
    (void)len;
    return CLAIMS_E_ARG;
}

claims_rc_t claims_string(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                          size_t scratch_cap, char *out, size_t cap, size_t *len) {
    (void)token;
    (void)segment;
    (void)name;
    (void)scratch;
    (void)scratch_cap;
    (void)out;
    (void)cap;
    (void)len;
    return CLAIMS_E_ARG;
}
