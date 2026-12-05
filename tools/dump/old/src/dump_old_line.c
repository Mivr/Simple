#include <string.h>

#include "tools/dump/old/dump_old.h"

enum { DECIMAL_DIGITS = 20, ESCAPE_BYTES = 4, PRINTABLE_FIRST = 0x20, PRINTABLE_LAST = 0x7e, NIBBLE_BITS = 4 };

static const char hex_digits[] = "0123456789abcdef";

static void append(dump_old_writer *writer, const char *bytes, size_t count) {
    if (writer->failure != DUMP_OLD_OK || !writer->open) return;
    if (count > DUMP_OLD_LINE_BYTES - writer->length) {
        writer->failure = DUMP_OLD_LINE_TOO_LONG;
        return;
    }
    memcpy(writer->text + writer->length, bytes, count);
    writer->length += count;
}

static void append_char(dump_old_writer *writer, char character) {
    append(writer, &character, 1);
}

static void append_cstr(dump_old_writer *writer, const char *text) {
    append(writer, text, strlen(text));
}

static void append_key(dump_old_writer *writer, const char *key) {
    append_char(writer, ' ');
    append_cstr(writer, key);
    append_char(writer, '=');
}

static void append_byte_hex(dump_old_writer *writer, uint8_t byte) {
    append_char(writer, hex_digits[byte >> NIBBLE_BITS]);
    append_char(writer, hex_digits[byte & 0x0fu]);
}

static void append_decimal(dump_old_writer *writer, uint64_t value) {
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

void dump_old_writer_init(dump_old_writer *writer, const dump_old_slices *slices, dump_old_sink sink) {
    memset(writer, 0, sizeof *writer);
    writer->slices = slices;
    writer->sink = sink;
}

void dump_old_families(dump_old_writer *writer, unsigned families) {
    writer->families = families;
}

void dump_old_begin(dump_old_writer *writer, const char *name) {
    if (writer->failure != DUMP_OLD_OK) return;
    writer->length = 0;
    writer->open = true;
    append_cstr(writer, name);
}

void dump_old_unsigned(dump_old_writer *writer, const char *key, uint64_t value) {
    append_key(writer, key);
    append_decimal(writer, value);
}

void dump_old_signed(dump_old_writer *writer, const char *key, int64_t value) {
    uint64_t magnitude = value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
    append_key(writer, key);
    if (value < 0) append_char(writer, '-');
    append_decimal(writer, magnitude);
}

void dump_old_hex(dump_old_writer *writer, const char *key, const uint8_t *bytes, size_t count) {
    append_key(writer, key);
    for (size_t index = 0; index < count; index++) append_byte_hex(writer, bytes[index]);
}

static bool printable(uint8_t byte) {
    return byte >= PRINTABLE_FIRST && byte <= PRINTABLE_LAST && byte != '"' && byte != '\\';
}

void dump_old_string(dump_old_writer *writer, const char *key, core_str_t text) {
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

void dump_old_text(dump_old_writer *writer, const char *key, const char *bytes, size_t capacity) {
    const char *end = capacity == 0 ? NULL : memchr(bytes, 0, capacity);
    size_t length = end == NULL ? capacity : (size_t)(end - bytes);
    dump_old_string(writer, key, (core_str_t){bytes, length});
}

void dump_old_end(dump_old_writer *writer) {
    if (writer->failure != DUMP_OLD_OK || !writer->open) return;
    writer->open = false;
    if (writer->sink.line == NULL || !writer->sink.line(writer->sink.context, (core_str_t){writer->text, writer->length})) {
        writer->failure = DUMP_OLD_SINK;
        return;
    }
    writer->lines++;
}

void dump_old_fail(dump_old_writer *writer, dump_old_rc failure) {
    if (writer->failure == DUMP_OLD_OK) writer->failure = failure;
}

dump_old_rc dump_old_status(const dump_old_writer *writer) {
    return writer->failure;
}

const void *dump_old_slice_any(dump_old_writer *writer, uint8_t slice, size_t *bytes) {
    const void *memory = NULL;
    *bytes = 0;
    if (writer->failure != DUMP_OLD_OK) return NULL;
    if (writer->slices != NULL && writer->slices->slice != NULL) {
        memory = writer->slices->slice(writer->slices->context, slice, bytes);
    }
    if (memory == NULL || *bytes == 0) {
        dump_old_fail(writer, DUMP_OLD_SLICE);
        return NULL;
    }
    return memory;
}

const void *dump_old_slice(dump_old_writer *writer, uint8_t slice, size_t bytes) {
    size_t found = 0;
    const void *memory = dump_old_slice_any(writer, slice, &found);
    if (memory != NULL && found != bytes) {
        dump_old_fail(writer, DUMP_OLD_SLICE);
        return NULL;
    }
    return memory;
}
