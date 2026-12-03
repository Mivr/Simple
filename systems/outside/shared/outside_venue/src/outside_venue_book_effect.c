#include <string.h>

#include "systems/outside/shared/outside_venue/src/outside_venue_part.h"

static void core_from_booking(const outside_venue_request *request, outside_venue_core *core) {
    memset(core, 0, sizeof *core);
    memcpy(core->reservation, request->resv, sizeof core->reservation);
    memcpy(core->event, request->event, sizeof core->event);
    memcpy(core->table, request->table, sizeof core->table);
    core->created_utc = request->at_utc;
    core->updated_utc = request->at_utc;
    core->arrival_min = request->arrival_min;
    core->party = request->party;
    core->status = RESERVATIONS_STATUS_ACTIVE;
    memcpy(core->lang, request->lang, sizeof core->lang);
    core->texts = request->texts;
}

static void apply_update(const outside_venue_request *request, outside_venue_core *core) {
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) != 0) memcpy(core->table, request->table, sizeof core->table);
    if ((request->fields & RESERVATIONS_CHANGE_PARTY) != 0) core->party = request->party;
    if ((request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0) core->arrival_min = request->arrival_min;
    if ((request->fields & RESERVATIONS_CHANGE_NOTES) != 0) {
        uint8_t notes = RESERVATIONS_TEXT_BIT_NOTES;
        core->texts = (uint8_t)((core->texts & ~notes) | (request->texts & notes));
    }
}

void outside_venue_apply_request(const outside_venue_request *request, outside_venue_core *core) {
    if (request->kind == RESERVATIONS_KIND_UPDATE) {
        apply_update(request, core);
    } else if (request->kind == RESERVATIONS_KIND_CANCEL) {
        core->status = RESERVATIONS_STATUS_CANCELLED;
        core->texts |= RESERVATIONS_TEXT_BIT_REASON;
    } else if (request->kind == RESERVATIONS_KIND_REINSTATE) {
        core->status = RESERVATIONS_STATUS_ACTIVE;
        core->texts = (uint8_t)(core->texts & ~RESERVATIONS_TEXT_BIT_REASON);
    } else if (request->kind == RESERVATIONS_KIND_BOOK) {
        core_from_booking(request, core);
    }
}

uint8_t outside_venue_waiting_fields(const outside_venue_reservations *book, const uint8_t *identity) {
    uint8_t fields = 0;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &book->entries[index];
        if (entry->state == OUTSIDE_VENUE_ENTRY_WAITING && outside_venue_same_id(entry->request.resv, identity)) {
            fields |= entry->request.fields;
        }
    }
    return fields;
}

bool outside_venue_is_booking_base(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    bool open = entry->state == OUTSIDE_VENUE_ENTRY_WAITING || entry->state == OUTSIDE_VENUE_ENTRY_FAILED;
    return open && entry->request.kind == RESERVATIONS_KIND_BOOK &&
           outside_venue_record_at_id(book, entry->request.resv) == OUTSIDE_VENUE_NOT_FOUND;
}

static bool texts_complete(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        bool declared = (entry->request.texts & outside_venue_text_bit(field)) != 0;
        if (declared && outside_venue_entry_text(book, entry, field).len == 0) return false;
    }
    return true;
}

static bool older_waiting(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *other = &book->entries[index];
        if (other->state == OUTSIDE_VENUE_ENTRY_WAITING && other->request.change < entry->request.change &&
            outside_venue_same_id(other->request.resv, entry->request.resv)) {
            return true;
        }
    }
    return false;
}

bool outside_venue_entry_ready(const outside_venue_reservations *book, const outside_venue_entry *entry) {
    return entry->state == OUTSIDE_VENUE_ENTRY_WAITING && texts_complete(book, entry) && !older_waiting(book, entry);
}

uint32_t outside_venue_bookings_waiting(const outside_venue_reservations *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        const outside_venue_entry *entry = &book->entries[index];
        if (entry->state == OUTSIDE_VENUE_ENTRY_WAITING && outside_venue_is_booking_base(book, entry)) count++;
    }
    return count;
}
