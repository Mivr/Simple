#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct freeze_run {
    const shifts_reader *reader;
    ev_out *out;
    uint32_t free_entries;
    uint32_t emitted;
    bool more;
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

bool shifts_freezable(const shifts_reader *reader, const venue_calendar_entry *known, uint32_t free_entries,
                      staff_frozen *fact) {
    const shifts_entry *entry = shifts_entry_of(reader->roster, known->core.event_id);
    memset(fact, 0, sizeof *fact);
    fact->start_utc = known->core.start_utc;
    fact->end_utc = known->core.end_utc;
    if (entry != NULL && entry->state == SHIFTS_ENTRY_FROZEN) return false;
    if (entry == NULL && free_entries == 0) return false;
    memcpy(fact->event, known->core.event_id, STAFF_ID_BYTES);
    (void)venue_calendar_event_series(reader->calendar, known->core.event_id, fact->series);
    return has_a_shift(reader->roster, entry, fact);
}

static bool freeze_one(void *context, const venue_calendar_entry *known) {
    freeze_run *run = context;
    staff_frozen fact;
    if (!shifts_freezable(run->reader, known, run->free_entries, &fact)) return true;
    if (run->emitted >= SHIFTS_FREEZE_PER_TICK) {
        run->more = true;
        return false;
    }
    if (!shifts_emit_event_frozen(run->out, &fact)) return false;
    if (shifts_entry_of(run->reader->roster, fact.event) == NULL) run->free_entries--;
    run->emitted++;
    return true;
}

void shifts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    shifts_reader reader = {.roster = shifts_read_roster(view), .calendar = shifts_read_calendar(view)};
    freeze_run run = {.reader = &reader, .out = out};
    clockwake_need need = {.seconds = 1, .data_time = false};
    venue_calendar_span span;
    int64_t now;
    if (reader.roster == NULL || reader.calendar == NULL) return;
    if (!ev_time_known(head)) {
        (void)clockwake_after_tick(out, STAFF_CLOCK_WAKE, clockwake_data(0, false), event);
        return;
    }
    now = shifts_seconds_of(head->time_us);
    run.free_entries = shifts_free_entries(reader.roster);
    span = shifts_freeze_span(now);
    shifts_scan(reader.calendar, &span, freeze_one, &run);
    if (!run.more) need = shifts_next_start(reader.calendar, now);
    (void)clockwake_after_tick(out, STAFF_CLOCK_WAKE, need, event);
}
