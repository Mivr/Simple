#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { BUFFER_BYTES = 4400, OWN_ENTRIES = 8 };

static const ev_entry *const entries[OWN_ENTRIES] = {
    &notify_raise_entry, &notify_opened_entry, &notify_rejected_entry, &notify_refused_entry, &notify_done_entry,
    &notify_mark_done_entry, &notify_answered_entry, &notify_imported_call_entry};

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

static bool model_raise(uint32_t length) {
    notify_raise raise;
    if (length < sizeof raise) return false;
    memcpy(&raise, buffer, sizeof raise);
    return raise.kind >= 0x0601 && raise.kind <= 0x1005 && raise.title_bytes >= 1 && raise.title_bytes <= 32 &&
           raise.night >= 0 && length == sizeof raise + raise.title_bytes;
}

static bool model_opened(uint32_t length) {
    notify_opened opened;
    if (length < sizeof opened) return false;
    memcpy(&opened, buffer, sizeof opened);
    return opened.kind >= 0x0601 && opened.kind <= 0x1005 && opened.title_bytes >= 1 && opened.title_bytes <= 32 &&
           opened.night >= 0 && length == sizeof opened + opened.title_bytes;
}

static bool model_rejected(uint32_t length) {
    notify_rejected rejected;
    if (length != sizeof rejected) return false;
    memcpy(&rejected, buffer, sizeof rejected);
    return rejected.kind >= 0x0601 && rejected.kind <= 0x1005 && rejected.reason >= 1 && rejected.reason <= 9 &&
           rejected.reserved == 0;
}

static bool model_refused(uint32_t length) {
    notify_refused refused;
    if (length != sizeof refused) return false;
    memcpy(&refused, buffer, sizeof refused);
    return refused.request >= 1 && refused.request <= 2 && refused.reason >= 1 && refused.reason <= 8 &&
           refused.reserved == 0;
}

static bool model_done(uint32_t length) {
    notify_done done;
    if (length < sizeof done) return false;
    memcpy(&done, buffer, sizeof done);
    return done.notification >= 1 && done.notification <= 2048 && done.person >= 1 && done.note_bytes <= 160 && zeroes(done.reserved, sizeof done.reserved) &&
           length == sizeof done + done.note_bytes;
}

static bool model_mark_done(uint32_t length) {
    notify_mark_done mark;
    if (length < sizeof mark) return false;
    memcpy(&mark, buffer, sizeof mark);
    return call_ok(&mark.call) && mark.notification >= 1 && mark.notification <= 2048 && mark.note_bytes <= 160 && mark.reserved == 0 &&
           length == sizeof mark + mark.note_bytes;
}

static bool answered_ranges_ok(const notify_answered *answered) {
    return answered->notification <= 2048 && answered->from_day >= 0 && answered->to_day >= 0 && answered->offset <= 2048 &&
           answered->text_bytes <= 4096 && answered->outcome >= 1 && answered->outcome <= 5 && answered->reason <= 9 &&
           answered->show <= 3 && answered->note_given <= 1;
}

static bool model_answered(uint32_t length) {
    notify_answered answered;
    if (length < sizeof answered) return false;
    memcpy(&answered, buffer, sizeof answered);
    return call_ok(&answered.call) && answered_ranges_ok(&answered) && answered.reserved == 0 &&
           length == sizeof answered + answered.text_bytes;
}

static bool model_imported_call(uint32_t length) {
    return length == sizeof(notify_imported_call);
}

static bool model(size_t which, uint32_t length) {
    static bool (*const models[OWN_ENTRIES])(uint32_t) = {
        model_raise, model_opened, model_rejected, model_refused, model_done, model_mark_done, model_answered, model_imported_call};
    return models[which](length);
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
