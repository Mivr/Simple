#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/parity/case/src/case_internal.h"

static const char separator_text[] = "words are separated by exactly one space and a line ends with no space";

static void put_lead(case_reader *reader) {
    core_buf_put_str(reader->why, core_str_from_cstr("line "));
    core_buf_put_u64(reader->why, reader->number);
    core_buf_put_str(reader->why, core_str_from_cstr(": "));
}

bool case_reader_fail(case_reader *reader, const char *text) {
    put_lead(reader);
    core_buf_put_str(reader->why, core_str_from_cstr(text));
    return false;
}

bool case_reader_fail_named(case_reader *reader, case_named_text text) {
    put_lead(reader);
    core_buf_put_str(reader->why, core_str_from_cstr(text.lead));
    core_buf_put_str(reader->why, text.name);
    core_buf_put_str(reader->why, core_str_from_cstr(text.tail));
    return false;
}

bool case_reader_space(case_reader *reader, const char *missing) {
    size_t next = reader->cursor + 1u;
    if (reader->cursor >= reader->line.len) {
        return case_reader_fail(reader, missing);
    }
    if (reader->line.ptr[reader->cursor] != ' ' || next >= reader->line.len || reader->line.ptr[next] == ' ') {
        return case_reader_fail(reader, separator_text);
    }
    reader->cursor = next;
    return true;
}

bool case_reader_end(case_reader *reader) {
    if (reader->cursor == reader->line.len) {
        return true;
    }
    if (reader->line.ptr[reader->cursor] == ' ' && reader->cursor + 1u < reader->line.len) {
        return case_reader_fail(reader, "the line has more words than its keyword takes");
    }
    return case_reader_fail(reader, separator_text);
}

bool case_bare_byte(unsigned char byte) {
    return byte > 0x20u && byte != 0x7Fu && byte != '"' && byte != '\\';
}

bool case_reader_bare(case_reader *reader, const char *missing, core_str_t *word) {
    size_t start = reader->cursor;
    size_t end = start;
    if (start >= reader->line.len || reader->line.ptr[start] == ' ') {
        return case_reader_fail(reader, missing);
    }
    while (end < reader->line.len && reader->line.ptr[end] != ' ') {
        if (!case_bare_byte((unsigned char)reader->line.ptr[end])) {
            return case_reader_fail(reader, "a word without quotes holds a quote, a backslash or a control byte");
        }
        end++;
    }
    *word = (core_str_t){reader->line.ptr + start, end - start};
    reader->cursor = end;
    return true;
}

bool case_reader_keep(case_reader *reader, core_str_t bytes, case_span *out) {
    case_file *file = reader->file;
    if (bytes.len > (size_t)CASE_BYTES - file->text_len) {
        return case_reader_fail(reader, "the case holds more text than 1048576 bytes");
    }
    if (bytes.len > 0) {
        memcpy(file->text + file->text_len, bytes.ptr, bytes.len);
    }
    out->offset = file->text_len;
    out->len = (uint32_t)bytes.len;
    file->text_len += (uint32_t)bytes.len;
    return true;
}

static int hex_pair(core_str_t line, size_t offset) {
    int high;
    int low;
    if (offset + 2u > line.len) {
        return -1;
    }
    high = core_parse_hex_nibble(line.ptr[offset]);
    low = core_parse_hex_nibble(line.ptr[offset + 1u]);
    return high < 0 || low < 0 ? -1 : high * 16 + low;
}

static const char escape_letters[] = "nrt\\\"";
static const char escape_bytes[] = "\n\r\t\\\"";

static int escape_value(core_str_t line, size_t offset, size_t *width) {
    const char *letter;
    *width = 1;
    if (offset >= line.len) {
        return -1;
    }
    if (line.ptr[offset] == 'x') {
        *width = 3;
        return hex_pair(line, offset + 1u);
    }
    letter = line.ptr[offset] == '\0' ? NULL : strchr(escape_letters, line.ptr[offset]);
    return letter == NULL ? -1 : (unsigned char)escape_bytes[letter - escape_letters];
}

enum { BAD_ESCAPE = -1, CONTROL_BYTE = -2 };

static int quoted_value(core_str_t line, size_t *position) {
    unsigned char byte = (unsigned char)line.ptr[*position];
    size_t width = 0;
    int value = byte;
    if (byte == '\\') {
        value = escape_value(line, *position + 1u, &width);
        if (value < 0) {
            return BAD_ESCAPE;
        }
    } else if (byte < 0x20u || byte == 0x7Fu) {
        return CONTROL_BYTE;
    }
    *position += 1u + width;
    return value;
}

static bool quoted_byte(case_reader *reader, size_t *position, case_span *out) {
    int value = quoted_value(reader->line, position);
    char kept = (char)value;
    case_span piece;
    if (value == BAD_ESCAPE) {
        return case_reader_fail(reader, "a quoted text holds an escape other than \\\\, \\\", \\n, \\r, \\t and \\xHH");
    }
    if (value == CONTROL_BYTE) {
        return case_reader_fail(reader, "a quoted text holds a control byte; write it as \\xHH");
    }
    if (!case_reader_keep(reader, (core_str_t){&kept, 1}, &piece)) {
        return false;
    }
    out->len++;
    return true;
}

static bool read_quoted(case_reader *reader, case_span *out) {
    size_t position = reader->cursor + 1u;
    *out = (case_span){reader->file->text_len, 0};
    while (position < reader->line.len && reader->line.ptr[position] != '"') {
        if (!quoted_byte(reader, &position, out)) {
            return false;
        }
    }
    if (position >= reader->line.len) {
        return case_reader_fail(reader, "a quoted text has no closing quote");
    }
    reader->cursor = position + 1u;
    return true;
}

bool case_reader_word(case_reader *reader, const char *missing, case_span *out) {
    core_str_t word;
    if (reader->cursor < reader->line.len && reader->line.ptr[reader->cursor] == '"') {
        return read_quoted(reader, out);
    }
    return case_reader_bare(reader, missing, &word) && case_reader_keep(reader, word, out);
}

bool case_reader_step(case_reader *reader, case_kind kind, case_step **out) {
    case_file *file = reader->file;
    case_step *step;
    if (!reader->clock_set) {
        return case_reader_fail(reader, "a step comes before the first at line");
    }
    if (file->step_count >= CASE_STEPS) {
        return case_reader_fail(reader, "the case has more than 4096 steps");
    }
    step = &file->step[file->step_count];
    memset(step, 0, sizeof *step);
    step->kind = (uint32_t)kind;
    step->line = reader->number;
    step->time = reader->clock;
    file->step_count++;
    *out = step;
    return true;
}
