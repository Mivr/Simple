#include <string.h>

#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

bool sweep_type_has(const json_value_t *schema, const char *name) {
    const json_value_t *type = json_obj_get(schema, key("type"));
    core_str_t text;
    size_t position;
    if (json_get_str(type, &text)) {
        return core_str_eq(text, key(name));
    }
    for (position = 0; position < json_len(type); position++) {
        if (json_get_str(json_at(type, position), &text) && core_str_eq(text, key(name))) {
            return true;
        }
    }
    return false;
}

core_str_t sweep_type_main(const json_value_t *schema) {
    const json_value_t *type = json_obj_get(schema, key("type"));
    core_str_t text;
    size_t position;
    if (json_get_str(type, &text)) {
        return text;
    }
    for (position = 0; position < json_len(type); position++) {
        if (json_get_str(json_at(type, position), &text) && !core_str_eq(text, key("null"))) {
            return text;
        }
    }
    return (core_str_t){NULL, 0};
}

bool sweep_accepts(const json_value_t *schema, const char *kind) {
    return sweep_type_has(schema, kind) || (strcmp(kind, "integer") == 0 && sweep_type_has(schema, "number"));
}

bool sweep_scalar(const json_value_t *schema) {
    core_str_t kind = sweep_type_main(schema);
    return core_str_eq(kind, key("string")) || core_str_eq(kind, key("integer")) || core_str_eq(kind, key("number")) ||
           core_str_eq(kind, key("boolean"));
}
