#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

void evcat_report_set(evcat_report *report, evcat_rc result, uint16_t field, bool in_tail) {
    report->result = result;
    report->field = field;
    report->in_tail = in_tail;
}

typedef struct field_part {
    const ev_field *fields;
    uint64_t bytes;
    uint16_t count;
    bool in_tail;
} field_part;

static field_part fixed_part(const ev_entry *entry) {
    field_part part = {entry->fields, entry->fixed_bytes, entry->field_count, false};
    return part;
}

static field_part tail_part(const ev_entry *entry) {
    field_part part = {entry->tail_fields, entry->tail_record_bytes, entry->tail_field_count, true};
    return part;
}

static evcat_rc each_in_part(field_part part, evcat_field_rule rule, evcat_report *report) {
    for (uint16_t index = 0; index < part.count; index++) {
        evcat_rc verdict = rule(part.fields, index, part.in_tail);
        if (verdict != EVCAT_OK) {
            evcat_report_set(report, verdict, index, part.in_tail);
            return verdict;
        }
    }
    return EVCAT_OK;
}

evcat_rc evcat_each_field(const ev_entry *entry, evcat_field_rule rule, evcat_report *report) {
    evcat_rc fixed_verdict = each_in_part(fixed_part(entry), rule, report);
    if (fixed_verdict != EVCAT_OK) return fixed_verdict;
    return each_in_part(tail_part(entry), rule, report);
}

evcat_rc evcat_field_name_rule(const ev_field *fields, uint16_t index, bool in_tail) {
    (void)in_tail;
    if (evcat_name_words(fields[index].name) == 0) return EVCAT_FIELD_NAME;
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        if (evcat_same_name(fields[earlier].name, fields[index].name)) return EVCAT_FIELD_TWICE;
    }
    return EVCAT_OK;
}

evcat_rc evcat_field_scalar_rule(const ev_field *fields, uint16_t index, bool in_tail) {
    (void)in_tail;
    if (evcat_scalar_bytes(fields[index].scalar) == 0 || fields[index].count == 0) return EVCAT_SCALAR;
    return EVCAT_OK;
}

evcat_rc evcat_field_alignment_rule(const ev_field *fields, uint16_t index, bool in_tail) {
    (void)in_tail;
    if (fields[index].offset % evcat_scalar_bytes(fields[index].scalar) != 0) return EVCAT_ALIGNMENT;
    return EVCAT_OK;
}

static bool small_unsigned(const ev_field *field) {
    return field->scalar == EV_U8 || field->scalar == EV_U16 || field->scalar == EV_U32;
}

static bool zero_capable(const ev_field *field) {
    return !evcat_scalar_signed(field->scalar) && field->scalar != EV_CHAR;
}

evcat_rc evcat_field_role_rule(const ev_field *fields, uint16_t index, bool in_tail) {
    const ev_field *field = &fields[index];
    switch (field->role) {
    case EV_PLAIN: return EVCAT_OK;
    case EV_RESERVED: return zero_capable(field) ? EVCAT_OK : EVCAT_ROLE;
    case EV_TAIL_PART:
    case EV_TAIL_COUNT: return !in_tail && small_unsigned(field) && field->count == 1 ? EVCAT_OK : EVCAT_ROLE;
    default: return EVCAT_ROLE;
    }
}

static int64_t scalar_low(ev_scalar scalar) {
    uint32_t bits = evcat_scalar_bytes(scalar) * 8;
    if (!evcat_scalar_signed(scalar)) return 0;
    if (bits == 64) return INT64_MIN;
    return -((int64_t)1 << (bits - 1));
}

static int64_t scalar_high(ev_scalar scalar) {
    uint32_t bits = evcat_scalar_bytes(scalar) * 8;
    if (bits == 64) return INT64_MAX;
    if (evcat_scalar_signed(scalar)) return ((int64_t)1 << (bits - 1)) - 1;
    return ((int64_t)1 << bits) - 1;
}

evcat_rc evcat_field_range_rule(const ev_field *fields, uint16_t index, bool in_tail) {
    const ev_field *field = &fields[index];
    (void)in_tail;
    if (!field->bounded) return EVCAT_OK;
    if (field->scalar == EV_CHAR || field->low > field->high) return EVCAT_RANGE;
    if (field->low < scalar_low(field->scalar) || field->high > scalar_high(field->scalar)) return EVCAT_RANGE;
    return EVCAT_OK;
}

static evcat_rc cover(field_part part, evcat_report *report) {
    uint64_t next = 0;
    for (uint16_t index = 0; index < part.count; index++) {
        if (part.fields[index].offset != next) {
            evcat_report_set(report, EVCAT_PADDING, index, part.in_tail);
            return EVCAT_PADDING;
        }
        next += (uint64_t)evcat_scalar_bytes(part.fields[index].scalar) * part.fields[index].count;
    }
    if (next == part.bytes) return EVCAT_OK;
    evcat_report_set(report, EVCAT_PADDING, EVCAT_NO_INDEX, part.in_tail);
    return EVCAT_PADDING;
}

evcat_rc evcat_padding_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    evcat_rc fixed_verdict = cover(fixed_part(entry), report);
    (void)place;
    if (fixed_verdict != EVCAT_OK || entry->tail != EV_TAIL_RECORDS) return fixed_verdict;
    return cover(tail_part(entry), report);
}
