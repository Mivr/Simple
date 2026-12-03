#include <string.h>

#include "systems/club/reservations/resv/resv.h"
#include "tools/dump/old/dump_old.h"

enum { ID_BYTES = 16 };

static const char *const text_keys[RESV_TEXT_FIELDS] = {"name", "phone", "email", "notes", "cancel_reason"};

static const resv_record_t *next_record(const resv_slice_t *slice, const uint8_t *previous) {
    const resv_record_t *best = NULL;
    for (size_t index = 0; index < RESV_CAP; index++) {
        const resv_record_t *record = &slice->rec[index];
        if ((record->flags & RESV_REC_USED) == 0) continue;
        if (previous != NULL && memcmp(record->core.id, previous, ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(record->core.id, best->core.id, ID_BYTES) < 0) best = record;
    }
    return best;
}

static void print_record_texts(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts,
                               const uint8_t *reservation) {
    for (uint8_t field = RESV_TEXT_NAME; field <= RESV_TEXT_REASON; field++) {
        dump_old_string(writer, text_keys[field - 1u], resv_view_text(slice, texts, reservation, field));
    }
}

static void print_record_core(dump_old_writer *writer, const resv_core_t *core) {
    dump_old_hex(writer, "id", core->id, ID_BYTES);
    dump_old_hex(writer, "event", core->event, ID_BYTES);
    dump_old_text(writer, "table", core->table, sizeof core->table);
    dump_old_signed(writer, "created", core->created_utc);
    dump_old_signed(writer, "updated", core->updated_utc);
    dump_old_unsigned(writer, "arrival", core->arrival_min);
    dump_old_unsigned(writer, "party", core->party);
    dump_old_unsigned(writer, "status", core->status);
    dump_old_text(writer, "lang", core->lang, sizeof core->lang);
    dump_old_unsigned(writer, "texts", core->texts);
}

static void print_record(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts,
                         const resv_record_t *record) {
    dump_old_begin(writer, "reservations.record");
    print_record_core(writer, &record->core);
    dump_old_signed(writer, "cancelled", record->cancelled_utc);
    dump_old_signed(writer, "outside", record->outside_utc);
    dump_old_unsigned(writer, "outside_fields", record->outside_fields);
    dump_old_unsigned(writer, "flags", record->flags);
    print_record_texts(writer, slice, texts, record->core.id);
    dump_old_end(writer);
}

static void print_records(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts) {
    const resv_record_t *record = next_record(slice, NULL);
    while (record != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_record(writer, slice, texts, record);
        record = next_record(slice, record->core.id);
    }
}

static bool slot_before(const resv_slice_t *slice, size_t left, size_t right) {
    uint32_t left_change = slice->change[left].request.change;
    uint32_t right_change = slice->change[right].request.change;
    return left_change < right_change || (left_change == right_change && left < right);
}

static size_t next_change(const resv_slice_t *slice, size_t after) {
    size_t best = RESV_CHANGES_CAP;
    for (size_t slot = 0; slot < RESV_CHANGES_CAP; slot++) {
        if (slice->change[slot].state == RESV_CHANGE_FREE) continue;
        if (after != RESV_CHANGES_CAP && !slot_before(slice, after, slot)) continue;
        if (best == RESV_CHANGES_CAP || slot_before(slice, slot, best)) best = slot;
    }
    return best;
}

static void print_request(dump_old_writer *writer, const resv_request_t *request) {
    dump_old_hex(writer, "resv", request->resv, ID_BYTES);
    dump_old_hex(writer, "event", request->event, ID_BYTES);
    dump_old_text(writer, "table", request->table, sizeof request->table);
    dump_old_signed(writer, "at", request->at_utc);
    dump_old_unsigned(writer, "person", request->person);
    dump_old_unsigned(writer, "arrival", request->arrival_min);
    dump_old_unsigned(writer, "kind", request->kind);
    dump_old_unsigned(writer, "fields", request->fields);
    dump_old_unsigned(writer, "party", request->party);
    dump_old_unsigned(writer, "texts", request->texts);
    dump_old_text(writer, "lang", request->lang, sizeof request->lang);
}

static void print_change_texts(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts,
                               uint32_t change) {
    resv_outbound_t outbound;
    bool ready = resv_outbound(slice, texts, change, &outbound);
    dump_old_unsigned(writer, "ready", ready ? 1u : 0u);
    if (!ready) return;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) dump_old_string(writer, text_keys[field], outbound.text[field]);
}

static void print_change(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts, size_t slot) {
    const resv_change_t *change = &slice->change[slot];
    dump_old_begin(writer, "reservations.change");
    dump_old_unsigned(writer, "change", change->request.change);
    dump_old_unsigned(writer, "state", change->state);
    print_request(writer, &change->request);
    dump_old_text(writer, "outcome", change->reason, sizeof change->reason);
    print_change_texts(writer, slice, texts, change->request.change);
    dump_old_end(writer);
}

static void print_changes(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts) {
    size_t slot = next_change(slice, RESV_CHANGES_CAP);
    while (slot != RESV_CHANGES_CAP && dump_old_status(writer) == DUMP_OLD_OK) {
        print_change(writer, slice, texts, slot);
        slot = next_change(slice, slot);
    }
}

static void print_counts(dump_old_writer *writer, const resv_slice_t *slice, const resv_texts_t *texts) {
    resv_counts_t counts;
    resv_counts(slice, &counts);
    dump_old_begin(writer, "reservations.counts");
    dump_old_unsigned(writer, "records", slice->n_records);
    dump_old_unsigned(writer, "last_change", slice->last_change);
    dump_old_unsigned(writer, "dropped", slice->n_dropped);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "waiting", counts.waiting);
    dump_old_unsigned(writer, "failed", counts.failed);
    dump_old_unsigned(writer, "bookings_waiting", counts.bookings_waiting);
    dump_old_unsigned(writer, "texts_refused", texts->n_refused);
    dump_old_end(writer);
}

void dump_old_reservations(dump_old_writer *writer) {
    const resv_slice_t *slice = dump_old_slice(writer, RESV_SLICE_CORE, sizeof(resv_slice_t));
    const resv_texts_t *texts = dump_old_slice(writer, RESV_SLICE_TEXTS, sizeof(resv_texts_t));
    if (slice == NULL || texts == NULL) return;
    print_records(writer, slice, texts);
    print_changes(writer, slice, texts);
    print_counts(writer, slice, texts);
}
