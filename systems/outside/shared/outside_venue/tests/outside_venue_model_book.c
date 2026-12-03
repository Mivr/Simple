#include <string.h>

#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_model.h"

enum { ID_BYTES = 16, RECORDS = 2048, ENTRIES = 256, POOL = 229376, HEADER = 28, FIELDS = 5, FIXED = 80 };

static const uint16_t limits[FIELDS] = {128, 32, 128, 1024, 128};
static const uint16_t places[FIELDS] = {0, 128, 160, 288, 1312};
static int64_t step_time_us;

void model_set_time(int64_t time_us) {
    step_time_us = time_us;
}

static void count(uint32_t *counter) {
    if (*counter != UINT32_MAX) *counter += 1;
}

static bool same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, ID_BYTES) == 0;
}

static outside_venue_record *find_record(model_book *model, const uint8_t *identity) {
    for (unsigned slot = 0; slot < RECORDS; slot++) {
        if ((model->records[slot].flags & 1u) != 0 && same(model->records[slot].core.reservation, identity)) {
            return &model->records[slot];
        }
    }
    return NULL;
}

static outside_venue_record *claim_record(model_book *model, const uint8_t *identity) {
    outside_venue_record *found = find_record(model, identity);
    if (found != NULL) return found;
    for (unsigned slot = 0; slot < RECORDS; slot++) {
        if ((model->records[slot].flags & 1u) != 0) continue;
        memset(&model->records[slot], 0, sizeof model->records[slot]);
        model->records[slot].flags = 1;
        count(&model->n_records);
        return &model->records[slot];
    }
    count(&model->n_dropped);
    return NULL;
}

static outside_venue_entry *find_entry(model_book *model, uint32_t change) {
    for (unsigned slot = 0; slot < ENTRIES && change != 0; slot++) {
        if (model->entries[slot].state != 0 && model->entries[slot].request.change == change) return &model->entries[slot];
    }
    return NULL;
}

static unsigned blob_slot(const model_book *model, uint32_t change) {
    if (model->used > POOL || model->walk_broken != 0) return MODEL_BLOBS;
    for (unsigned slot = 0; slot < MODEL_BLOBS; slot++) {
        if (model->blobs[slot].held && model->blobs[slot].change == change) return slot;
    }
    return MODEL_BLOBS;
}

static void drop_blob(model_book *model, uint32_t change) {
    unsigned slot = blob_slot(model, change);
    model_blob *blob = slot < MODEL_BLOBS ? &model->blobs[slot] : NULL;
    uint32_t size = HEADER;
    if (blob == NULL) return;
    for (unsigned field = 0; field < FIELDS; field++) size += blob->lengths[field];
    model->used -= size;
    if (model->n_blobs > 0) model->n_blobs -= 1;
    memset(blob, 0, sizeof *blob);
}

static bool room_for(const model_book *model, bool started, uint32_t length) {
    if (model->used > POOL) return false;
    if (started) return length <= POOL - model->used;
    return model->used <= POOL - HEADER && length <= POOL - HEADER - model->used;
}

static model_blob *free_blob(model_book *model) {
    for (unsigned slot = 0; slot < MODEL_BLOBS; slot++) {
        if (!model->blobs[slot].held) return &model->blobs[slot];
    }
    return NULL;
}

static void store_texts(model_book *model, const reservations_requested *head, const unsigned char *tail) {
    const uint16_t lengths[FIELDS] = {head->name_bytes, head->phone_bytes, head->email_bytes, head->notes_bytes, head->reason_bytes};
    model_blob *blob = free_blob(model);
    uint32_t start = 0;
    for (unsigned field = 0; field < FIELDS && blob != NULL; field++) {
        uint32_t length = lengths[field];
        bool declared = (head->texts & (1u << field)) != 0;
        start += length;
        if (length == 0) continue;
        if (!declared || length > limits[field] || !room_for(model, blob->held, length)) {
            count(&model->n_refused);
            continue;
        }
        model->used += length + (blob->held ? 0u : (uint32_t)HEADER);
        if (!blob->held) count(&model->n_blobs);
        blob->held = 1;
        blob->change = head->change;
        blob->lengths[field] = (uint16_t)length;
        memcpy(blob->bytes + places[field], tail + start - length, length);
    }
}

static void request_of(const reservations_requested *head, outside_venue_request *request) {
    int64_t seconds = step_time_us == INT64_MIN ? 0 : step_time_us / 1000000;
    memset(request, 0, sizeof *request);
    memcpy(request->resv, head->resv, ID_BYTES);
    memcpy(request->event, head->event, ID_BYTES);
    memcpy(request->table, head->table, sizeof request->table);
    request->at_utc = seconds;
    request->person = head->person;
    request->change = head->change;
    request->arrival_min = head->arrival_min;
    request->kind = head->kind;
    request->fields = head->fields;
    request->party = head->party;
    request->texts = head->texts;
    memcpy(request->lang, head->lang, sizeof request->lang);
}

static outside_venue_entry *claim_entry(model_book *model, uint32_t change) {
    outside_venue_entry *entry = find_entry(model, change);
    for (unsigned slot = 0; slot < ENTRIES && entry == NULL; slot++) {
        if (model->entries[slot].state == 0) entry = &model->entries[slot];
    }
    if (entry == NULL) count(&model->n_dropped);
    return entry;
}

static void apply_requested(model_book *model, const unsigned char *payload, uint32_t length) {
    reservations_requested head;
    outside_venue_entry *entry;
    uint32_t total;
    memcpy(&head, payload, sizeof head);
    if (head.change == 0 || (entry = claim_entry(model, head.change)) == NULL) return;
    memset(entry, 0, sizeof *entry);
    request_of(&head, &entry->request);
    entry->state = 1;
    if (head.change > model->last_change) model->last_change = head.change;
    drop_blob(model, head.change);
    total = (uint32_t)head.name_bytes + head.phone_bytes + head.email_bytes + head.notes_bytes + head.reason_bytes;
    if (total != length - FIXED) {
        count(&model->n_refused);
        return;
    }
    store_texts(model, &head, payload + FIXED);
}

static void apply_set(model_book *model, const unsigned char *payload) {
    reservations_core fact;
    outside_venue_core core;
    outside_venue_record *record;
    bool seen;
    memcpy(&fact, payload, sizeof fact);
    memcpy(&core, &fact, sizeof core);
    core.reserved = fact.reserved_core;
    if (memcmp(core.reservation, (uint8_t[ID_BYTES]){0}, ID_BYTES) == 0) return;
    record = find_record(model, core.reservation);
    if (record != NULL && (record->flags & 2u) != 0 && memcmp(&record->core, &core, sizeof core) == 0) return;
    record = claim_record(model, core.reservation);
    if (record == NULL) return;
    seen = (record->flags & 2u) != 0;
    record->flags = (uint8_t)(seen ? 3u : 7u);
    record->core = core;
}

static void apply_removed(model_book *model, const unsigned char *payload) {
    outside_venue_record *record = find_record(model, payload);
    if (record == NULL) return;
    memset(record, 0, sizeof *record);
    if (model->n_records > 0) model->n_records -= 1;
}

static void booking_core(const outside_venue_request *request, outside_venue_core *core) {
    memset(core, 0, sizeof *core);
    memcpy(core->reservation, request->resv, ID_BYTES);
    memcpy(core->event, request->event, ID_BYTES);
    memcpy(core->table, request->table, sizeof core->table);
    core->created_utc = request->at_utc;
    core->updated_utc = request->at_utc;
    core->arrival_min = request->arrival_min;
    core->party = request->party;
    core->status = 1;
    memcpy(core->lang, request->lang, sizeof core->lang);
    core->texts = request->texts;
}

static void update_core(const outside_venue_request *request, outside_venue_core *core) {
    if (request->kind == 2) {
        core->status = 2;
        core->texts |= 16u;
    }
    if (request->kind == 3) {
        core->status = 1;
        core->texts &= (uint8_t)~16u;
    }
    if (request->kind != 1) return;
    if ((request->fields & 1u) != 0) memcpy(core->table, request->table, sizeof core->table);
    if ((request->fields & 2u) != 0) core->party = request->party;
    if ((request->fields & 4u) != 0) core->arrival_min = request->arrival_min;
    if ((request->fields & 8u) != 0) core->texts = (uint8_t)((core->texts & ~8u) | (request->texts & 8u));
}

static void mirror(model_book *model, const outside_venue_request *request) {
    outside_venue_record *record;
    if (request->kind != 4) {
        record = find_record(model, request->resv);
        if (record != NULL) update_core(request, &record->core);
        return;
    }
    record = claim_record(model, request->resv);
    if (record == NULL) return;
    memset(record, 0, sizeof *record);
    record->flags = 1;
    booking_core(request, &record->core);
}

static void apply_outcome(model_book *model, uint16_t kind, const unsigned char *payload) {
    reservations_outcome outcome;
    outside_venue_entry *entry;
    memcpy(&outcome, payload, sizeof outcome);
    entry = find_entry(model, outcome.change);
    if (entry == NULL || entry->state != 1) return;
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_FAILED) {
        entry->state = 3;
        memcpy(entry->reason, outcome.reason, sizeof entry->reason);
        return;
    }
    entry->state = 2;
    if (outcome.applies != 0) mirror(model, &entry->request);
    drop_blob(model, outcome.change);
}

static void apply_forgotten(model_book *model, const unsigned char *payload) {
    reservations_forgotten forgotten;
    outside_venue_entry *entry;
    memcpy(&forgotten, payload, sizeof forgotten);
    entry = find_entry(model, forgotten.change);
    if (entry == NULL || (entry->state != 2 && entry->state != 3)) return;
    memset(entry, 0, sizeof *entry);
    drop_blob(model, forgotten.change);
}

void model_book_apply(model_book *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_SET) apply_set(model, payload);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_REMOVED) apply_removed(model, payload);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED) apply_requested(model, payload, length);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_APPLIED || kind == OUTSIDE_FOREIGN_RESERVATIONS_FAILED) {
        apply_outcome(model, kind, payload);
    }
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN) apply_forgotten(model, payload);
}

static bool older_waiting(const model_book *model, const outside_venue_entry *entry) {
    for (unsigned slot = 0; slot < ENTRIES; slot++) {
        const outside_venue_entry *other = &model->entries[slot];
        if (other->state == 1 && other->request.change < entry->request.change && same(other->request.resv, entry->request.resv)) {
            return true;
        }
    }
    return false;
}

static bool fill(const model_book *model, const outside_venue_entry *entry, model_outbound *out) {
    unsigned slot = blob_slot(model, entry->request.change);
    const model_blob *blob = slot < MODEL_BLOBS ? &model->blobs[slot] : NULL;
    memset(out, 0, sizeof *out);
    out->change = entry->request.change;
    for (unsigned field = 0; field < FIELDS; field++) {
        if ((entry->request.texts & (1u << field)) == 0) continue;
        if (blob == NULL || blob->lengths[field] == 0) return false;
        out->lengths[field] = blob->lengths[field];
        out->texts[field] = blob->bytes + places[field];
    }
    out->found = entry->state == 1 && !older_waiting(model, entry);
    return out->found;
}

bool model_outbound_of(const model_book *model, uint32_t change, model_outbound *out) {
    memset(out, 0, sizeof *out);
    for (unsigned slot = 0; slot < ENTRIES && change != 0; slot++) {
        if (model->entries[slot].state != 0 && model->entries[slot].request.change == change) {
            return fill(model, &model->entries[slot], out);
        }
    }
    return false;
}

bool model_next_outbound(const model_book *model, model_outbound *out) {
    const outside_venue_entry *best = NULL;
    model_outbound probe;
    for (unsigned slot = 0; slot < ENTRIES; slot++) {
        const outside_venue_entry *entry = &model->entries[slot];
        if (best != NULL && entry->request.change >= best->request.change) continue;
        if (fill(model, entry, &probe)) best = entry;
    }
    memset(out, 0, sizeof *out);
    return best != NULL && fill(model, best, out);
}

static bool has_record(const model_book *model, const uint8_t *identity) {
    for (unsigned slot = 0; slot < RECORDS; slot++) {
        if ((model->records[slot].flags & 1u) != 0 && same(model->records[slot].core.reservation, identity)) return true;
    }
    return false;
}

static bool failed_mark(const model_book *model, const outside_venue_entry *entry) {
    for (unsigned slot = 0; slot < ENTRIES; slot++) {
        const outside_venue_entry *other = &model->entries[slot];
        if (other->state == 0 || !same(other->request.resv, entry->request.resv)) continue;
        if (other->request.change > entry->request.change) return false;
        if (other->state == 1 && other->request.fields != 0) return false;
    }
    return true;
}

void model_counts(const model_book *model, outside_venue_tally *out) {
    memset(out, 0, sizeof *out);
    out->records = model->n_records;
    for (unsigned slot = 0; slot < ENTRIES; slot++) {
        const outside_venue_entry *entry = &model->entries[slot];
        bool booking = entry->state == 1 && entry->request.kind == 4 && !has_record(model, entry->request.resv);
        out->waiting += entry->state == 1;
        out->bookings_waiting += booking;
        out->failed += entry->state == 3 && failed_mark(model, entry);
    }
}
