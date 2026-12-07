#include <string.h>

#include "systems/outside/shared/outside_venue/outside_venue.h"
#include "tools/dump/new/dump_new.h"

static const char *const text_keys[OUTSIDE_VENUE_TEXT_FIELDS] = {"name", "phone", "email", "notes", "cancel_reason"};

static bool series_set(const uint8_t series[OUTSIDE_VENUE_ID_BYTES]) {
    static const uint8_t none[OUTSIDE_VENUE_ID_BYTES];
    return memcmp(series, none, OUTSIDE_VENUE_ID_BYTES) != 0;
}

static void print_event(dump_new_writer *writer, const outside_venue_event *entry) {
    dump_new_begin(writer, "outside_venue.event");
    dump_new_hex(writer, "id", entry->core.event_id, OUTSIDE_VENUE_ID_BYTES);
    dump_new_signed(writer, "start", entry->core.start_utc);
    dump_new_signed(writer, "end", entry->core.end_utc);
    dump_new_unsigned(writer, "brand", entry->core.brand);
    dump_new_unsigned(writer, "extra_brands", entry->core.extra_brands);
    dump_new_unsigned(writer, "status", entry->core.status);
    dump_new_unsigned(writer, "kind", entry->core.kind);
    dump_new_unsigned(writer, "flags", entry->core.flags);
    dump_new_text(writer, "name", entry->name, sizeof entry->name);
    dump_new_text(writer, "slug", entry->slug, sizeof entry->slug);
    if (series_set(entry->series)) dump_new_hex(writer, "series", entry->series, OUTSIDE_VENUE_ID_BYTES);
    dump_new_end(writer);
}

static void print_calendar(dump_new_writer *writer, const outside_venue_venue *venue) {
    for (size_t index = 0; index < OUTSIDE_VENUE_EVENTS_CAP; index++) {
        const outside_venue_event *entry = outside_venue_event_at(venue, index);
        if (entry != NULL) print_event(writer, entry);
    }
    for (size_t index = 0; index < OUTSIDE_VENUE_SERIES_CAP; index++) {
        const outside_venue_series *series = outside_venue_series_at(venue, index);
        if (series == NULL) continue;
        dump_new_begin(writer, "outside_venue.series");
        dump_new_hex(writer, "id", series->series_id, OUTSIDE_VENUE_ID_BYTES);
        dump_new_text(writer, "name", series->name, sizeof series->name);
        dump_new_end(writer);
    }
}

static void print_record(dump_new_writer *writer, const outside_venue_core *core) {
    dump_new_begin(writer, "outside_venue.record");
    dump_new_hex(writer, "id", core->reservation, OUTSIDE_VENUE_ID_BYTES);
    dump_new_hex(writer, "event", core->event, OUTSIDE_VENUE_ID_BYTES);
    dump_new_text(writer, "table", core->table, sizeof core->table);
    dump_new_signed(writer, "created", core->created_utc);
    dump_new_signed(writer, "updated", core->updated_utc);
    dump_new_unsigned(writer, "arrival", core->arrival_min);
    dump_new_unsigned(writer, "party", core->party);
    dump_new_unsigned(writer, "status", core->status);
    dump_new_text(writer, "lang", core->lang, sizeof core->lang);
    dump_new_unsigned(writer, "texts", core->texts);
    dump_new_end(writer);
}

static void print_request(dump_new_writer *writer, const outside_venue_request *request) {
    dump_new_hex(writer, "resv", request->resv, OUTSIDE_VENUE_ID_BYTES);
    dump_new_hex(writer, "event", request->event, OUTSIDE_VENUE_ID_BYTES);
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

static void print_entry(dump_new_writer *writer, const outside_venue_venue *venue, const outside_venue_entry *entry) {
    outside_venue_outbound outbound;
    bool ready = outside_venue_outbound_of(venue, entry->request.change, &outbound);
    dump_new_begin(writer, "outside_venue.change");
    dump_new_unsigned(writer, "change", entry->request.change);
    dump_new_unsigned(writer, "state", entry->state);
    print_request(writer, &entry->request);
    dump_new_text(writer, "outcome", entry->reason, sizeof entry->reason);
    dump_new_unsigned(writer, "ready", ready ? 1u : 0u);
    for (size_t field = 0; ready && field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        dump_new_string(writer, text_keys[field], outbound.text[field]);
    }
    dump_new_end(writer);
}

static void print_reservations(dump_new_writer *writer, const outside_venue_venue *venue) {
    const outside_venue_reservations *book = &venue->reservations;
    for (size_t index = 0; index < OUTSIDE_VENUE_RECORDS_CAP; index++) {
        const outside_venue_record *record = outside_venue_record_at(venue, index);
        if (record != NULL) print_record(writer, &record->core);
    }
    for (size_t index = 0; index < OUTSIDE_VENUE_ENTRIES_CAP; index++) {
        if (book->entries[index].state != OUTSIDE_VENUE_ENTRY_FREE) print_entry(writer, venue, &book->entries[index]);
    }
}

static void print_counts(dump_new_writer *writer, const outside_venue_venue *venue) {
    outside_venue_tally tally;
    outside_venue_counts(venue, &tally);
    dump_new_begin(writer, "outside_venue.counts");
    dump_new_unsigned(writer, "events", venue->calendar.n_events);
    dump_new_unsigned(writer, "series", venue->calendar.n_series);
    dump_new_unsigned(writer, "events_rejected", venue->calendar.n_rejected);
    dump_new_unsigned(writer, "records", tally.records);
    dump_new_unsigned(writer, "last_change", venue->reservations.last_change);
    dump_new_unsigned(writer, "waiting", tally.waiting);
    dump_new_unsigned(writer, "failed", tally.failed);
    dump_new_unsigned(writer, "bookings_waiting", tally.bookings_waiting);
    dump_new_unsigned(writer, "dropped", venue->reservations.n_dropped);
    dump_new_unsigned(writer, "refused", venue->reservations.n_refused);
    dump_new_end(writer);
}

void dump_new_outside_venue(dump_new_writer *writer) {
    const outside_venue_venue *venue = dump_new_state_of(writer, "outside.venue", sizeof(outside_venue_venue));
    if (venue == NULL) return;
    print_calendar(writer, venue);
    print_reservations(writer, venue);
    print_counts(writer, venue);
}
