#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static const char *const ROLE_NAMES[] = {"plain", "reserved", "part", "count"};

static const char HEX_DIGITS[] = "0123456789abcdef";

enum { DECIMAL_DIGITS = 20 };

void evcat_line_start(evcat_line *line) {
    line->used = 0;
    line->fits = true;
    line->text[0] = '\0';
}

void evcat_line_bytes(evcat_line *line, const char *text, size_t bytes) {
    if (!line->fits || bytes >= sizeof line->text - line->used) {
        line->fits = false;
        return;
    }
    memcpy(line->text + line->used, text, bytes);
    line->used += bytes;
    line->text[line->used] = '\0';
}

void evcat_line_text(evcat_line *line, const char *text) {
    evcat_line_bytes(line, text, strlen(text));
}

void evcat_line_unsigned(evcat_line *line, uint64_t value) {
    char digits[DECIMAL_DIGITS];
    size_t count = 0;
    do {
        digits[DECIMAL_DIGITS - 1 - count] = (char)('0' + value % 10);
        value /= 10;
        count++;
    } while (value > 0);
    evcat_line_bytes(line, digits + DECIMAL_DIGITS - count, count);
}

void evcat_line_signed(evcat_line *line, int64_t value) {
    if (value >= 0) {
        evcat_line_unsigned(line, (uint64_t)value);
        return;
    }
    evcat_line_bytes(line, "-", 1);
    evcat_line_unsigned(line, (uint64_t)0 - (uint64_t)value);
}

void evcat_line_hex(evcat_line *line, const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        char pair[2] = {HEX_DIGITS[bytes[index] >> 4], HEX_DIGITS[bytes[index] & 0x0F]};
        evcat_line_bytes(line, pair, sizeof pair);
    }
}

static void line_name(evcat_line *line, const char *name) {
    evcat_line_bytes(line, name, evcat_name_bytes(name));
}

static void field_type(evcat_line *line, const ev_field *field) {
    evcat_line_text(line, evcat_scalar_name(field->scalar));
    if (field->count <= 1) return;
    evcat_line_text(line, "[");
    evcat_line_unsigned(line, field->count);
    evcat_line_text(line, "]");
}

static bool field_line(evcat_line *line, const char *keyword, const ev_field *field) {
    evcat_line_text(line, keyword);
    line_name(line, field->name);
    evcat_line_text(line, " ");
    field_type(line, field);
    evcat_line_text(line, " ");
    evcat_line_unsigned(line, field->offset);
    evcat_line_text(line, " ");
    evcat_line_unsigned(line, (uint64_t)evcat_scalar_bytes(field->scalar) * field->count);
    evcat_line_text(line, " ");
    evcat_line_text(line, ROLE_NAMES[(uint32_t)field->role % (EV_TAIL_COUNT + 1)]);
    evcat_line_text(line, "\n");
    return true;
}

static bool tail_line(const ev_entry *entry, evcat_line *line) {
    if (entry->tail == EV_TAIL_TEXT) {
        evcat_line_text(line, "tail text ");
        evcat_line_unsigned(line, entry->tail_max_bytes);
    } else if (entry->tail == EV_TAIL_RECORDS) {
        evcat_line_text(line, "tail records ");
        evcat_line_unsigned(line, entry->tail_max_bytes);
        evcat_line_text(line, " ");
        evcat_line_unsigned(line, entry->tail_record_bytes);
    } else {
        evcat_line_text(line, "tail none");
    }
    evcat_line_text(line, "\n");
    return true;
}

bool evcat_canonical_line(const ev_entry *entry, uint32_t index, evcat_line *line) {
    evcat_line_start(line);
    if (index == 0) {
        evcat_line_text(line, "entry ");
        line_name(line, entry->name);
        evcat_line_text(line, "\n");
        return true;
    }
    index -= 1;
    if (index < entry->field_count) return field_line(line, "field ", &entry->fields[index]);
    index -= entry->field_count;
    if (index == 0) return tail_line(entry, line);
    index -= 1;
    if (entry->tail != EV_TAIL_RECORDS || index >= entry->tail_field_count) return false;
    return field_line(line, "record ", &entry->tail_fields[index]);
}

size_t evcat_canonical(const ev_entry *entry, char *text, size_t cap) {
    size_t used = 0;
    evcat_line line;
    if (text == NULL || cap == 0) return 0;
    text[0] = '\0';
    if (evcat_entry_check(entry, NULL) != EVCAT_OK) return 0;
    for (uint32_t index = 0; evcat_canonical_line(entry, index, &line); index++) {
        if (!line.fits || line.used >= cap - used) {
            text[0] = '\0';
            return 0;
        }
        memcpy(text + used, line.text, line.used);
        used += line.used;
    }
    text[used] = '\0';
    return used;
}
