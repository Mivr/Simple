#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

void resv_core_from_booking(const resv_request *request, uint8_t status, resv_core *core) {
    memset(core, 0, sizeof *core);
    memcpy(core->reservation, request->resv, sizeof core->reservation);
    memcpy(core->event, request->event, sizeof core->event);
    memcpy(core->table, request->table, sizeof core->table);
    core->created_utc = request->at_utc;
    core->updated_utc = request->at_utc;
    core->arrival_min = request->arrival_min;
    core->party = request->party;
    core->status = status;
    memcpy(core->lang, request->lang, sizeof core->lang);
    core->texts = request->texts;
}

static void apply_update(const resv_request *request, resv_core *core) {
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) != 0) memcpy(core->table, request->table, sizeof core->table);
    if ((request->fields & RESERVATIONS_CHANGE_PARTY) != 0) core->party = request->party;
    if ((request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0) core->arrival_min = request->arrival_min;
    if ((request->fields & RESERVATIONS_CHANGE_NOTES) != 0) {
        uint8_t notes = RESERVATIONS_TEXT_BIT_NOTES;
        core->texts = (uint8_t)((core->texts & ~notes) | (request->texts & notes));
    }
}

void resv_apply_request(const resv_request *request, resv_core *core, int64_t *cancelled_utc) {
    if (request->kind == RESERVATIONS_KIND_UPDATE) {
        apply_update(request, core);
    } else if (request->kind == RESERVATIONS_KIND_CANCEL) {
        core->status = RESERVATIONS_STATUS_CANCELLED;
        core->texts |= RESERVATIONS_TEXT_BIT_REASON;
        *cancelled_utc = request->at_utc;
    } else if (request->kind == RESERVATIONS_KIND_REINSTATE) {
        core->status = RESERVATIONS_STATUS_ACTIVE;
        core->texts = (uint8_t)(core->texts & ~RESERVATIONS_TEXT_BIT_REASON);
        *cancelled_utc = 0;
    } else if (request->kind == RESERVATIONS_KIND_BOOK) {
        resv_core_from_booking(request, RESERVATIONS_STATUS_ACTIVE, core);
        *cancelled_utc = 0;
    }
}

const resv_entry *resv_next_of(const resv_book *book, const uint8_t *identity, uint32_t after) {
    const resv_entry *best = NULL;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state == RESV_ENTRY_FREE || entry->request.change <= after) continue;
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (resv_same_id(entry->request.resv, identity)) best = entry;
    }
    return best;
}

uint8_t resv_waiting_fields(const resv_book *book, const uint8_t *identity) {
    uint8_t fields = 0;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state == RESV_ENTRY_WAITING && resv_same_id(entry->request.resv, identity)) {
            fields |= entry->request.fields;
        }
    }
    return fields;
}

bool resv_is_booking_base(const resv_book *book, const resv_entry *entry) {
    bool open = entry->state == RESV_ENTRY_WAITING || entry->state == RESV_ENTRY_FAILED;
    return open && entry->request.kind == RESERVATIONS_KIND_BOOK &&
           resv_record_at(book, entry->request.resv) == RESV_NO_SLOT;
}

bool resv_texts_complete(const resv_book *book, const resv_entry *entry) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        bool declared = (entry->request.texts & resv_text_bit(field)) != 0;
        if (declared && resv_entry_text(book, entry, field).len == 0) return false;
    }
    return true;
}

static bool older_waiting(const resv_book *book, const resv_entry *entry) {
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *other = &book->entries[index];
        if (other->state == RESV_ENTRY_WAITING && other->request.change < entry->request.change &&
            resv_same_id(other->request.resv, entry->request.resv)) {
            return true;
        }
    }
    return false;
}

bool resv_entry_ready(const resv_book *book, const resv_entry *entry) {
    return entry->state == RESV_ENTRY_WAITING && resv_texts_complete(book, entry) && !older_waiting(book, entry);
}

uint32_t resv_bookings_waiting(const resv_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < RESV_ENTRIES_CAP; index++) {
        const resv_entry *entry = &book->entries[index];
        if (entry->state == RESV_ENTRY_WAITING && resv_is_booking_base(book, entry)) count++;
    }
    return count;
}
