#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

void sweep_put_signed(core_buf_t *out, int64_t value) {
    uint64_t magnitude = (uint64_t)value;
    if (value < 0) {
        core_buf_put_char(out, '-');
        magnitude = (uint64_t)(-(value + 1)) + 1u;
    }
    core_buf_put_u64(out, magnitude);
}

void sweep_put_letters(core_buf_t *out, uint64_t count) {
    uint64_t done;
    if (count > SWEEP_LETTERS_MAX) {
        count = SWEEP_LETTERS_MAX;
    }
    for (done = 0; done < count; done++) {
        core_buf_put_char(out, 'a');
    }
}

static void put_number(core_buf_t *out, const json_value_t *schema) {
    int64_t low;
    int64_t high;
    int64_t value = 1;
    if (json_get_i64(json_obj_get(schema, key("minimum")), &low) && low > value) {
        value = low;
    }
    if (json_get_i64(json_obj_get(schema, key("maximum")), &high) && high < value) {
        value = high;
    }
    sweep_put_signed(out, value);
}

static void put_text(core_buf_t *out, const json_value_t *schema) {
    core_str_t text;
    uint64_t count = 1;
    core_buf_put_char(out, '"');
    if (json_get_str(json_at(json_obj_get(schema, key("enum")), 0), &text)) {
        core_buf_put_str(out, text);
    } else if (json_get_str(json_obj_get(schema, key("description")), &text) && core_str_find(text, key("YYYY-MM-DD")) != CORE_NPOS) {
        core_buf_put_str(out, key("2026-01-05"));
    } else {
        if (json_get_u64(json_obj_get(schema, key("minLength")), &count) && count < 1) {
            count = 1;
        }
        sweep_put_letters(out, count);
    }
    core_buf_put_char(out, '"');
}

static void put_scalar(core_buf_t *out, const json_value_t *schema) {
    core_str_t kind = sweep_type_main(schema);
    if (core_str_eq(kind, key("string"))) {
        put_text(out, schema);
    } else if (core_str_eq(kind, key("integer")) || core_str_eq(kind, key("number"))) {
        put_number(out, schema);
    } else if (core_str_eq(kind, key("boolean"))) {
        core_buf_put_str(out, key("true"));
    } else {
        core_buf_put_str(out, key("null"));
    }
}

static void put_required_member(core_buf_t *out, const json_value_t *schema, core_str_t name) {
    core_buf_put_char(out, '"');
    core_buf_put_str(out, name);
    core_buf_put_str(out, key("\":"));
    put_scalar(out, json_obj_get(json_obj_get(schema, key("properties")), name));
}

static void put_object(core_buf_t *out, const json_value_t *schema) {
    const json_value_t *required = json_obj_get(schema, key("required"));
    core_str_t name;
    size_t position;
    core_buf_put_char(out, '{');
    for (position = 0; position < json_len(required); position++) {
        if (position > 0) {
            core_buf_put_char(out, ',');
        }
        if (json_get_str(json_at(required, position), &name)) {
            put_required_member(out, schema, name);
        }
    }
    core_buf_put_char(out, '}');
}

static void put_item(core_buf_t *out, const json_value_t *schema) {
    if (core_str_eq(sweep_type_main(schema), key("object"))) {
        put_object(out, schema);
    } else {
        put_scalar(out, schema);
    }
}

void sweep_put_items(core_buf_t *out, const json_value_t *schema, uint64_t count) {
    const json_value_t *items = json_obj_get(schema, key("items"));
    uint64_t done;
    core_buf_put_char(out, '[');
    for (done = 0; done < count; done++) {
        if (done > 0) {
            core_buf_put_char(out, ',');
        }
        put_item(out, items);
    }
    core_buf_put_char(out, ']');
}

void sweep_put_valid(core_buf_t *out, const json_value_t *schema) {
    core_str_t kind = sweep_type_main(schema);
    uint64_t count = 0;
    if (core_str_eq(kind, key("array"))) {
        if (!json_get_u64(json_obj_get(schema, key("minItems")), &count)) {
            count = 0;
        }
        sweep_put_items(out, schema, count);
    } else if (core_str_eq(kind, key("object"))) {
        put_object(out, schema);
    } else {
        put_scalar(out, schema);
    }
}
