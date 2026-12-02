#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evinbox/src/evinbox_internal.h"

static evinbox_rc check_payload(const ev_entry *declared, const evinbox_entry *entry) {
    if (entry->len > EV_MAX_PAYLOAD_BYTES) return EVINBOX_INVALID;
    if (evcat_layout(declared, entry->payload, entry->len) != EVCAT_VALID) return EVINBOX_INVALID;
    if (evcat_values(declared, entry->payload, entry->len) != EVCAT_VALID) return EVINBOX_INVALID;
    return EVINBOX_OK;
}

static evinbox_rc check(const evinbox *inbox, const evinbox_entry *entry) {
    const evplan_kind *kind;
    if (!evinbox_fields_sound(inbox) || entry == NULL) return EVINBOX_ARG;
    if (entry->payload == NULL && entry->len > 0) return EVINBOX_ARG;
    kind = evplan_kind_of(inbox->plan, inbox->system, entry->kind);
    if (kind == NULL || entry->kind == EV_KIND_STARTED || (kind->flags & EVPLAN_INPUT) == 0) return EVINBOX_NOT_INPUT;
    if (kind->entry == NULL) return EVINBOX_NOT_INPUT;
    return check_payload(kind->entry, entry);
}

static bool place(const evinbox *inbox, uint64_t size, uint32_t *offset) {
    *offset = 0;
    if (inbox->entries >= inbox->max_entries) return false;
    if (inbox->entries == 0) return size <= inbox->cap;
    if (inbox->first < inbox->end) {
        if ((uint64_t)inbox->end + size <= inbox->cap) {
            *offset = inbox->end;
            return true;
        }
        return size <= inbox->first;
    }
    *offset = inbox->end;
    return (uint64_t)inbox->end + size <= inbox->first;
}

static void store(evinbox *inbox, uint32_t offset, const evinbox_entry *entry, uint64_t size) {
    evinbox_header header = {.kind = entry->kind, .zero = 0, .len = entry->len};
    bool wraps = inbox->entries > 0 && offset == 0 && inbox->first < inbox->end;
    if (wraps) memset(inbox->bytes + inbox->end, 0, inbox->cap - inbox->end);
    memset(inbox->bytes + offset, 0, size);
    memcpy(inbox->bytes + offset, &header, EVINBOX_HEADER_BYTES);
    if (entry->len > 0) memcpy(inbox->bytes + offset + EVINBOX_HEADER_BYTES, entry->payload, entry->len);
    if (inbox->entries == 0) inbox->first = offset;
    inbox->end = offset + (uint32_t)size;
    inbox->entries++;
}

evinbox_rc evinbox_push(evinbox *inbox, const evinbox_entry *entry) {
    evinbox_rc result = check(inbox, entry);
    uint64_t size;
    uint32_t offset;
    if (result != EVINBOX_OK) return result;
    size = evinbox_entry_bytes(entry->len);
    if (!place(inbox, size, &offset)) return EVINBOX_FULL;
    store(inbox, offset, entry, size);
    return EVINBOX_OK;
}
