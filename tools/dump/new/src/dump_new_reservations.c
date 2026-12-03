#include <string.h>

#include "systems/venue/reservations/resv/resv.h"
#include "tools/dump/new/dump_new.h"

enum { ID_BYTES = 16 };

static const char *const text_keys[RESV_TEXT_FIELDS] = {"name", "phone", "email", "notes", "cancel_reason"};

static const resv_record *next_record(const resv_book *book, const uint8_t *previous) {
    const resv_record *best = NULL;
    for (size_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &book->records[index];
        if ((record->flags & RESV_RECORD_USED) == 0) continue;
        if (previous != NULL && memcmp(record->core.reservation, previous, ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(record->core.reservation, best->core.reservation, ID_BYTES) < 0) best = record;
    }
    return best;
}

static void print_record_texts(dump_new_writer *writer, const resv_book *book, const uint8_t *reservation) {
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        dump_new_string(writer, text_keys[field - 1u], resv_view_text(book, reservation, field));
    }
}

static void print_record_core(dump_new_writer *writer, const resv_core *core) {
    dump_new_hex(writer, "id", core->reservation, ID_BYTES);
    dump_new_hex(writer, "event", core->event, ID_BYTES);
    dump_new_text(writer, "table", core->table, sizeof core->table);
    dump_new_signed(writer, "created", core->created_utc);
    dump_new_signed(writer, "updated", core->updated_utc);
    dump_new_unsigned(writer, "arrival", core->arrival_min);
    dump_new_unsigned(writer, "party", core->party);
    dump_new_unsigned(writer, "status", core->status);
    dump_new_text(writer, "lang", core->lang, sizeof core->lang);
    dump_new_unsigned(writer, "texts", core->texts);
}

static void print_record(dump_new_writer *writer, const resv_book *book, const resv_record *record) {
    dump_new_begin(writer, "reservations.record");
    print_record_core(writer, &record->core);
    dump_new_signed(writer, "cancelled", record->cancelled_utc);
    dump_new_signed(writer, "outside", record->outside_utc);
    dump_new_unsigned(writer, "outside_fields", record->outside_fields);
    dump_new_unsigned(writer, "flags", record->flags);
    print_record_texts(writer, book, record->core.reservation);
    dump_new_end(writer);
}

static void print_records(dump_new_writer *writer, const resv_book *book) {
    const resv_record *record = next_record(book, NULL);
    while (record != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_record(writer, book, record);
        record = next_record(book, record->core.reservation);
    }
}

static bool slot_before(const resv_book *book, size_t left, size_t right) {
    uint32_t left_change = book->entries[left].request.change;
    uint32_t right_change = book->entries[right].request.change;
    return left_change < right_change || (left_change == right_change && left < right);
}

static size_t next_entry(const resv_book *book, size_t after) {
    size_t best = RESV_ENTRIES_CAP;
    for (size_t slot = 0; slot < RESV_ENTRIES_CAP; slot++) {
        if (book->entries[slot].state == RESV_ENTRY_FREE) continue;
        if (after != RESV_ENTRIES_CAP && !slot_before(book, after, slot)) continue;
        if (best == RESV_ENTRIES_CAP || slot_before(book, slot, best)) best = slot;
    }
    return best;
}

static void print_request(dump_new_writer *writer, const resv_request *request) {
    dump_new_hex(writer, "resv", request->resv, ID_BYTES);
    dump_new_hex(writer, "event", request->event, ID_BYTES);
    dump_new_text(writer, "table", request->table, sizeof request->table);
    dump_new_signed(writer, "at", request->at_utc);
    dump_new_unsigned(writer, "person", request->person);
    dump_new_unsigned(writer, "arrival", request->arrival_min);
    dump_new_unsigned(writer, "kind", request->kind);
    dump_new_unsigned(writer, "fields", request->fields);
    dump_new_unsigned(writer, "party", request->party);
    dump_new_unsigned(writer, "texts", request->texts);
    dump_new_text(writer, "lang", request->lang, sizeof request->lang);
}

static void print_entry_texts(dump_new_writer *writer, const resv_book *book, uint32_t change) {
    resv_outbound outbound;
    bool ready = resv_outbound_of(book, change, &outbound);
    dump_new_unsigned(writer, "ready", ready ? 1u : 0u);
    if (!ready) return;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) dump_new_string(writer, text_keys[field], outbound.text[field]);
}

static void print_entry(dump_new_writer *writer, const resv_book *book, size_t slot) {
    const resv_entry *entry = &book->entries[slot];
    dump_new_begin(writer, "reservations.change");
    dump_new_unsigned(writer, "change", entry->request.change);
    dump_new_unsigned(writer, "state", entry->state);
    print_request(writer, &entry->request);
    dump_new_text(writer, "outcome", entry->reason, sizeof entry->reason);
    print_entry_texts(writer, book, entry->request.change);
    dump_new_end(writer);
}

static void print_entries(dump_new_writer *writer, const resv_book *book) {
    size_t slot = next_entry(book, RESV_ENTRIES_CAP);
    while (slot != RESV_ENTRIES_CAP && dump_new_status(writer) == DUMP_NEW_OK) {
        print_entry(writer, book, slot);
        slot = next_entry(book, slot);
    }
}

static void print_counts(dump_new_writer *writer, const resv_book *book) {
    resv_tally tally;
    resv_counts(book, &tally);
    dump_new_begin(writer, "reservations.counts");
    dump_new_unsigned(writer, "records", book->n_records);
    dump_new_unsigned(writer, "last_change", book->last_change);
    dump_new_unsigned(writer, "dropped", book->n_dropped);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_unsigned(writer, "waiting", tally.waiting);
    dump_new_unsigned(writer, "failed", tally.failed);
    dump_new_unsigned(writer, "bookings_waiting", tally.bookings_waiting);
    dump_new_unsigned(writer, "texts_refused", book->n_refused);
    dump_new_end(writer);
}

void dump_new_reservations(dump_new_writer *writer) {
    const resv_book *book = dump_new_state_of(writer, "reservations.book", sizeof(resv_book));
    if (book == NULL) return;
    print_records(writer, book);
    print_entries(writer, book);
    print_counts(writer, book);
}
