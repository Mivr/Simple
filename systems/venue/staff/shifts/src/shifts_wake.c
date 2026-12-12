#include <stdbool.h>
#include <stddef.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

typedef struct need_run {
    const shifts_reader *reader;
    uint32_t free_entries;
    bool found;
} need_run;

typedef struct start_run {
    int64_t first;
    bool found;
} start_run;

const clockwake_probe shifts_clock_probe = {
    .selector = "staff.roster", .wake_offset = offsetof(shifts_roster, wake_s), .need = shifts_need_view};

uint32_t shifts_free_entries(const shifts_roster *roster) {
    if (roster->n_events >= SHIFTS_EVENTS_CAP) return 0;
    return SHIFTS_EVENTS_CAP - roster->n_events;
}

venue_calendar_span shifts_freeze_span(int64_t now) {
    venue_calendar_span span = {.from_utc = shifts_clamped_add(now, -(int64_t)SHIFTS_FREEZE_LOOKBACK_S),
                                .to_utc = shifts_clamped_add(now, 1)};
    return span;
}

static bool find_freezable(void *context, const venue_calendar_entry *known) {
    need_run *run = context;
    staff_frozen fact;
    run->found = shifts_freezable(run->reader, known, run->free_entries, &fact);
    return !run->found;
}

static bool find_start(void *context, const venue_calendar_entry *known) {
    start_run *run = context;
    if (!run->found || known->core.start_utc < run->first) run->first = known->core.start_utc;
    run->found = true;
    return true;
}

clockwake_need shifts_next_start(const venue_calendar_calendar *calendar, int64_t now) {
    venue_calendar_span span = {.from_utc = shifts_clamped_add(now, 1),
                                .to_utc = shifts_clamped_add(now, CLOCKWAKE_DATA_MAX_S + 1)};
    start_run run = {.first = 0, .found = false};
    shifts_scan(calendar, &span, find_start, &run);
    if (!run.found) return clockwake_data(CLOCKWAKE_DATA_MAX_S, true);
    return clockwake_data(run.first - now, true);
}

clockwake_need shifts_need(const shifts_roster *roster, const venue_calendar_calendar *calendar, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    shifts_reader reader = {.roster = roster, .calendar = calendar};
    need_run run = {.reader = &reader, .found = false};
    venue_calendar_span span;
    int64_t now;
    if (roster == NULL || calendar == NULL) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    now = shifts_seconds_of(time_us);
    run.free_entries = shifts_free_entries(roster);
    span = shifts_freeze_span(now);
    shifts_scan(calendar, &span, find_freezable, &run);
    return run.found ? one : shifts_next_start(calendar, now);
}

clockwake_need shifts_need_view(const ev_view *view, int64_t time_us) {
    return shifts_need(shifts_read_roster(view), shifts_read_calendar(view), time_us);
}

void shifts_post_step(const ev_view *view, const ev_head *head, ev_out *out) {
    const shifts_roster *roster = shifts_read_roster(view);
    if (roster == NULL) return;
    (void)clockwake_after_step(out, STAFF_CLOCK_WAKE, shifts_need_view(view, head->time_us), roster->wake_s);
}

void shifts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)event;
    (void)clockwake_after_start(out, STAFF_CLOCK_WAKE, shifts_need_view(view, head->time_us));
}

void shifts_on_answered(const ev_view *view, const ev_head *head, const staff_answered_shifts *event, ev_out *out) {
    (void)event;
    shifts_post_step(view, head, out);
}

static void post_lifted(const ev_view *view, ev_out *out) {
    const shifts_roster *roster = shifts_read_roster(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (roster == NULL) return;
    (void)clockwake_after_step(out, STAFF_CLOCK_WAKE, lifted, roster->wake_s);
}

void shifts_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void shifts_on_event_series_set(const ev_view *view, const ev_head *head, const calendar_put_event_series *event,
                                ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}
