#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

static bool put_integer(core_buf_t *out, int64_t value, sweep_slot slot) {
    if (slot == SWEEP_BELOW) {
        if (value == INT64_MIN) {
            return false;
        }
        value--;
    } else if (slot == SWEEP_ABOVE) {
        if (value == INT64_MAX) {
            return false;
        }
        value++;
    }
    sweep_put_signed(out, value);
    return true;
}

static bool plain_fraction(core_str_t text) {
    return text.len > 1 && core_str_find(text, key(".")) != CORE_NPOS && core_str_find(text, key("e")) == CORE_NPOS &&
           core_str_find(text, key("E")) == CORE_NPOS;
}

static bool put_fraction(core_buf_t *out, core_str_t text, sweep_slot slot) {
    char last;
    bool lower;
    if (!plain_fraction(text)) {
        return false;
    }
    if (slot == SWEEP_LOW || slot == SWEEP_HIGH) {
        core_buf_put_str(out, text);
        return true;
    }
    last = text.ptr[text.len - 1u];
    lower = (slot == SWEEP_BELOW) != (text.ptr[0] == '-');
    if (last == (lower ? '0' : '9')) {
        return false;
    }
    core_buf_put(out, text.ptr, text.len - 1u);
    core_buf_put_char(out, lower ? (char)(last - 1) : (char)(last + 1));
    return true;
}

bool sweep_number_slot(core_buf_t *out, const json_value_t *schema, sweep_slot slot) {
    static const char *const names[SWEEP_SLOTS] = {"minimum", "minimum", "maximum", "maximum"};
    const json_value_t *limit = json_obj_get(schema, key(names[slot]));
    int64_t value;
    core_str_t text;
    if (json_get_i64(limit, &value)) {
        return put_integer(out, value, slot);
    }
    return json_number_text(limit, &text) && put_fraction(out, text, slot);
}
