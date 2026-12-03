#include <string.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "tools/dump/new/dump_new.h"

enum { ID_BYTES = 16 };

static bool better(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best) {
    if (previous != NULL && memcmp(candidate, previous, ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(candidate, best, ID_BYTES) < 0;
}

static const venue_calendar_entry *next_event(const venue_calendar_calendar *calendar, const uint8_t *previous) {
    const venue_calendar_entry *best = NULL;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        const venue_calendar_entry *entry = venue_calendar_event_at(calendar, index);
        if (entry != NULL && better(entry->core.event_id, previous, best == NULL ? NULL : best->core.event_id)) best = entry;
    }
    return best;
}

static const venue_calendar_series_entry *next_series(const venue_calendar_calendar *calendar, const uint8_t *previous) {
    const venue_calendar_series_entry *best = NULL;
    for (size_t index = 0; index < VENUE_CALENDAR_SERIES_CAP; index++) {
        const venue_calendar_series_entry *entry = venue_calendar_series_at(calendar, index);
        bool present = entry != NULL && venue_calendar_series(calendar, entry->series_id) == entry;
        if (present && better(entry->series_id, previous, best == NULL ? NULL : best->series_id)) best = entry;
    }
    return best;
}

static void print_event(dump_new_writer *writer, const venue_calendar_calendar *calendar, const venue_calendar_entry *entry) {
    uint8_t series[ID_BYTES];
    dump_new_begin(writer, "calendar.event");
    dump_new_hex(writer, "id", entry->core.event_id, ID_BYTES);
    dump_new_signed(writer, "start", entry->core.start_utc);
    dump_new_signed(writer, "end", entry->core.end_utc);
    dump_new_unsigned(writer, "brand", entry->core.brand);
    dump_new_unsigned(writer, "extra_brands", entry->core.extra_brands);
    dump_new_unsigned(writer, "status", entry->core.status);
    dump_new_unsigned(writer, "kind", entry->core.kind);
    dump_new_unsigned(writer, "flags", entry->core.flags);
    dump_new_text(writer, "name", entry->name, sizeof entry->name);
    dump_new_text(writer, "slug", entry->slug, sizeof entry->slug);
    if (venue_calendar_event_series(calendar, entry->core.event_id, series)) dump_new_hex(writer, "series", series, ID_BYTES);
    dump_new_end(writer);
}

static void print_events(dump_new_writer *writer, const venue_calendar_calendar *calendar) {
    const venue_calendar_entry *entry = next_event(calendar, NULL);
    while (entry != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_event(writer, calendar, entry);
        entry = next_event(calendar, entry->core.event_id);
    }
}

static void print_brands(dump_new_writer *writer, const venue_calendar_calendar *calendar) {
    for (size_t index = 0; index < VENUE_CALENDAR_BRANDS_CAP; index++) {
        const venue_calendar_brand *brand = &calendar->brands[index];
        if (brand->brand == 0) continue;
        dump_new_begin(writer, "calendar.brand");
        dump_new_unsigned(writer, "brand", brand->brand);
        dump_new_text(writer, "name", brand->name, sizeof brand->name);
        dump_new_text(writer, "url_base", brand->url_base, sizeof brand->url_base);
        dump_new_end(writer);
    }
}

static void print_series(dump_new_writer *writer, const venue_calendar_calendar *calendar) {
    const venue_calendar_series_entry *entry = next_series(calendar, NULL);
    while (entry != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        dump_new_begin(writer, "calendar.series");
        dump_new_hex(writer, "id", entry->series_id, ID_BYTES);
        dump_new_text(writer, "name", entry->name, sizeof entry->name);
        dump_new_end(writer);
        entry = next_series(calendar, entry->series_id);
    }
}

void dump_new_calendar(dump_new_writer *writer) {
    const venue_calendar_calendar *calendar = dump_new_state_of(writer, "venue.calendar", sizeof(venue_calendar_calendar));
    if (calendar == NULL) return;
    print_brands(writer, calendar);
    print_events(writer, calendar);
    print_series(writer, calendar);
    dump_new_begin(writer, "calendar.counts");
    dump_new_unsigned(writer, "events", calendar->n_events);
    dump_new_unsigned(writer, "series", calendar->n_series);
    dump_new_unsigned(writer, "rejected", calendar->n_rejected);
    dump_new_end(writer);
}
