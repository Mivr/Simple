#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/print/src/lakeprint_text.h"

enum { LAKEPRINT_DECIMAL_BYTES = 20 };

static const char lakeprint_hex_digits[] = "0123456789abcdef";

static void flush(lakeprint_line *line) {
    if (line->used > 0 && !line->failed) line->failed = !line->sink.write(line->sink.context, line->text, line->used);
    line->used = 0;
}

void lakeprint_line_start(lakeprint_line *line, lakeprint_sink sink, char *text, uint32_t capacity) {
    line->sink = sink;
    line->text = text;
    line->capacity = capacity;
    line->used = 0;
    line->failed = false;
}

void lakeprint_put_char(lakeprint_line *line, char character) {
    if (line->used >= line->capacity) flush(line);
    line->text[line->used] = character;
    line->used++;
}

void lakeprint_put_text(lakeprint_line *line, const char *text) {
    size_t index;
    for (index = 0; text[index] != '\0'; index++) lakeprint_put_char(line, text[index]);
}

void lakeprint_put_u64(lakeprint_line *line, uint64_t value) {
    char reversed[LAKEPRINT_DECIMAL_BYTES];
    uint32_t count = 0;
    uint64_t left = value;
    do {
        reversed[count] = lakeprint_hex_digits[left % 10u];
        count++;
        left /= 10u;
    } while (left > 0);
    while (count > 0) {
        count--;
        lakeprint_put_char(line, reversed[count]);
    }
}

void lakeprint_put_i64(lakeprint_line *line, int64_t value) {
    uint64_t magnitude;
    if (value >= 0) {
        lakeprint_put_u64(line, (uint64_t)value);
        return;
    }
    magnitude = (uint64_t)0 - (uint64_t)value;
    lakeprint_put_char(line, '-');
    lakeprint_put_u64(line, magnitude);
}

void lakeprint_put_hex(lakeprint_line *line, const unsigned char *bytes, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        lakeprint_put_char(line, lakeprint_hex_digits[bytes[index] >> 4]);
        lakeprint_put_char(line, lakeprint_hex_digits[bytes[index] & 0x0Fu]);
    }
}

bool lakeprint_line_end(lakeprint_line *line) {
    flush(line);
    return !line->failed;
}
