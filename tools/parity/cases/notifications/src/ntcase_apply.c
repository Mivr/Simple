#include "tools/parity/cases/notifications/ntcase_bundle.h"

typedef struct base_cursor {
    core_str_t base;
    size_t used;
} base_cursor;

static bool take_base(base_cursor *cursor, size_t lines, core_buf_t *out) {
    for (size_t index = 0; index < lines; index++) {
        core_str_t rest = {cursor->base.ptr + cursor->used, cursor->base.len - cursor->used};
        size_t newline = core_str_find(rest, core_str_from_cstr("\n"));
        size_t length = newline == CORE_NPOS ? rest.len : newline + 1u;
        if (rest.len == 0) {
            return false;
        }
        if (out != NULL) {
            core_buf_put(out, rest.ptr, length);
        }
        cursor->used += length;
    }
    return true;
}

static bool number_of(core_str_t text, size_t *value) {
    size_t total = 0;
    if (text.len == 0 || text.len > 9) {
        return false;
    }
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] < '0' || text.ptr[index] > '9') {
            return false;
        }
        total = total * 10u + (size_t)(text.ptr[index] - '0');
    }
    *value = total;
    return true;
}

static bool one_line(base_cursor *cursor, core_str_t line, core_buf_t *out) {
    size_t count = 0;
    core_str_t body = {line.ptr + 1, line.len - 1u};
    if (line.len < 2 || line.ptr[line.len - 1u] != '\n') {
        return false;
    }
    if (line.ptr[0] == '+') {
        core_buf_put(out, body.ptr, body.len);
        return true;
    }
    body.len--;
    if ((line.ptr[0] != '=' && line.ptr[0] != '-') || !number_of(body, &count)) {
        return false;
    }
    return take_base(cursor, count, line.ptr[0] == '=' ? out : NULL);
}

bool ntcase_delta_apply(core_str_t base, core_str_t delta, core_buf_t *out) {
    base_cursor cursor = {base, 0};
    core_str_t rest = delta;
    while (rest.len > 0) {
        size_t newline = core_str_find(rest, core_str_from_cstr("\n"));
        size_t length = newline == CORE_NPOS ? rest.len : newline + 1u;
        if (!one_line(&cursor, (core_str_t){rest.ptr, length}, out)) {
            return false;
        }
        rest = (core_str_t){rest.ptr + length, rest.len - length};
    }
    return cursor.used == base.len && !core_buf_overflow(out);
}
