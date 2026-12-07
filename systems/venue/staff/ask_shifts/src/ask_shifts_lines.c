#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char *const ask_shifts_line_keys[] = {"position", "count", "start_offset_min", "end_offset_min"};

static const char ask_shifts_line_shape[] =
    " must be an object with position, count, start_offset_min and end_offset_min";

typedef struct ask_shifts_number {
    const char *key;
    int64_t fallback;
    int64_t low;
    int64_t high;
    const char *text;
} ask_shifts_number;

static const ask_shifts_number ask_shifts_count_number = {"count", 1, 1, ASK_SHIFTS_COUNT_MAX,
                                                          ".count must be an integer from 1 to 12"};

static const ask_shifts_number ask_shifts_start_number = {
    "start_offset_min", 0, -SHIFTS_OFFSET_MAX_MIN, SHIFTS_OFFSET_MAX_MIN,
    ".start_offset_min must be minutes from -1440 to 1440"};

static const ask_shifts_number ask_shifts_end_number = {"end_offset_min", 0, -SHIFTS_OFFSET_MAX_MIN,
                                                        SHIFTS_OFFSET_MAX_MIN,
                                                        ".end_offset_min must be minutes from -1440 to 1440"};

_Static_assert(ASK_SHIFTS_COUNT_MAX == SHIFTS_DEFAULT_SHIFTS_CAP && SHIFTS_LINES_CAP == 12, "texts say 12");
_Static_assert(SHIFTS_OFFSET_MAX_MIN == 1440, "the texts say 1440 minutes");

static core_buf_t *ask_shifts_line_failure(const ask_shifts_run *run, size_t index) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return NULL;
    ask_shifts_put(text, "shifts[");
    core_buf_put_u64(text, index);
    return text;
}

static void ask_shifts_line_fail(const ask_shifts_run *run, size_t index, const char *message) {
    core_buf_t *text = ask_shifts_line_failure(run, index);
    if (text == NULL) return;
    core_buf_put_char(text, ']');
    ask_shifts_put(text, message);
}

static bool ask_shifts_known_key(core_str_t key) {
    for (size_t place = 0; place < sizeof ask_shifts_line_keys / sizeof ask_shifts_line_keys[0]; place++) {
        if (core_str_eq(key, core_str_from_cstr(ask_shifts_line_keys[place]))) return true;
    }
    return false;
}

static bool ask_shifts_known_keys(const json_value_t *item) {
    for (size_t place = 0; place < json_len(item); place++) {
        if (!ask_shifts_known_key(json_key_at(item, place))) return false;
    }
    return true;
}

static bool ask_shifts_line_position(const ask_shifts_run *run, size_t index, const json_value_t *item,
                                     uint8_t *position) {
    core_str_t name = {NULL, 0};
    core_buf_t *text = NULL;
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("position")), &name)) {
        ask_shifts_line_fail(run, index, ask_shifts_line_shape);
        return false;
    }
    *position = shifts_position_by_name(run->state.roster, name);
    if (*position != 0u) return true;
    text = ask_shifts_line_failure(run, index);
    if (text == NULL) return false;
    ask_shifts_put(text, "].position: unknown position ");
    args_put_shown(text, name, ARGS_ECHO_QUESTION);
    return false;
}

typedef struct ask_shifts_line_read {
    const ask_shifts_run *run;
    size_t index;
    const json_value_t *item;
} ask_shifts_line_read;

static bool ask_shifts_line_number(const ask_shifts_line_read *read, const ask_shifts_number *number, int64_t *out) {
    const json_value_t *value = json_obj_get(read->item, core_str_from_cstr(number->key));
    *out = number->fallback;
    if (value == NULL) return true;
    if (json_get_i64(value, out) && *out >= number->low && *out <= number->high) return true;
    ask_shifts_line_fail(read->run, read->index, number->text);
    return false;
}

static bool ask_shifts_line(const ask_shifts_run *run, size_t index, const json_value_t *item,
                            staff_request_line *line) {
    ask_shifts_line_read read = {run, index, item};
    int64_t count = 0;
    int64_t start = 0;
    int64_t end = 0;
    if (json_type(item) != JSON_OBJECT || !ask_shifts_known_keys(item)) {
        ask_shifts_line_fail(run, index, ask_shifts_line_shape);
        return false;
    }
    if (!ask_shifts_line_position(run, index, item, &line->position)) return false;
    if (!ask_shifts_line_number(&read, &ask_shifts_count_number, &count)) return false;
    if (!ask_shifts_line_number(&read, &ask_shifts_start_number, &start)) return false;
    if (!ask_shifts_line_number(&read, &ask_shifts_end_number, &end)) return false;
    line->count = (uint8_t)count;
    line->start_offset = (int16_t)start;
    line->end_offset = (int16_t)end;
    return true;
}

void ask_shifts_lines(const ask_shifts_run *run, staff_request_line *lines, uint16_t *count) {
    const json_value_t *list = args_value(run->reader, "shifts");
    size_t heads = 0;
    if (args_failing(run->reader)) return;
    if (json_type(list) != JSON_ARRAY || json_len(list) > SHIFTS_LINES_CAP) {
        args_fail(run->reader, "shifts must be a list of at most 12 lines");
        return;
    }
    for (size_t index = 0; index < json_len(list) && index < SHIFTS_LINES_CAP; index++) {
        if (!ask_shifts_line(run, index, json_at(list, index), &lines[index])) return;
        heads += lines[index].count;
    }
    if (heads > SHIFTS_DEFAULT_SHIFTS_CAP) {
        args_fail(run->reader, "shifts: at most 12 shifts in all");
        return;
    }
    *count = (uint16_t)json_len(list);
}
