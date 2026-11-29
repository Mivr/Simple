#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const char *const k_line_keys[] = {"position", "count", "start_offset_min", "end_offset_min"};

static bool line_fail(const shifttool_call_t *c, size_t index, const char *message) {
    *c->is_error = true;
    shifttool_put(c->text, "shifts[");
    core_buf_put_u64(c->text, index);
    shifttool_put(c->text, "]");
    shifttool_line(c, message);
    return false;
}

static bool known_keys(const json_value_t *item) {
    size_t i, k;
    for (i = 0; i < json_len(item); i++) {
        core_str_t key = json_key_at(item, i);
        bool found = false;
        for (k = 0; k < sizeof k_line_keys / sizeof k_line_keys[0]; k++) {
            if (core_str_eq(key, core_str_from_cstr(k_line_keys[k]))) found = true;
        }
        if (!found) return false;
    }
    return true;
}

static bool read_number(const json_value_t *item, const char *key, int64_t fallback, int64_t low, int64_t high,
                        int64_t *out) {
    const json_value_t *value = json_obj_get(item, core_str_from_cstr(key));
    *out = fallback;
    if (value == NULL) return true;
    return json_get_i64(value, out) && *out >= low && *out <= high;
}

static bool read_position(const shifttool_call_t *c, size_t index, const json_value_t *item, uint8_t *position) {
    core_str_t name;
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("position")), &name)) {
        return line_fail(c, index, " must be an object with position, count, start_offset_min and end_offset_min");
    }
    *position = shifts_position_by_name(c->staff, name);
    if (*position != 0) return true;
    *c->is_error = true;
    shifttool_put(c->text, "shifts[");
    core_buf_put_u64(c->text, index);
    return shifttool_fail_arg(c, "].position: unknown position ", name, "");
}

static bool read_line(const shifttool_call_t *c, size_t index, const json_value_t *item, shifts_line_t *line) {
    int64_t count = 0, start = 0, end = 0;
    if (json_type(item) != JSON_OBJECT || !known_keys(item)) {
        return line_fail(c, index, " must be an object with position, count, start_offset_min and end_offset_min");
    }
    if (!read_position(c, index, item, &line->position)) return false;
    if (!read_number(item, "count", 1, 1, SHIFTTOOL_COUNT_MAX, &count)) {
        return line_fail(c, index, ".count must be an integer from 1 to 12");
    }
    if (!read_number(item, "start_offset_min", 0, -SHIFTS_OFFSET_MAX_MIN, SHIFTS_OFFSET_MAX_MIN, &start)) {
        return line_fail(c, index, ".start_offset_min must be minutes from -1440 to 1440");
    }
    if (!read_number(item, "end_offset_min", 0, -SHIFTS_OFFSET_MAX_MIN, SHIFTS_OFFSET_MAX_MIN, &end)) {
        return line_fail(c, index, ".end_offset_min must be minutes from -1440 to 1440");
    }
    line->count = (uint8_t)count;
    line->start_offset = (int16_t)start;
    line->end_offset = (int16_t)end;
    return true;
}

_Static_assert(SHIFTTOOL_COUNT_MAX == SHIFTS_DEFAULT_SHIFTS_CAP && SHIFTS_LINES_CAP == 12, "texts say 12");
_Static_assert(SHIFTS_OFFSET_MAX_MIN == 1440, "the texts say 1440 minutes");

bool shifttool_read_lines(const shifttool_call_t *c, shifts_line_t *lines, uint8_t *n) {
    const json_value_t *list = shifttool_arg(c, "shifts");
    size_t i, heads = 0;
    *n = 0;
    if (json_type(list) != JSON_ARRAY || json_len(list) > SHIFTS_LINES_CAP) {
        return shifttool_fail(c, "shifts must be a list of at most 12 lines");
    }
    for (i = 0; i < json_len(list); i++) {
        memset(&lines[i], 0, sizeof lines[i]);
        if (!read_line(c, i, json_at(list, i), &lines[i])) return false;
        heads += lines[i].count;
    }
    if (heads > SHIFTS_DEFAULT_SHIFTS_CAP) return shifttool_fail(c, "shifts: at most 12 shifts in all");
    *n = (uint8_t)json_len(list);
    return true;
}
