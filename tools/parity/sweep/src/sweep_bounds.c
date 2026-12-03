#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

bool sweep_count_slot(const json_value_t *schema, const char *const *keys, sweep_slot slot, uint64_t *count) {
    bool low = slot == SWEEP_BELOW || slot == SWEEP_LOW;
    uint64_t value;
    if (!json_get_u64(json_obj_get(schema, key(low ? keys[0] : keys[1])), &value) || value >= SWEEP_LETTERS_MAX) {
        return false;
    }
    if (slot == SWEEP_BELOW && value == 0) {
        return false;
    }
    if (slot == SWEEP_BELOW) {
        value--;
    } else if (slot == SWEEP_ABOVE) {
        value++;
    }
    *count = value;
    return true;
}

static bool text_slot(core_buf_t *out, const json_value_t *schema, sweep_slot slot) {
    static const char *const keys[2] = {"minLength", "maxLength"};
    uint64_t count;
    if (json_len(json_obj_get(schema, key("enum"))) > 0) {
        core_buf_put_str(out, key("\"zz_not_listed\""));
        return slot == SWEEP_BELOW;
    }
    if (!sweep_count_slot(schema, keys, slot, &count)) {
        return false;
    }
    core_buf_put_char(out, '"');
    sweep_put_letters(out, count);
    core_buf_put_char(out, '"');
    return true;
}

static bool array_slot(core_buf_t *out, const json_value_t *schema, sweep_slot slot) {
    static const char *const keys[2] = {"minItems", "maxItems"};
    uint64_t count;
    if (!sweep_count_slot(schema, keys, slot, &count)) {
        return false;
    }
    sweep_put_items(out, schema, count);
    return true;
}

bool sweep_bound_text(core_buf_t *out, const json_value_t *schema, sweep_slot slot) {
    core_str_t kind = sweep_type_main(schema);
    if (core_str_eq(kind, key("integer")) || core_str_eq(kind, key("number"))) {
        return sweep_number_slot(out, schema, slot);
    }
    if (core_str_eq(kind, key("string"))) {
        return text_slot(out, schema, slot);
    }
    return core_str_eq(kind, key("array")) && array_slot(out, schema, slot);
}

bool sweep_items_bound_text(core_buf_t *out, const json_value_t *schema, sweep_slot slot) {
    const json_value_t *items = json_obj_get(schema, key("items"));
    bool written;
    if (!sweep_scalar(items)) {
        return false;
    }
    core_buf_put_char(out, '[');
    written = sweep_bound_text(out, items, slot);
    core_buf_put_char(out, ']');
    return written;
}
