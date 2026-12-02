#include "lib/fmt/cred/tests/credidx.h"

#include <string.h>

core_str_t credidx_view(const char *text) {
    return core_str_from_cstr(text);
}

void credidx_build(cred_index *table, const char *const *values, size_t count) {
    cred_index_wipe(table);
    for (size_t index = 0; index < count; index++) {
        cred_index_add(table, credidx_view(values[index]));
    }
    cred_index_seal(table);
}

void credidx_build_one(cred_index *table, const char *value) {
    credidx_build(table, &value, 1);
}

bool credidx_finds(const cred_index *table, const char *text) {
    return cred_index_finds(table, credidx_view(text));
}

bool credidx_all_zero(const void *bytes, size_t length) {
    const unsigned char *walk = bytes;
    for (size_t index = 0; index < length; index++) {
        if (walk[index] != 0) {
            return false;
        }
    }
    return true;
}

bool credidx_holds(const void *bytes, size_t length, core_str_t needle) {
    const unsigned char *walk = bytes;
    for (size_t index = 0; needle.len > 0 && index + needle.len <= length; index++) {
        if (memcmp(walk + index, needle.ptr, needle.len) == 0) {
            return true;
        }
    }
    return false;
}

uint64_t credidx_next(uint64_t *state) {
    uint64_t mixed;
    *state += 0x9E3779B97F4A7C15u;
    mixed = *state;
    mixed = (mixed ^ mixed >> 30) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ mixed >> 27) * 0x94D049BB133111EBu;
    return mixed ^ mixed >> 31;
}
