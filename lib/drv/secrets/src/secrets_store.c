#include "lib/drv/secrets/src/secrets_internal.h"

void secrets_wipe(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) {
        cursor[index] = 0;
    }
}

void secrets_forget(secrets *store) {
    if (store == NULL) {
        return;
    }
    credfile_forget(&store->index);
    secrets_wipe(store, sizeof *store);
}

bool secrets_view_ok(core_str_t view) { return view.ptr != NULL || view.len == 0; }

core_str_t secrets_none(void) { return (core_str_t){NULL, 0}; }

static unsigned char folded(char byte) {
    unsigned char value = (unsigned char)byte;
    return value >= 'A' && value <= 'Z' ? (unsigned char)(value + ('a' - 'A')) : value;
}

bool secrets_same_host(core_str_t asked, core_str_t bound) {
    if (!secrets_view_ok(asked) || asked.len == 0 || asked.len != bound.len) {
        return false;
    }
    for (size_t index = 0; index < asked.len; index++) {
        if (folded(asked.ptr[index]) != folded(bound.ptr[index])) {
            return false;
        }
    }
    return true;
}
