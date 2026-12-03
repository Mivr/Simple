#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_fuzz.h"

enum { WANTED_CAP = 8 };

typedef struct {
    uint8_t identity[STAFF_ID_BYTES];
    int64_t start_utc;
} wanted_event;

static wanted_event wanted[WANTED_CAP];
static shifts_shift shown[SHIFTS_PER_EVENT];

static bool qualifies(const shifts_roster *before, const venue_calendar_entry *entry, const venue_calendar_span *span) {
    const shifts_entry *held = shifts_entry_of(before, entry->core.event_id);
    shifts_event planned = {.start_utc = entry->core.start_utc, .end_utc = entry->core.end_utc, .state = SHIFTS_STATE_PLANNED};
    if (entry->used == 0 || entry->core.brand == 0) return false;
    if (entry->core.start_utc < span->from_utc || entry->core.start_utc >= span->to_utc) return false;
    if (held != NULL && held->state == SHIFTS_ENTRY_FROZEN) return false;
    memcpy(planned.identity, entry->core.event_id, STAFF_ID_BYTES);
    memcpy(planned.series, entry->series, STAFF_ID_BYTES);
    return shifts_view(before, &planned, shown, 1) > 0;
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
    const venue_calendar_calendar *calendar = bench_calendar();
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
        ev_head head;
        const unsigned char *payload = NULL;
        staff_frozen fact;
        fuzz_require(evtest_output(&bench_kit()->bench, (uint32_t)index, &head, &payload));
        fuzz_require(head.kind == STAFF_SHIFTS_EVENT_FROZEN);
        memcpy(&fact, payload, sizeof fact);
        fuzz_require(shifts_same_id(fact.event, wanted[index].identity) && fact.start_utc == wanted[index].start_utc);
        fuzz_require(shifts_entry_of(bench_roster(), fact.event) != NULL);
        fuzz_require(shifts_entry_of(bench_roster(), fact.event)->state == SHIFTS_ENTRY_FROZEN);
    }
}

void fuzz_check_tick(const shifts_roster *before, int64_t time_us) {
    venue_calendar_span span;
    size_t count;
    int64_t now;
    if (time_us == INT64_MIN) {
        fuzz_require(bench_count() == 0 && memcmp(before, bench_roster(), sizeof *before) == 0);
        return;
    }
    now = time_us / 1000000;
    span.from_utc = now - SHIFTS_FREEZE_LOOKBACK_S;
    span.to_utc = now + 1;
    count = collect(before, &span);
    check_emitted(bench_count(), count < SHIFTS_FREEZE_PER_TICK ? count : SHIFTS_FREEZE_PER_TICK);
}
