#include <string.h>

#include "lib/view/args/src/args_internal.h"

static bool listed(const args_keys *keys, core_str_t key) {
    if (keys->names == NULL) return false;
    for (uint8_t index = 0; index < keys->count; index++) {
        const char *name = keys->names[index];
        if (name != NULL && core_str_eq(key, core_str_from_cstr(name))) return true;
    }
    return false;
}

static size_t at_most(size_t bytes, size_t room) {
    return bytes < room ? bytes : room;
}

static void refuse_key(args_reader *reader, const args_keys *keys, core_str_t prefix, core_str_t key) {
    char joined[ARGS_PREFIXED_MAX];
    size_t prefix_bytes = prefix.ptr == NULL ? 0 : at_most(prefix.len, sizeof joined);
    size_t key_bytes = key.ptr == NULL ? 0 : at_most(key.len, sizeof joined - prefix_bytes);
    if (prefix_bytes > 0) memcpy(joined, prefix.ptr, prefix_bytes);
    if (key_bytes > 0) memcpy(joined + prefix_bytes, key.ptr, key_bytes);
    reader->failed = true;
    args_put_cstr(reader->text, keys->before);
    args_put_shown(reader->text, (core_str_t){joined, prefix_bytes + key_bytes}, keys->echo);
    args_put_cstr(reader->text, keys->after);
}

bool args_known_in(args_reader *reader, const json_value_t *object, const args_keys *keys, core_str_t prefix) {
    size_t members = json_len(object);
    if (!args_can_read(reader) || keys == NULL) {
        (void)args_refuse(reader, NULL);
        return false;
    }
    if (json_type(object) != JSON_OBJECT) return true;
    for (size_t index = 0; index < members; index++) {
        core_str_t key = json_key_at(object, index);
        if (listed(keys, key)) continue;
        refuse_key(reader, keys, prefix, key);
        return false;
    }
    return true;
}

bool args_known(args_reader *reader, const args_keys *keys) {
    const json_value_t *root = reader == NULL ? NULL : reader->root;
    return args_known_in(reader, root, keys, (core_str_t){NULL, 0});
}
