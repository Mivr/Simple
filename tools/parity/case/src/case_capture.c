#include <string.h>

#include "tools/parity/case/src/case_internal.h"

static bool name_byte(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '_';
}

size_t case_dollar(core_str_t text, size_t offset, core_str_t *name) {
    size_t end = offset + 1u;
    *name = (core_str_t){text.ptr + end, 0};
    if (end < text.len && text.ptr[end] == '$') {
        return 2u;
    }
    if (end >= text.len || text.ptr[end] < 'A' || text.ptr[end] > 'Z') {
        return 1u;
    }
    while (end < text.len && name_byte(text.ptr[end])) {
        end++;
    }
    name->len = end - offset - 1u;
    return end - offset;
}

core_str_t case_text(const case_file *file, case_span span) {
    if (file == NULL || file->text_len > CASE_BYTES || span.offset > file->text_len || span.len > file->text_len - span.offset) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){file->text + span.offset, span.len};
}

bool case_slot_of(const case_file *file, core_str_t name, uint32_t *slot) {
    uint32_t count = file->capture_count < CASE_CAPTURES ? file->capture_count : CASE_CAPTURES;
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(case_text(file, file->capture_name[index]), name)) {
            *slot = index;
            return true;
        }
    }
    return false;
}

void case_values_clear(case_values *values) {
    if (values != NULL) {
        memset(values, 0, sizeof *values);
    }
}

static bool value_at(core_str_t reply, size_t start, core_str_t after, core_str_t *value) {
    const char *feed;
    size_t line_end;
    size_t limit;
    size_t window_end;
    size_t found;
    if (start >= reply.len || after.len == 0) {
        return false;
    }
    feed = memchr(reply.ptr + start, '\n', reply.len - start);
    line_end = feed == NULL ? reply.len : (size_t)(feed - reply.ptr);
    limit = line_end - start > CASE_CAPTURE_VALUE_MAX ? start + CASE_CAPTURE_VALUE_MAX : line_end;
    window_end = reply.len - limit > after.len ? limit + after.len : reply.len;
    found = core_str_find((core_str_t){reply.ptr + start + 1u, window_end - start - 1u}, after);
    if (found == CORE_NPOS) {
        return false;
    }
    *value = (core_str_t){reply.ptr + start, found + 1u};
    return true;
}

static bool find_value(core_str_t reply, core_str_t before, core_str_t after, core_str_t *value) {
    size_t from = 0;
    if (before.len == 0) {
        return value_at(reply, 0, after, value);
    }
    while (from < reply.len) {
        size_t found = core_str_find((core_str_t){reply.ptr + from, reply.len - from}, before);
        if (found == CORE_NPOS) {
            return false;
        }
        if (value_at(reply, from + found + before.len, after, value)) {
            return true;
        }
        from += found + 1u;
    }
    return false;
}

bool case_capture_take(const case_file *file, uint32_t step_index, core_str_t reply, case_values *values) {
    const case_capture *capture;
    core_str_t value;
    if (file == NULL || values == NULL || step_index >= file->step_count || step_index >= CASE_STEPS ||
        file->step[step_index].kind != CASE_CAPTURE || (reply.ptr == NULL && reply.len > 0)) {
        return false;
    }
    capture = &file->step[step_index].capture;
    if (capture->slot >= CASE_CAPTURES) {
        return false;
    }
    values->len[capture->slot] = 0;
    if (!find_value(reply, case_text(file, capture->before), case_text(file, capture->after), &value)) {
        return false;
    }
    memcpy(values->value[capture->slot], value.ptr, value.len);
    values->len[capture->slot] = (uint32_t)value.len;
    return true;
}

typedef struct substitution {
    const case_file *file;
    const case_values *values;
    core_buf_t *out;
} substitution;

static bool put_value(const substitution *work, core_str_t name) {
    uint32_t slot;
    uint32_t len;
    if (name.len == 0) {
        core_buf_put_char(work->out, '$');
        return true;
    }
    if (!case_slot_of(work->file, name, &slot)) {
        return false;
    }
    len = work->values->len[slot] < CASE_CAPTURE_VALUE_MAX ? work->values->len[slot] : CASE_CAPTURE_VALUE_MAX;
    core_buf_put(work->out, work->values->value[slot], len);
    return true;
}

static bool put_piece(const substitution *work, core_str_t text, size_t *index) {
    const char *dollar = memchr(text.ptr + *index, '$', text.len - *index);
    size_t run = dollar == NULL ? text.len - *index : (size_t)(dollar - (text.ptr + *index));
    core_str_t name;
    core_buf_put(work->out, text.ptr + *index, run);
    *index += run;
    if (*index == text.len) {
        return true;
    }
    *index += case_dollar(text, *index, &name);
    return put_value(work, name);
}

bool case_substitute(const case_file *file, const case_values *values, case_span span, core_buf_t *out) {
    substitution work = {file, values, out};
    core_str_t text = case_text(file, span);
    size_t index = 0;
    if (file == NULL || values == NULL || out == NULL) {
        return false;
    }
    while (index < text.len) {
        if (!put_piece(&work, text, &index)) {
            return false;
        }
    }
    return !core_buf_overflow(out);
}
