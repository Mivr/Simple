#include <string.h>

#include "tools/parity/case/src/case_internal.h"

typedef bool (*case_line_reader)(case_reader *reader);

typedef struct case_keyword {
    const char *keyword;
    case_line_reader read;
} case_keyword;

static const case_keyword keywords[] = {
    {"case", case_read_id},         {"at", case_read_at},
    {"call", case_read_call},       {"ticks", case_read_ticks},
    {"answer", case_read_answer},   {"crash", case_read_crash},
    {"capture", case_read_capture}, {"tools/list", case_read_tools_list},
    {"initialize", case_read_initialize},
};

static const case_keyword *keyword_of(core_str_t word) {
    for (size_t index = 0; index < sizeof keywords / sizeof keywords[0]; index++) {
        if (core_str_eq(word, core_str_from_cstr(keywords[index].keyword))) {
            return &keywords[index];
        }
    }
    return NULL;
}

static bool read_statement(case_reader *reader) {
    const char *space = memchr(reader->line.ptr, ' ', reader->line.len);
    size_t len = space == NULL ? reader->line.len : (size_t)(space - reader->line.ptr);
    const case_keyword *found = keyword_of((core_str_t){reader->line.ptr, len});
    if (found == NULL) {
        return case_reader_fail(reader, "the line does not start with case, at, call, ticks, answer, crash, capture, "
                                        "tools/list or initialize");
    }
    if (!reader->has_id && found->read != case_read_id) {
        return case_reader_fail(reader, "the first line of a case is case <id>");
    }
    if (reader->has_id && found->read == case_read_id) {
        return case_reader_fail(reader, "the case line is given twice");
    }
    reader->cursor = len;
    return found->read(reader);
}

static bool read_line(case_reader *reader, core_str_t line) {
    if (memchr(line.ptr, '\0', line.len) != NULL) {
        return case_reader_fail(reader, "the line holds a NUL byte");
    }
    if (memchr(line.ptr, '\r', line.len) != NULL) {
        return case_reader_fail(reader, "the line holds a carriage return; lines end with LF alone");
    }
    if (line.len == 0 || line.ptr[0] == '#') {
        return true;
    }
    reader->line = line;
    reader->cursor = 0;
    return read_statement(reader);
}

static bool read_lines(case_reader *reader, core_str_t bytes) {
    size_t start = 0;
    while (start < bytes.len) {
        const char *feed = memchr(bytes.ptr + start, '\n', bytes.len - start);
        size_t end = feed == NULL ? bytes.len : (size_t)(feed - bytes.ptr);
        reader->number++;
        if (!read_line(reader, (core_str_t){bytes.ptr + start, end - start})) {
            return false;
        }
        start = end + 1u;
    }
    return true;
}

static bool finish(const case_reader *reader) {
    if (!reader->has_id) {
        core_buf_put_str(reader->why, core_str_from_cstr("the case has no case line"));
        return false;
    }
    if (reader->file->step_count == 0) {
        core_buf_put_str(reader->why, core_str_from_cstr("the case has no step"));
        return false;
    }
    return true;
}

static void empty(case_file *file) {
    file->step_count = 0;
    file->capture_count = 0;
    file->text_len = 0;
    file->reserved = 0;
    file->case_id = (case_span){0, 0};
}

case_rc case_read(case_file *file, core_str_t bytes, core_buf_t *why) {
    case_reader reader;
    if (file == NULL || why == NULL || (bytes.ptr == NULL && bytes.len > 0)) {
        return CASE_E_ARG;
    }
    empty(file);
    if (bytes.len > CASE_BYTES) {
        core_buf_put_str(why, core_str_from_cstr("the case is larger than 1048576 bytes"));
        return CASE_E_TOO_LARGE;
    }
    memset(&reader, 0, sizeof reader);
    reader.file = file;
    reader.why = why;
    if (!read_lines(&reader, bytes) || !finish(&reader)) {
        empty(file);
        return CASE_E_INVALID;
    }
    return CASE_OK;
}
