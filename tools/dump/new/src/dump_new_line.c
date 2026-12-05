#include <string.h>

#include "tools/dump/new/dump_new.h"

enum { DECIMAL_DIGITS = 20, ESCAPE_BYTES = 4, PRINTABLE_FIRST = 0x20, PRINTABLE_LAST = 0x7e, NIBBLE_BITS = 4 };

static const char hex_digits[] = "0123456789abcdef";

static void append(dump_new_writer *writer, const char *bytes, size_t count) {
    if (writer->failure != DUMP_NEW_OK || !writer->open) return;
    if (count > DUMP_NEW_LINE_BYTES - writer->length) {
        writer->failure = DUMP_NEW_LINE_TOO_LONG;
        return;
    }
    memcpy(writer->text + writer->length, bytes, count);
    writer->length += count;
}

static void append_char(dump_new_writer *writer, char character) {
    append(writer, &character, 1);
}

static void append_cstr(dump_new_writer *writer, const char *text) {
    append(writer, text, strlen(text));
}

static void append_key(dump_new_writer *writer, const char *key) {
    append_char(writer, ' ');
    append_cstr(writer, key);
    append_char(writer, '=');
}

static void append_byte_hex(dump_new_writer *writer, uint8_t byte) {
    append_char(writer, hex_digits[byte >> NIBBLE_BITS]);
    append_char(writer, hex_digits[byte & 0x0fu]);
}

static void append_decimal(dump_new_writer *writer, uint64_t value) {
    char reversed[DECIMAL_DIGITS];
    char forward[DECIMAL_DIGITS];
    size_t count = 0;
    do {
        reversed[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0);
    for (size_t index = 0; index < count; index++) forward[index] = reversed[count - 1u - index];
    append(writer, forward, count);
}

void dump_new_writer_init(dump_new_writer *writer, const evreplay *replay, dump_new_sink sink) {
    memset(writer, 0, sizeof *writer);
    writer->replay = replay;
    writer->sink = sink;
}

void dump_new_families(dump_new_writer *writer, unsigned families) {
    writer->families = families;
}

void dump_new_begin(dump_new_writer *writer, const char *name) {
    if (writer->failure != DUMP_NEW_OK) return;
    writer->length = 0;
    writer->open = true;
    append_cstr(writer, name);
}

void dump_new_unsigned(dump_new_writer *writer, const char *key, uint64_t value) {
    append_key(writer, key);
    append_decimal(writer, value);
}

void dump_new_signed(dump_new_writer *writer, const char *key, int64_t value) {
    uint64_t magnitude = value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
    append_key(writer, key);
    if (value < 0) append_char(writer, '-');
    append_decimal(writer, magnitude);
}

void dump_new_hex(dump_new_writer *writer, const char *key, const uint8_t *bytes, size_t count) {
    append_key(writer, key);
    for (size_t index = 0; index < count; index++) append_byte_hex(writer, bytes[index]);
}

static bool printable(uint8_t byte) {
    return byte >= PRINTABLE_FIRST && byte <= PRINTABLE_LAST && byte != '"' && byte != '\\';
}

void dump_new_string(dump_new_writer *writer, const char *key, core_str_t text) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    append_key(writer, key);
    append_char(writer, '"');
    for (size_t index = 0; index < text.len; index++) {
        if (printable(bytes[index])) {
            append_char(writer, (char)bytes[index]);
            continue;
        }
        append_cstr(writer, "\\x");
        append_byte_hex(writer, bytes[index]);
    }
    append_char(writer, '"');
}

void dump_new_text(dump_new_writer *writer, const char *key, const char *bytes, size_t capacity) {
    const char *end = capacity == 0 ? NULL : memchr(bytes, 0, capacity);
    size_t length = end == NULL ? capacity : (size_t)(end - bytes);
    dump_new_string(writer, key, (core_str_t){bytes, length});
}

void dump_new_end(dump_new_writer *writer) {
    if (writer->failure != DUMP_NEW_OK || !writer->open) return;
    writer->open = false;
    if (writer->sink.line == NULL || !writer->sink.line(writer->sink.context, (core_str_t){writer->text, writer->length})) {
        writer->failure = DUMP_NEW_SINK;
        return;
    }
    writer->lines++;
}

void dump_new_fail(dump_new_writer *writer, dump_new_rc failure) {
    if (writer->failure == DUMP_NEW_OK) writer->failure = failure;
}

dump_new_rc dump_new_status(const dump_new_writer *writer) {
    return writer->failure;
}
