#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/src/lakeprint_text.h"

enum { LAKEPRINT_COMMIT_FIELDS = 3, LAKEPRINT_SYSTEM_FIELDS = 2, LAKEPRINT_ALIGN = 8, LAKEPRINT_MARKS_TEXT_BYTES = 256 };

static const char lakeprint_header_line[] = "lakemarks 1\n";
static const char lakeprint_commit_word[] = "commit ";
static const char lakeprint_system_word[] = "system ";

typedef struct marks_reader {
    const char *text;
    size_t length;
    size_t position;
} marks_reader;

static bool take_word(marks_reader *reader, const char *word) {
    size_t length = strlen(word);
    if (reader->length - reader->position < length) return false;
    if (memcmp(reader->text + reader->position, word, length) != 0) return false;
    reader->position += length;
    return true;
}

static bool digit_at(const marks_reader *reader, uint64_t *digit) {
    unsigned char character;
    if (reader->position >= reader->length) return false;
    character = (unsigned char)reader->text[reader->position];
    if (character < (unsigned char)'0' || character > (unsigned char)'9') return false;
    *digit = (uint64_t)(character - (unsigned char)'0');
    return true;
}

static bool take_number(marks_reader *reader, uint64_t *value) {
    size_t start = reader->position;
    uint64_t total = 0;
    uint64_t digit = 0;
    while (digit_at(reader, &digit)) {
        if (total > (UINT64_MAX - digit) / 10u) return false;
        total = total * 10u + digit;
        reader->position++;
    }
    if (reader->position == start) return false;
    if (reader->text[start] == '0' && reader->position - start > 1) return false;
    *value = total;
    return true;
}

static bool take_fields(marks_reader *reader, const char *word, uint64_t *values, uint32_t count) {
    uint32_t index;
    if (!take_word(reader, word)) return false;
    for (index = 0; index < count; index++) {
        if (index > 0 && !take_word(reader, " ")) return false;
        if (!take_number(reader, &values[index])) return false;
    }
    return take_word(reader, "\n");
}

static bool commit_placed(uint64_t offset, uint64_t group_number) {
    return offset >= RAWFILE_HEADER_BYTES && offset % LAKEPRINT_ALIGN == 0 && group_number > 0;
}

static bool take_commit(marks_reader *reader, lakeprint_marks *marks) {
    uint64_t values[LAKEPRINT_COMMIT_FIELDS];
    if (!take_fields(reader, lakeprint_commit_word, values, LAKEPRINT_COMMIT_FIELDS)) return false;
    if (!commit_placed(values[0], values[1]) || values[2] > UINT32_MAX) return false;
    marks->committed = true;
    marks->commit_offset = values[0];
    marks->group_number = values[1];
    marks->commit_crc = (uint32_t)values[2];
    return true;
}

static bool take_system(marks_reader *reader, lakeprint_marks *marks, uint64_t *last) {
    uint64_t values[LAKEPRINT_SYSTEM_FIELDS];
    if (!take_fields(reader, lakeprint_system_word, values, LAKEPRINT_SYSTEM_FIELDS)) return false;
    if (values[0] <= *last || values[0] >= LAKEPRINT_SYSTEMS) return false;
    *last = values[0];
    marks->marked[values[0]] = true;
    marks->seq[values[0]] = values[1];
    return true;
}

static bool read_lines(lakeprint_marks *marks, marks_reader *reader) {
    uint64_t last = 0;
    if (reader->length == 0) return true;
    if (!take_word(reader, lakeprint_header_line) || !take_commit(reader, marks)) return false;
    while (reader->position < reader->length) {
        if (!take_system(reader, marks, &last)) return false;
    }
    return true;
}

bool lakeprint_marks_read(lakeprint_marks *marks, const char *text, size_t length) {
    marks_reader reader = {text, length, 0};
    if (marks == NULL) return false;
    memset(marks, 0, sizeof *marks);
    if ((text == NULL && length > 0) || length > LAKEPRINT_MARKS_MAX_BYTES) return false;
    if (read_lines(marks, &reader)) return true;
    memset(marks, 0, sizeof *marks);
    return false;
}

static bool any_marked(const lakeprint_marks *marks) {
    uint32_t system;
    for (system = 0; system < LAKEPRINT_SYSTEMS; system++) {
        if (marks->marked[system]) return true;
    }
    return false;
}

static void put_fields(lakeprint_line *line, const char *word, const uint64_t *values, uint32_t count) {
    uint32_t index;
    lakeprint_put_text(line, word);
    for (index = 0; index < count; index++) {
        if (index > 0) lakeprint_put_char(line, ' ');
        lakeprint_put_u64(line, values[index]);
    }
    lakeprint_put_char(line, '\n');
}

static void put_marks(lakeprint_line *line, const lakeprint_marks *marks) {
    uint64_t commit[LAKEPRINT_COMMIT_FIELDS] = {marks->commit_offset, marks->group_number, marks->commit_crc};
    uint64_t system_fields[LAKEPRINT_SYSTEM_FIELDS];
    uint32_t system;
    lakeprint_put_text(line, lakeprint_header_line);
    put_fields(line, lakeprint_commit_word, commit, LAKEPRINT_COMMIT_FIELDS);
    for (system = 1; system < LAKEPRINT_SYSTEMS; system++) {
        if (!marks->marked[system]) continue;
        system_fields[0] = system;
        system_fields[1] = marks->seq[system];
        put_fields(line, lakeprint_system_word, system_fields, LAKEPRINT_SYSTEM_FIELDS);
    }
}

bool lakeprint_marks_write(const lakeprint_marks *marks, lakeprint_write_fn write, void *context) {
    lakeprint_sink sink = {write, context};
    char text[LAKEPRINT_MARKS_TEXT_BYTES];
    lakeprint_line line;
    if (marks == NULL || write == NULL || marks->marked[0]) return false;
    if (!marks->committed) return !any_marked(marks);
    if (!commit_placed(marks->commit_offset, marks->group_number)) return false;
    lakeprint_line_start(&line, sink, text, sizeof text);
    put_marks(&line, marks);
    return lakeprint_line_end(&line);
}
