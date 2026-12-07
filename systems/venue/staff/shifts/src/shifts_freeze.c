#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct freeze_run {
    const shifts_reader *reader;
    ev_out *out;
    uint32_t free_entries;
    uint32_t emitted;
} freeze_run;

static bool has_a_shift(const shifts_roster *roster, const shifts_entry *entry, const staff_frozen *fact) {
    shifts_scope scope;
    shifts_walk walk;
    shifts_item item;
    memset(&scope, 0, sizeof scope);
    scope.roster = roster;
    scope.entry = entry;
    scope.defaults = shifts_applying(roster, fact->series, fact->start_utc);
    scope.state = SHIFTS_STATE_PLANNED;
    shifts_walk_start(&walk, &scope);
    return shifts_walk_next(&walk, &item);
}

static bool freeze_one(void *context, const venue_calendar_entry *known) {
    freeze_run *run = context;
    const shifts_entry *entry = shifts_entry_of(run->reader->roster, known->core.event_id);
    staff_frozen fact = {.start_utc = known->core.start_utc, .end_utc = known->core.end_utc};
    if (run->emitted >= SHIFTS_FREEZE_PER_TICK) return false;
    if (entry != NULL && entry->state == SHIFTS_ENTRY_FROZEN) return true;
    if (entry == NULL && run->free_entries == 0) return true;
    memcpy(fact.event, known->core.event_id, STAFF_ID_BYTES);
    (void)venue_calendar_event_series(run->reader->calendar, known->core.event_id, fact.series);
    if (!has_a_shift(run->reader->roster, entry, &fact)) return true;
    if (!shifts_emit_event_frozen(run->out, &fact)) return false;
    if (entry == NULL) run->free_entries--;
    run->emitted++;
    return run->emitted < SHIFTS_FREEZE_PER_TICK;
}

void shifts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    shifts_reader reader = {.roster = shifts_read_roster(view), .calendar = shifts_read_calendar(view)};
    freeze_run run = {.reader = &reader, .out = out};
    venue_calendar_span span;
    int64_t now;
    (void)event;
    if (reader.roster == NULL || reader.calendar == NULL || !ev_time_known(head)) return;
    now = shifts_seconds_of(head->time_us);
    span.from_utc = shifts_clamped_add(now, -(int64_t)SHIFTS_FREEZE_LOOKBACK_S);
    span.to_utc = shifts_clamped_add(now, 1);
    run.free_entries = SHIFTS_EVENTS_CAP - (reader.roster->n_events < SHIFTS_EVENTS_CAP ? reader.roster->n_events : SHIFTS_EVENTS_CAP);
    shifts_scan(reader.calendar, &span, freeze_one, &run);
}
