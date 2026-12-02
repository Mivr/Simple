#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evinbox/src/evinbox_internal.h"

static bool system_limits(const evplan *plan, uint16_t system, uint32_t *cap, uint32_t *inputs) {
    const ev_system *declared;
    if (plan == NULL || system >= evplan_system_count(plan)) return false;
    declared = plan->application->systems[system];
    if (declared->inbox_bytes > EV_MAX_INBOX_BYTES || declared->inbox_inputs > EV_MAX_INBOX_INPUTS) return false;
    *cap = (uint32_t)(((uint64_t)declared->inbox_bytes + EV_ALIGN - 1) / EV_ALIGN * EV_ALIGN);
    *inputs = declared->inbox_inputs;
    return true;
}

bool evinbox_storage_sound(const evinbox *inbox) {
    uint32_t cap = 0;
    uint32_t inputs = 0;
    if (inbox == NULL || inbox->bytes == NULL) return false;
    if (!system_limits(inbox->plan, inbox->system, &cap, &inputs)) return false;
    return inbox->cap == cap && inbox->max_entries == inputs;
}

bool evinbox_fields_sound(const evinbox *inbox) {
    if (!evinbox_storage_sound(inbox)) return false;
    if (inbox->first > inbox->cap || inbox->end > inbox->cap) return false;
    if (inbox->first % EV_ALIGN != 0 || inbox->end % EV_ALIGN != 0) return false;
    if (inbox->entries > inbox->max_entries) return false;
    return inbox->entries > 0 || (inbox->first == 0 && inbox->end == 0);
}

uint64_t evinbox_entry_bytes(uint32_t len) {
    return EVINBOX_HEADER_BYTES + ((uint64_t)len + EV_ALIGN - 1) / EV_ALIGN * EV_ALIGN;
}

bool evinbox_read_header(const evinbox *inbox, uint32_t offset, evinbox_header *header) {
    if ((uint64_t)offset + EVINBOX_HEADER_BYTES > inbox->cap) return false;
    memcpy(header, inbox->bytes + offset, EVINBOX_HEADER_BYTES);
    return true;
}

bool evinbox_front(const evinbox *inbox, evinbox_header *header) {
    uint64_t limit;
    if (!evinbox_fields_sound(inbox) || inbox->entries == 0) return false;
    if (!evinbox_read_header(inbox, inbox->first, header)) return false;
    if (header->kind == 0 || header->zero != 0 || header->len > EV_MAX_PAYLOAD_BYTES) return false;
    limit = inbox->first < inbox->end ? inbox->end : inbox->cap;
    return (uint64_t)inbox->first + evinbox_entry_bytes(header->len) <= limit;
}

bool evinbox_sound(const evinbox *inbox) {
    evinbox_header header;
    if (!evinbox_fields_sound(inbox)) return false;
    return inbox->entries == 0 || evinbox_front(inbox, &header);
}

void evinbox_clear(evinbox *inbox) {
    if (inbox == NULL) return;
    if (evinbox_storage_sound(inbox)) memset(inbox->bytes, 0, inbox->cap);
    inbox->first = 0;
    inbox->end = 0;
    inbox->entries = 0;
    inbox->inbox_next = true;
}

bool evinbox_init(evinbox *inbox, const evplan *plan, uint16_t system, unsigned char *bytes) {
    uint32_t cap = 0;
    uint32_t inputs = 0;
    if (inbox == NULL || bytes == NULL || (uintptr_t)bytes % EV_ALIGN != 0) return false;
    if (!system_limits(plan, system, &cap, &inputs)) return false;
    *inbox = (evinbox){.plan = plan, .system = system, .bytes = bytes, .cap = cap, .max_entries = inputs};
    evinbox_clear(inbox);
    return true;
}

bool evinbox_peek(const evinbox *inbox, evinbox_entry *entry) {
    evinbox_header header;
    if (entry == NULL || !evinbox_front(inbox, &header)) return false;
    entry->kind = header.kind;
    entry->len = header.len;
    entry->payload = inbox->bytes + inbox->first + EVINBOX_HEADER_BYTES;
    return true;
}

static void advance(evinbox *inbox, uint64_t size) {
    evinbox_header header = {0, 0, 0};
    if (inbox->entries == 0) {
        inbox->first = 0;
        inbox->end = 0;
        return;
    }
    inbox->first += (uint32_t)size;
    if (!evinbox_read_header(inbox, inbox->first, &header) || header.kind == 0) inbox->first = 0;
}

void evinbox_take(evinbox *inbox) {
    evinbox_header header;
    uint64_t size;
    if (inbox == NULL || inbox->entries == 0) return;
    if (!evinbox_front(inbox, &header)) {
        evinbox_clear(inbox);
        inbox->inbox_next = false;
        return;
    }
    size = evinbox_entry_bytes(header.len);
    memset(inbox->bytes + inbox->first, 0, size);
    inbox->entries--;
    inbox->inbox_next = false;
    advance(inbox, size);
}

void evinbox_link_taken(evinbox *inbox) {
    if (inbox != NULL) inbox->inbox_next = true;
}

bool evinbox_first(const evinbox *inbox, bool link_ready) {
    return inbox != NULL && inbox->entries > 0 && (!link_ready || inbox->inbox_next);
}

uint32_t evinbox_count(const evinbox *inbox) {
    return inbox == NULL ? 0 : inbox->entries;
}
