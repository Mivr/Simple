#include <string.h>

#include "tools/parity/cases/calendar/calcase_bundle.h"

enum { HEADER_BYTES = 256 };

static void put_header(core_buf_t *out, core_str_t case_id, const char *kind) {
    core_buf_put_str(out, core_str_from_cstr("== "));
    core_buf_put_str(out, case_id);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(kind));
    core_buf_put_char(out, '\n');
}

void calcase_bundle_put(core_buf_t *out, core_str_t case_id, const calcase_block *block) {
    put_header(out, case_id, "transcript");
    core_buf_put_str(out, block->transcript);
    put_header(out, case_id, "dump");
    core_buf_put_str(out, block->dump);
}

static bool after_header(core_str_t bundle, core_str_t case_id, const char *kind, core_str_t *rest) {
    char room[HEADER_BYTES];
    core_buf_t header;
    size_t found;
    size_t skip;
    if (!core_buf_init(&header, room, sizeof room)) {
        return false;
    }
    put_header(&header, case_id, kind);
    found = core_str_find(bundle, core_buf_str(&header));
    if (core_buf_overflow(&header) || found == CORE_NPOS) {
        return false;
    }
    skip = found + core_buf_len(&header);
    *rest = (core_str_t){bundle.ptr + skip, bundle.len - skip};
    return true;
}

static size_t section_length(core_str_t rest) {
    size_t next;
    if (core_str_starts_with(rest, core_str_from_cstr("== "))) {
        return 0;
    }
    next = core_str_find(rest, core_str_from_cstr("\n== "));
    return next == CORE_NPOS ? rest.len : next + 1;
}

static bool section_of(core_str_t bundle, core_str_t case_id, const char *kind, core_str_t *section) {
    core_str_t rest;
    if (!after_header(bundle, case_id, kind, &rest)) {
        return false;
    }
    *section = (core_str_t){rest.ptr, section_length(rest)};
    return true;
}

bool calcase_bundle_find(core_str_t bundle, core_str_t case_id, calcase_block *block) {
    return section_of(bundle, case_id, "transcript", &block->transcript) && section_of(bundle, case_id, "dump", &block->dump);
}

core_str_t calcase_line_of(core_str_t text, size_t number) {
    core_str_t line;
    core_str_t tail;
    core_str_t rest = text;
    size_t index = 1;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail)) {
            line = rest;
            tail = (core_str_t){rest.ptr + rest.len, 0};
        }
        if (index == number) {
            return line;
        }
        rest = tail;
        index++;
    }
    return (core_str_t){text.ptr + text.len, 0};
}

static core_str_t after_line(core_str_t text) {
    core_str_t line = calcase_line_of(text, 1);
    size_t used = line.len < text.len ? line.len + 1 : line.len;
    return (core_str_t){text.ptr + used, text.len - used};
}

size_t calcase_line_difference(core_str_t left, core_str_t right) {
    size_t number = 1;
    size_t left_bytes = left.len;
    size_t right_bytes = right.len;
    while (left.len > 0 || right.len > 0) {
        if (!core_str_eq(calcase_line_of(left, 1), calcase_line_of(right, 1))) {
            return number;
        }
        left = after_line(left);
        right = after_line(right);
        number++;
    }
    return left_bytes == right_bytes ? 0 : number;
}
