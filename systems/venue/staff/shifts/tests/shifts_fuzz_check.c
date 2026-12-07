#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

enum { LIST_CAP = 8 };

static shifts_shift shown[SHIFTS_PER_EVENT];
static shifts_event listed[LIST_CAP];
static shifts_person_shift mine[LIST_CAP];
static const shifts_series *series_list[LIST_CAP];

static void check_series(const shifts_roster *roster) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < SHIFTS_SERIES_CAP; index++) {
        const shifts_series *held = &roster->series[index];
        unsigned heads = 0;
        if (held->n_lines == 0) continue;
        used++;
        fuzz_require(held->n_lines <= SHIFTS_LINES_CAP);
        for (unsigned line = 0; line < SHIFTS_LINES_CAP; line++) {
            if (line < held->n_lines) heads += held->line[line].count;
            else fuzz_require(held->line[line].count == 0 && held->line[line].position == 0);
        }
        fuzz_require(heads == held->n_heads && heads >= 1 && heads <= SHIFTS_DEFAULT_SHIFTS_CAP);
        for (uint32_t other = 0; other < index; other++) {
            fuzz_require(roster->series[other].n_lines == 0 || memcmp(roster->series[other].series, held->series, STAFF_ID_BYTES) != 0);
        }
    }
    fuzz_require(used == roster->n_series);
}

static void check_entry(const shifts_entry *entry) {
    fuzz_require(entry->n_rows <= SHIFTS_PER_EVENT);
    fuzz_require(entry->state == SHIFTS_ENTRY_OPEN || entry->state == SHIFTS_ENTRY_FROZEN);
    for (unsigned row = 0; row < SHIFTS_PER_EVENT; row++) {
        const shifts_row *held = &entry->row[row];
        if (row >= entry->n_rows) {
            fuzz_require(shifts_bytes_zero(held, sizeof *held));
            continue;
        }
        fuzz_require(held->slot != 0);
        for (unsigned other = 0; other < row; other++) {
            fuzz_require(entry->row[other].position != held->position || entry->row[other].slot != held->slot);
        }
    }
}

static void check_entries(const shifts_roster *roster) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &roster->event[index];
        if (entry->state == SHIFTS_ENTRY_FREE) continue;
        used++;
        check_entry(entry);
        for (uint32_t other = 0; other < index; other++) {
            fuzz_require(roster->event[other].state == SHIFTS_ENTRY_FREE ||
                         !shifts_same_id(roster->event[other].identity, entry->identity));
        }
    }
    fuzz_require(used == roster->n_events);
}

static void check_notes(const shifts_roster *roster) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        const shifts_note *note = &roster->note[index];
        if (note->position == 0) continue;
        used++;
        fuzz_require(note->text[0] != 0);
        for (uint32_t other = 0; other < index; other++) {
            const shifts_note *earlier = &roster->note[other];
            fuzz_require(earlier->position == 0 || earlier->position != note->position || earlier->slot != note->slot ||
                         !shifts_same_id(earlier->event, note->event));
        }
    }
    fuzz_require(used == roster->n_notes);
}

void fuzz_check_roster(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_POSITIONS_CAP; index++) {
        fuzz_require(roster->position[index].number == 0 || roster->position[index].number == index + 1u);
    }
    check_series(roster);
    check_entries(roster);
    check_notes(roster);
}

static void check_view(const shifts_roster *roster, const shifts_event *event) {
    size_t count = shifts_view(roster, event, shown, SHIFTS_PER_EVENT);
    fuzz_require(count <= SHIFTS_PER_EVENT);
    for (size_t index = 1; index < count; index++) {
        fuzz_require(shown[index - 1u].position < shown[index].position ||
                     (shown[index - 1u].position == shown[index].position && shown[index - 1u].slot < shown[index].slot));
    }
    fuzz_require(shifts_view(roster, event, shown, 1) <= 1);
}

static void check_ranges(const shifts_reader *reader, const uint8_t *seed) {
    venue_calendar_span span = {.from_utc = fuzz_time(seed[10], fuzz_u64(seed)), .to_utc = fuzz_time(seed[11], fuzz_u64(seed + 8))};
    shifts_query query = {.person = seed[12], .from_utc = span.from_utc, .to_utc = span.to_utc};
    size_t count = shifts_events_between(reader, &span, listed, LIST_CAP);
    for (size_t index = 1; index < count && index < LIST_CAP; index++) {
        fuzz_require(listed[index - 1u].start_utc <= listed[index].start_utc);
    }
    (void)shifts_of_person(reader, &query, mine, LIST_CAP);
    (void)shifts_orphans(reader, listed, LIST_CAP);
}

void fuzz_check_reads(const shifts_roster *roster, const uint8_t *seed) {
    shifts_reader reader = shifts_bench_reader();
    shifts_event event;
    uint8_t identity[STAFF_ID_BYTES];
    for (uint8_t index = 0; index < FUZZ_EVENTS; index++) {
        fuzz_event_id(index, identity);
        if (shifts_event_of(&reader, identity, &event)) check_view(roster, &event);
    }
    check_ranges(&reader, seed);
    fuzz_require(shifts_default_series(roster, series_list, LIST_CAP) == roster->n_series);
    for (size_t index = 1; index < roster->n_series && index < LIST_CAP; index++) {
        fuzz_require(series_list[index - 1u]->since_utc <= series_list[index]->since_utc);
    }
}
