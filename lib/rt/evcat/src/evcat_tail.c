#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

typedef struct role_tally {
    uint32_t parts;
    uint32_t counts;
} role_tally;

static role_tally tally_roles(const ev_entry *entry) {
    role_tally tally = {0, 0};
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) tally.parts++;
        if (entry->fields[index].role == EV_TAIL_COUNT) tally.counts++;
    }
    return tally;
}

static bool none_holds(const ev_entry *entry, role_tally tally) {
    bool sizes = entry->tail_max_bytes == 0 && entry->tail_record_bytes == 0;
    return sizes && entry->tail_field_count == 0 && tally.parts == 0 && tally.counts == 0;
}

static bool text_holds(const ev_entry *entry, role_tally tally) {
    bool sizes = entry->tail_max_bytes > 0 && entry->tail_record_bytes == 0;
    return sizes && entry->tail_field_count == 0 && tally.parts > 0 && tally.counts == 0;
}

static bool records_hold(const ev_entry *entry, role_tally tally) {
    if (tally.counts != 1 || tally.parts != 0 || entry->tail_record_bytes == 0) return false;
    return entry->tail_max_bytes % entry->tail_record_bytes == 0;
}

static bool form_holds(const ev_entry *entry) {
    role_tally tally = tally_roles(entry);
    switch (entry->tail) {
    case EV_TAIL_NONE: return none_holds(entry, tally);
    case EV_TAIL_TEXT: return text_holds(entry, tally);
    case EV_TAIL_RECORDS: return records_hold(entry, tally);
    default: return false;
    }
}

evcat_rc evcat_tail_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    (void)report;
    if (!form_holds(entry)) return EVCAT_TAIL;
    if (entry->tail != EV_TAIL_NONE && entry->fixed_bytes % EV_ALIGN != 0) return EVCAT_TAIL;
    return EVCAT_OK;
}
