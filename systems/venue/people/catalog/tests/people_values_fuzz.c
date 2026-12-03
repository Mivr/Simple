#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { BUFFER_BYTES = 4400, OWN_ENTRIES = 11 };

static const ev_entry *const entries[OWN_ENTRIES] = {
    &people_add_entry, &people_update_entry, &people_remove_entry, &people_added_entry,
    &people_named_entry, &people_email_set_entry, &people_removed_entry, &people_rejected_entry,
    &people_answered_entry, &people_seed_next_entry, &people_imported_call_entry};

static unsigned char buffer[BUFFER_BYTES];

static bool zeroes(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++)
        if (cursor[index] != 0) return false;
    return true;
}

static bool call_ok(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.caller >= CALL_CALLER_PERSON &&
           call->ticket.caller <= CALL_CALLER_LOGGED && call->ticket.reserved == 0 && call->address.system >= 1 &&
           call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1 && call->address.slot <= CALL_SLOT_MAX &&
           call->args_bytes <= CALL_ARGS_MAX;
}

static bool model_add(uint32_t length) {
    people_add add;
    if (length < sizeof add) return false;
    memcpy(&add, buffer, sizeof add);
    return call_ok(&add.call) && add.name_bytes <= 64 && add.email_bytes <= 64 && add.reserved == 0 &&
           length == sizeof add + add.name_bytes + add.email_bytes;
}

static bool model_update(uint32_t length) {
    people_update update;
    if (length < sizeof update) return false;
    memcpy(&update, buffer, sizeof update);
    return call_ok(&update.call) && update.person >= 1 && update.name_bytes <= 64 && update.email_bytes <= 64 &&
           update.name_given <= 1 && update.email_given <= 1 && zeroes(update.reserved, sizeof update.reserved) &&
           length == sizeof update + update.name_bytes + update.email_bytes;
}

static bool model_remove(uint32_t length) {
    people_remove remove;
    if (length != sizeof remove) return false;
    memcpy(&remove, buffer, sizeof remove);
    return call_ok(&remove.call) && remove.person >= 1 && remove.reserved == 0;
}

static bool model_added(uint32_t length) {
    people_added added;
    if (length < sizeof added) return false;
    memcpy(&added, buffer, sizeof added);
    return added.person >= 1 && added.name_bytes <= 64 && added.email_bytes <= 64 &&
           length == sizeof added + added.name_bytes + added.email_bytes;
}

static bool model_named(uint32_t length) {
    people_named named;
    if (length < sizeof named) return false;
    memcpy(&named, buffer, sizeof named);
    return named.person >= 1 && named.name_bytes >= 1 && named.name_bytes <= 64 && named.reserved == 0 &&
           length == sizeof named + named.name_bytes;
}

static bool model_email_set(uint32_t length) {
    people_email_set set;
    if (length < sizeof set) return false;
    memcpy(&set, buffer, sizeof set);
    return set.person >= 1 && set.email_bytes <= 64 && set.reserved == 0 && length == sizeof set + set.email_bytes;
}

static bool model_removed(uint32_t length) {
    people_removed removed;
    if (length != sizeof removed) return false;
    memcpy(&removed, buffer, sizeof removed);
    return removed.person >= 1 && removed.reserved == 0;
}

static bool model_rejected(uint32_t length) {
    people_rejected rejected;
    if (length != sizeof rejected) return false;
    memcpy(&rejected, buffer, sizeof rejected);
    return rejected.request >= 1 && rejected.request <= 4 && rejected.reason >= 1 && rejected.reason <= 7 &&
           rejected.reserved == 0;
}

static bool model_answered(uint32_t length) {
    people_answered answered;
    if (length < sizeof answered) return false;
    memcpy(&answered, buffer, sizeof answered);
    return call_ok(&answered.call) && answered.text_bytes <= 4096 && answered.outcome >= 1 && answered.outcome <= 5 &&
           answered.reason <= 7 && answered.include_removed <= 1 && answered.name_given <= 1 &&
           answered.email_given <= 1 && answered.reserved == 0 && length == sizeof answered + answered.text_bytes;
}

static bool model_seed_next(uint32_t length) {
    people_seed_next seed;
    if (length != sizeof seed) return false;
    memcpy(&seed, buffer, sizeof seed);
    return seed.next <= 128 && seed.done <= 1 && zeroes(seed.reserved, sizeof seed.reserved);
}

static bool model(size_t which, uint32_t length) {
    switch (which) {
        case 0: return model_add(length);
        case 1: return model_update(length);
        case 2: return model_remove(length);
        case 3: return model_added(length);
        case 4: return model_named(length);
        case 5: return model_email_set(length);
        case 6: return model_removed(length);
        case 7: return model_rejected(length);
        case 8: return model_answered(length);
        case 9: return model_seed_next(length);
        default: return length == sizeof(people_imported_call);
    }
}

static int64_t pick(uint8_t selector, int64_t low, int64_t high, int64_t raw) {
    switch (selector % 6u) {
        case 0: return low - 1;
        case 1: return high + 1;
        case 2: return low;
        case 3: return high;
        default: return low + (int64_t)((uint64_t)raw % (uint64_t)(high - low + 1));
    }
}

static void put(const ev_field *field, int64_t value) {
    static const size_t widths[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};
    size_t width = widths[field->scalar];
    if (field->offset + width <= sizeof buffer) memcpy(buffer + field->offset, &value, width);
}

static void clear_reserved(const ev_field *field) {
    static const size_t widths[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};
    size_t bytes = widths[field->scalar] * field->count;
    if (field->offset + bytes <= sizeof buffer) memset(buffer + field->offset, 0, bytes);
}

static uint32_t shape(const ev_entry *entry, const uint8_t *data, size_t size) {
    uint32_t tail = 0;
    for (uint16_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        uint8_t selector = data[index % size];
        int64_t value;
        if (field->role == EV_RESERVED) clear_reserved(field);
        if (!field->bounded) continue;
        value = pick(selector, field->low, field->high, (int64_t)selector * 977 + index);
        put(field, value);
        if (field->role == EV_TAIL_PART && value >= 0 && value <= field->high) tail += (uint32_t)value;
    }
    return entry->fixed_bytes + tail;
}

static void run_one(size_t which, const uint8_t *data, size_t size, bool shaped) {
    uint32_t length = (uint32_t)(size - 2 < BUFFER_BYTES ? size - 2 : BUFFER_BYTES);
    bool accepted;
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + 2, size - 2 < BUFFER_BYTES ? size - 2 : BUFFER_BYTES);
    if (shaped) length = shape(entries[which], data + 2, size - 2 > 0 ? size - 2 : 1);
    if (length > BUFFER_BYTES) length = BUFFER_BYTES;
    accepted = evcat_layout(entries[which], buffer, length) == EVCAT_VALID &&
               evcat_values(entries[which], buffer, length) == EVCAT_VALID;
    if (accepted != model(which, length)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3) return 0;
    run_one(data[0] % OWN_ENTRIES, data, size, (data[1] & 1u) != 0);
    return 0;
}
