#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

enum { WANTED_CAP = 8 };

typedef struct wanted_event {
    uint8_t identity[STAFF_ID_BYTES];
    int64_t start_utc;
} wanted_event;

static wanted_event wanted[WANTED_CAP];

static const shifts_entry *entry_in(const shifts_roster *roster, const uint8_t identity[STAFF_ID_BYTES]) {
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        if (roster->event[index].state != SHIFTS_ENTRY_FREE && memcmp(roster->event[index].identity, identity, STAFF_ID_BYTES) == 0) {
            return &roster->event[index];
        }
    }
    return NULL;
}

static const shifts_series *series_in(const shifts_roster *roster, const uint8_t series[STAFF_ID_BYTES], int64_t start) {
    for (unsigned index = 0; index < SHIFTS_SERIES_CAP; index++) {
        const shifts_series *held = &roster->series[index];
        if (held->n_lines == 0 || memcmp(held->series, series, STAFF_ID_BYTES) != 0) continue;
        return start >= held->since_utc ? held : NULL;
    }
    return NULL;
}

static bool row_exists(const shifts_entry *held, uint8_t position, unsigned slot) {
    for (unsigned index = 0; held != NULL && index < held->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (held->row[index].position == position && held->row[index].slot == slot) return true;
    }
    return false;
}

static bool default_covers(const shifts_series *set, uint8_t position, unsigned slot) {
    unsigned before_line = 0;
    for (unsigned line = 0; set != NULL && line < set->n_lines && line < SHIFTS_LINES_CAP; line++) {
        if (set->line[line].position != position) continue;
        if (slot > before_line && slot <= before_line + set->line[line].count) return true;
        before_line += set->line[line].count;
    }
    return false;
}

static bool some_row_shows(const shifts_series *set, const shifts_entry *held) {
    for (unsigned index = 0; held != NULL && index < held->n_rows && index < SHIFTS_PER_EVENT; index++) {
        const shifts_row *row = &held->row[index];
        if (default_covers(set, row->position, row->slot)) {
            if ((row->flags & STAFF_ROW_REMOVED) == 0) return true;
        } else if ((row->flags & STAFF_ROW_ADDED) != 0 || row->person != 0) {
            return true;
        }
    }
    return false;
}

static bool some_head_is_open(const shifts_series *set, const shifts_entry *held) {
    for (unsigned line = 0; set != NULL && line < set->n_lines && line < SHIFTS_LINES_CAP; line++) {
        unsigned earlier = 0;
        for (unsigned other = 0; other < line; other++) {
            if (set->line[other].position == set->line[line].position) earlier += set->line[other].count;
        }
        for (unsigned head = 0; head < set->line[line].count; head++) {
            if (!row_exists(held, set->line[line].position, earlier + head + 1u)) return true;
        }
    }
    return false;
}

static bool qualifies(const shifts_roster *before, const venue_calendar_entry *entry, const venue_calendar_span *span) {
    const shifts_entry *held = entry_in(before, entry->core.event_id);
    const shifts_series *set;
    if (entry->used == 0 || entry->core.brand == 0) return false;
    if (entry->core.start_utc < span->from_utc || entry->core.start_utc >= span->to_utc) return false;
    if (held != NULL && held->state == SHIFTS_ENTRY_FROZEN) return false;
    set = series_in(before, entry->series, entry->core.start_utc);
    return some_row_shows(set, held) || some_head_is_open(set, held);
}

static bool wanted_before(const wanted_event *left, const wanted_event *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    return memcmp(left->identity, right->identity, STAFF_ID_BYTES) < 0;
}

static void insert_wanted(size_t count, const wanted_event *found) {
    size_t place = count;
    while (place > 0 && wanted_before(found, &wanted[place - 1u])) {
        wanted[place] = wanted[place - 1u];
        place--;
    }
    wanted[place] = *found;
}

static size_t collect(const shifts_roster *before, const venue_calendar_span *span) {
    const venue_calendar_calendar *calendar = shifts_bench_calendar();
    size_t count = 0;
    for (size_t index = 0; index < VENUE_CALENDAR_EVENTS_CAP && count < WANTED_CAP; index++) {
        wanted_event found;
        if (!qualifies(before, &calendar->events[index], span)) continue;
        memcpy(found.identity, calendar->events[index].core.event_id, STAFF_ID_BYTES);
        found.start_utc = calendar->events[index].core.start_utc;
        insert_wanted(count++, &found);
    }
    return count;
}

static void check_emitted(size_t emitted, size_t expected_count) {
    fuzz_require(emitted == expected_count);
    for (size_t index = 0; index < emitted; index++) {
        staff_frozen fact;
        fuzz_require(fuzz_out_kind((uint32_t)index) == STAFF_SHIFTS_EVENT_FROZEN);
        memcpy(&fact, fuzz_out_payload((uint32_t)index), sizeof fact);
        fuzz_require(shifts_same_id(fact.event, wanted[index].identity) && fact.start_utc == wanted[index].start_utc);
        fuzz_require(!fuzz_folded() || shifts_entry_of(bench_roster(), fact.event) != NULL);
        fuzz_require(!fuzz_folded() || shifts_entry_of(bench_roster(), fact.event)->state == SHIFTS_ENTRY_FROZEN);
    }
}

void fuzz_check_tick(const shifts_roster *before, int64_t time_us) {
    venue_calendar_span span;
    size_t count;
    int64_t now;
    if (time_us == INT64_MIN) {
        fuzz_require(fuzz_out_count() == 0 && memcmp(before, bench_roster(), sizeof *before) == 0);
        return;
    }
    now = time_us / 1000000;
    span.from_utc = now - SHIFTS_FREEZE_LOOKBACK_S;
    span.to_utc = now + 1;
    count = collect(before, &span);
    check_emitted(fuzz_out_count(), count < SHIFTS_FREEZE_PER_TICK ? count : SHIFTS_FREEZE_PER_TICK);
}
