#include <string.h>

#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httproute/src/httproute_internal.h"

static const core_str_t verb_names[HTTPROUTE_PATCH] = {
    {"POST", 4}, {"GET", 3}, {"HEAD", 4}, {"PUT", 3}, {"DELETE", 6}, {"OPTIONS", 7}, {"PATCH", 5},
};

static bool readable(core_str_t text) {
    return text.ptr != NULL || text.len == 0;
}

static bool nameable(uint8_t verb) {
    return verb >= HTTPROUTE_POST && verb <= HTTPROUTE_PATCH;
}

bool httproute_same_bytes(core_str_t left, core_str_t right) {
    if (!readable(left) || !readable(right) || left.len != right.len) {
        return false;
    }
    return left.len == 0 || memcmp(left.ptr, right.ptr, left.len) == 0;
}

core_str_t httproute_verb_name(uint8_t verb) {
    if (!nameable(verb)) {
        return (core_str_t){NULL, 0};
    }
    return verb_names[verb - HTTPROUTE_POST];
}

uint8_t httproute_verb_bit(uint8_t verb) {
    if (!nameable(verb)) {
        return 0;
    }
    return (uint8_t)(1u << (verb - HTTPROUTE_POST));
}

uint8_t httproute_verb_of(core_str_t method) {
    for (uint8_t verb = HTTPROUTE_POST; verb <= HTTPROUTE_PATCH; verb++) {
        if (httproute_same_bytes(method, httproute_verb_name(verb))) {
            return verb;
        }
    }
    return HTTPROUTE_OTHER;
}
