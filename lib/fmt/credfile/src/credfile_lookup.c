#include <string.h>

#include "lib/fmt/credfile/src/credfile_internal.h"

core_str_t credfile_key(const credfile *file, const credfile_entry *entry) {
    return (core_str_t){file->bytes + entry->key_at, entry->key_len};
}

core_str_t credfile_entry_value(const credfile *file, const credfile_entry *entry) {
    return (core_str_t){file->bytes + entry->value_at, entry->value_len};
}

size_t credfile_find(const credfile *file, core_str_t key) {
    for (size_t index = 0; index < file->count; index++) {
        if (core_str_eq(key, credfile_key(file, &file->entry[index]))) {
            return index;
        }
    }
    return CREDFILE_NONE;
}

core_str_t credfile_value(const credfile *file, core_str_t name) {
    size_t index;
    if (file == NULL || name.ptr == NULL || file->count > CREDFILE_KEYS) {
        return (core_str_t){NULL, 0};
    }
    index = credfile_find(file, name);
    if (index == CREDFILE_NONE || file->entry[index].kind != CREDFILE_SECRET) {
        return (core_str_t){NULL, 0};
    }
    return credfile_entry_value(file, &file->entry[index]);
}

void credfile_forget(credfile *file) {
    if (file != NULL) {
        memset(file, 0, sizeof *file);
    }
}
