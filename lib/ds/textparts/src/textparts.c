#include "lib/ds/textparts/textparts.h"

size_t textparts_count(core_str_t text) {
    (void)text;
    return 0;
}

bool textparts_make(core_str_t text, size_t part, textparts_part_t *out) {
    (void)text;
    (void)part;
    (void)out;
    return false;
}

bool textparts_part_ok(const textparts_part_t *part) {
    (void)part;
    return false;
}

textparts_rc_t textparts_apply(textparts_state_t *state, char *dst, size_t cap, const textparts_part_t *part) {
    (void)state;
    (void)dst;
    (void)cap;
    (void)part;
    return TEXTPARTS_REFUSED;
}

bool textparts_complete(const textparts_state_t *state) {
    (void)state;
    return false;
}

core_str_t textparts_text(const textparts_state_t *state, const char *dst) {
    (void)state;
    (void)dst;
    return (core_str_t){NULL, 0};
}
