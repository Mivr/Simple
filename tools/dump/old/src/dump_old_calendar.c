#include <string.h>

#include "systems/club/calendar/cal/cal.h"
#include "tools/dump/old/dump_old.h"

enum { ID_BYTES = 16 };

static bool better(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best) {
    if (previous != NULL && memcmp(candidate, previous, ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(candidate, best, ID_BYTES) < 0;
}

static const cal_entry_t *next_event(const cal_slice_t *slice, const uint8_t *previous) {
    const cal_entry_t *best = NULL;
    for (size_t index = 0; index < CAL_EVENTS_CAP; index++) {
        const cal_entry_t *entry = &slice->ev[index];
        if (entry->used && better(entry->core.id, previous, best == NULL ? NULL : best->core.id)) best = entry;
    }
    return best;
}

static const cal_series_t *next_series(const cal_slice_t *slice, const uint8_t *previous) {
    const cal_series_t *best = NULL;
    for (size_t index = 0; index < CAL_SERIES_CAP; index++) {
        const cal_series_t *entry = &slice->series[index];
        bool present = cal_series(slice, entry->id) == entry;
        if (present && better(entry->id, previous, best == NULL ? NULL : best->id)) best = entry;
    }
    return best;
}

static void print_event(dump_old_writer *writer, const cal_slice_t *slice, const cal_entry_t *entry) {
    uint8_t series[ID_BYTES];
    dump_old_begin(writer, "calendar.event");
    dump_old_hex(writer, "id", entry->core.id, ID_BYTES);
    dump_old_signed(writer, "start", entry->core.start_utc);
    dump_old_signed(writer, "end", entry->core.end_utc);
    dump_old_unsigned(writer, "brand", entry->core.brand);
    dump_old_unsigned(writer, "extra_brands", entry->core.extra_brands);
    dump_old_unsigned(writer, "status", entry->core.status);
    dump_old_unsigned(writer, "kind", entry->core.kind);
    dump_old_unsigned(writer, "flags", entry->core.flags);
    dump_old_text(writer, "name", entry->name, sizeof entry->name);
    dump_old_text(writer, "slug", entry->slug, sizeof entry->slug);
    if (cal_event_series(slice, entry->core.id, series)) dump_old_hex(writer, "series", series, ID_BYTES);
    dump_old_end(writer);
}

static void print_events(dump_old_writer *writer, const cal_slice_t *slice) {
    const cal_entry_t *entry = next_event(slice, NULL);
    while (entry != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_event(writer, slice, entry);
        entry = next_event(slice, entry->core.id);
    }
}

static void print_brands(dump_old_writer *writer, const cal_slice_t *slice) {
    for (size_t index = 0; index < CAL_BRANDS_CAP; index++) {
        const cal_brand_t *brand = &slice->brand[index];
        if (brand->brand == 0) continue;
        dump_old_begin(writer, "calendar.brand");
        dump_old_unsigned(writer, "brand", brand->brand);
        dump_old_text(writer, "name", brand->name, sizeof brand->name);
        dump_old_text(writer, "url_base", brand->url_base, sizeof brand->url_base);
        dump_old_end(writer);
    }
}

static void print_series(dump_old_writer *writer, const cal_slice_t *slice) {
    const cal_series_t *entry = next_series(slice, NULL);
    while (entry != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        dump_old_begin(writer, "calendar.series");
        dump_old_hex(writer, "id", entry->id, ID_BYTES);
        dump_old_text(writer, "name", entry->name, sizeof entry->name);
        dump_old_end(writer);
        entry = next_series(slice, entry->id);
    }
}

void dump_old_calendar(dump_old_writer *writer) {
    const cal_slice_t *slice = dump_old_slice(writer, CLUB_SLICE_CALENDAR, sizeof(cal_slice_t));
    if (slice == NULL) return;
    print_brands(writer, slice);
    print_events(writer, slice);
    print_series(writer, slice);
    dump_old_begin(writer, "calendar.counts");
    dump_old_unsigned(writer, "events", slice->n_events);
    dump_old_unsigned(writer, "series", slice->n_series);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}
