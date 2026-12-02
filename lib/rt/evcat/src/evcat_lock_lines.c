#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static uint16_t ranged_tail_count(const ev_entry *entry) {
    if (entry->tail != EV_TAIL_RECORDS) return 0;
    return entry->tail_field_count;
}

static const ev_field *nth_bounded(const ev_field *fields, uint16_t count, uint32_t *index) {
    for (uint16_t position = 0; position < count; position++) {
        if (!fields[position].bounded) continue;
        if (*index == 0) return &fields[position];
        *index -= 1;
    }
    return NULL;
}

static const ev_field *range_field(const ev_entry *entry, uint32_t index, bool *in_tail) {
    const ev_field *field = nth_bounded(entry->fields, entry->field_count, &index);
    *in_tail = field == NULL;
    if (field != NULL) return field;
    return nth_bounded(entry->tail_fields, ranged_tail_count(entry), &index);
}

uint32_t evcat_range_count(const ev_entry *entry) {
    uint32_t count = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) count += entry->fields[index].bounded ? 1 : 0;
    for (uint16_t index = 0; index < ranged_tail_count(entry); index++) count += entry->tail_fields[index].bounded ? 1 : 0;
    return count;
}

bool evcat_range_line(const ev_entry *entry, uint32_t index, evcat_line *line) {
    bool in_tail = false;
    const ev_field *field = range_field(entry, index, &in_tail);
    evcat_line_start(line);
    if (field == NULL) return false;
    evcat_line_text(line, in_tail ? "range record " : "range field ");
    evcat_line_bytes(line, field->name, evcat_name_bytes(field->name));
    evcat_line_text(line, " ");
    evcat_line_signed(line, field->low);
    evcat_line_text(line, " ");
    evcat_line_signed(line, field->high);
    return line->fits;
}

bool evcat_entry_line(const ev_entry *entry, uint16_t index, evcat_line *line) {
    uint8_t hash[EVCAT_HASH_BYTES];
    evcat_line_start(line);
    if (!evcat_entry_hash(entry, hash)) return false;
    evcat_line_unsigned(line, index);
    evcat_line_text(line, " ");
    evcat_line_bytes(line, entry->name, evcat_name_bytes(entry->name));
    evcat_line_text(line, " ");
    evcat_line_hex(line, hash, sizeof hash);
    return line->fits;
}

bool evcat_first_line(const ev_catalog *catalog, evcat_line *line) {
    evcat_line_start(line);
    evcat_line_text(line, "lock ");
    evcat_line_unsigned(line, EVCAT_LOCK_VERSION);
    evcat_line_text(line, " ");
    evcat_line_bytes(line, catalog->name, evcat_name_bytes(catalog->name));
    evcat_line_text(line, " ");
    if (catalog->scope == EV_SCOPE_LIBRARY) {
        evcat_line_text(line, "library");
    } else {
        evcat_line_unsigned(line, catalog->scope);
    }
    return line->fits;
}

bool evcat_head_line(const ev_catalog *catalog, uint16_t length, evcat_line *line) {
    uint8_t head[EVCAT_HASH_BYTES];
    evcat_line_start(line);
    if (!evcat_head(catalog, length, head)) return false;
    evcat_line_text(line, "head ");
    evcat_line_unsigned(line, length);
    evcat_line_text(line, " ");
    evcat_line_hex(line, head, sizeof head);
    return line->fits;
}
