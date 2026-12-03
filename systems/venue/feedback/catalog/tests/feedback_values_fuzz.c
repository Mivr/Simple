#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { BUFFER_BYTES = 4400, OWN_ENTRIES = 10 };

static const ev_entry *const entries[OWN_ENTRIES] = {
    &feedback_open_entry, &feedback_edit_entry, &feedback_set_status_entry, &feedback_comment_entry,
    &feedback_opened_entry, &feedback_edited_entry, &feedback_status_set_entry, &feedback_commented_entry,
    &feedback_rejected_entry, &feedback_answered_entry};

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

static bool model_open(uint32_t length) {
    feedback_open open;
    if (length < sizeof open) return false;
    memcpy(&open, buffer, sizeof open);
    return call_ok(&open.call) && open.title_bytes <= 160 && open.body_bytes <= 4096 && open.kind >= 1 && open.kind <= 2 &&
           zeroes(open.reserved, sizeof open.reserved) && length == sizeof open + open.title_bytes + open.body_bytes;
}

static bool model_edit(uint32_t length) {
    feedback_edit edit;
    if (length < sizeof edit) return false;
    memcpy(&edit, buffer, sizeof edit);
    return call_ok(&edit.call) && edit.request >= 1 && edit.title_bytes <= 160 && edit.body_bytes <= 4096 &&
           edit.edits >= 1 && edit.edits <= 3 && zeroes(edit.reserved, sizeof edit.reserved) &&
           length == sizeof edit + edit.title_bytes + edit.body_bytes;
}

static bool model_set_status(uint32_t length) {
    feedback_set_status set;
    if (length < sizeof set) return false;
    memcpy(&set, buffer, sizeof set);
    return call_ok(&set.call) && set.request >= 1 && set.note_bytes <= 48 && set.status >= 1 && set.status <= 8 &&
           zeroes(set.reserved, sizeof set.reserved) && length == sizeof set + set.note_bytes;
}

static bool model_comment(uint32_t length) {
    feedback_comment comment;
    if (length < sizeof comment) return false;
    memcpy(&comment, buffer, sizeof comment);
    return call_ok(&comment.call) && comment.request >= 1 && comment.text_bytes <= 1024 && comment.reserved == 0 &&
           length == sizeof comment + comment.text_bytes;
}

static bool model_opened(uint32_t length) {
    feedback_opened opened;
    if (length < sizeof opened) return false;
    memcpy(&opened, buffer, sizeof opened);
    return opened.request >= 1 && opened.author >= 1 && opened.title_bytes <= 160 && opened.body_bytes <= 4096 &&
           opened.kind >= 1 && opened.kind <= 2 && opened.missing <= 3 && opened.reserved == 0 &&
           length == sizeof opened + opened.title_bytes + opened.body_bytes;
}

static bool model_edited(uint32_t length) {
    feedback_edited edited;
    if (length < sizeof edited) return false;
    memcpy(&edited, buffer, sizeof edited);
    return edited.request >= 1 && edited.editor >= 1 && edited.title_bytes <= 160 && edited.body_bytes <= 4096 &&
           edited.edits >= 1 && edited.edits <= 3 && edited.missing <= 3 && edited.reserved == 0 &&
           length == sizeof edited + edited.title_bytes + edited.body_bytes;
}

static bool model_status_set(uint32_t length) {
    feedback_status_set set;
    if (length < sizeof set) return false;
    memcpy(&set, buffer, sizeof set);
    return set.request >= 1 && set.changer >= 1 && set.note_bytes <= 48 && set.status >= 1 && set.status <= 8 &&
           set.from_status >= 1 && set.from_status <= 8 && length == sizeof set + set.note_bytes;
}

static bool model_commented(uint32_t length) {
    feedback_commented commented;
    if (length < sizeof commented) return false;
    memcpy(&commented, buffer, sizeof commented);
    return commented.comment >= 1 && commented.request >= 1 && commented.author >= 1 && commented.text_bytes <= 1024 &&
           commented.missing <= 1 && commented.reserved == 0 && length == sizeof commented + commented.text_bytes;
}

static bool model_rejected(uint32_t length) {
    feedback_rejected rejected;
    if (length != sizeof rejected) return false;
    memcpy(&rejected, buffer, sizeof rejected);
    return rejected.command >= 1 && rejected.command <= 5 && rejected.reason >= 1 && rejected.reason <= 16 &&
           rejected.field <= 3 && rejected.reserved == 0;
}

static bool answered_ranges_ok(const feedback_answered *answered) {
    return answered->position <= 4096 && answered->text_bytes <= 4096 && answered->outcome >= 1 &&
           answered->outcome <= 4 && answered->reason <= 16 && answered->word <= 12 && answered->kind <= 2 &&
           answered->mine <= 1 && answered->missing <= 3;
}

static bool model_answered(uint32_t length) {
    feedback_answered answered;
    if (length < sizeof answered) return false;
    memcpy(&answered, buffer, sizeof answered);
    return call_ok(&answered.call) && answered_ranges_ok(&answered) && zeroes(answered.reserved, sizeof answered.reserved) &&
           length == sizeof answered + answered.text_bytes;
}

static bool model(size_t which, uint32_t length) {
    static bool (*const models[OWN_ENTRIES])(uint32_t) = {
        model_open, model_edit, model_set_status, model_comment, model_opened,
        model_edited, model_status_set, model_commented, model_rejected, model_answered};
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
