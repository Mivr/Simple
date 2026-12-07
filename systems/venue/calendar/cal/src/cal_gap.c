#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

enum { BOUNDS_KNOWN = CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST };

typedef struct cal_gap_scan {
    const calendar_drop_event_gap *gap;
    const venue_calendar_calendar *calendar;
    bool series;
} cal_gap_scan;

static bool gap_is_malformed(const calendar_drop_event_gap *gap) {
    return !cal_all_zero(gap->reserved, sizeof gap->reserved) || (gap->bounds & ~BOUNDS_KNOWN) != 0;
}

static bool gap_holds(const calendar_drop_event_gap *gap, const uint8_t *identity) {
    bool above = (gap->bounds & CALENDAR_GAP_FROM_LOWEST) != 0 || memcmp(gap->after, identity, CAL_ID_BYTES) < 0;
    bool below = (gap->bounds & CALENDAR_GAP_TO_HIGHEST) != 0 || memcmp(identity, gap->before, CAL_ID_BYTES) < 0;
    return above && below;
}

static bool comes_next(const cal_gap_scan *scan, const uint8_t *identity, const uint8_t *last, const uint8_t *best) {
    if (!gap_holds(scan->gap, identity)) return false;
    if (last != NULL && memcmp(identity, last, CAL_ID_BYTES) <= 0) return false;
    return best == NULL || memcmp(identity, best, CAL_ID_BYTES) < 0;
}

static const uint8_t *identity_at(const cal_gap_scan *scan, size_t index) {
    if (scan->series) {
        const venue_calendar_series_entry *series = venue_calendar_series_at(scan->calendar, index);
        return series == NULL ? NULL : series->series_id;
    }
    const venue_calendar_entry *entry = venue_calendar_event_at(scan->calendar, index);
    return entry == NULL ? NULL : entry->core.event_id;
}

static const uint8_t *next_inside(const cal_gap_scan *scan, const uint8_t *last) {
    const uint8_t *best = NULL;
    size_t cap = scan->series ? VENUE_CALENDAR_SERIES_CAP : VENUE_CALENDAR_EVENTS_CAP;
    for (size_t index = 0; index < cap; index++) {
        const uint8_t *identity = identity_at(scan, index);
        if (identity != NULL && comes_next(scan, identity, last, best)) best = identity;
    }
    return best;
}

static bool emit_removal(ev_out *out, const uint8_t *identity, bool series) {
    calendar_drop_event removed;
    calendar_drop_series gone;
    memcpy(removed.event_id, identity, CAL_ID_BYTES);
    memcpy(gone.series_id, identity, CAL_ID_BYTES);
    return series ? cal_emit_calendar_series_removed(out, &gone) : cal_emit_calendar_event_removed(out, &removed);
}

static void remove_inside(const ev_view *view, const calendar_drop_event_gap *gap, ev_out *out, bool series) {
    cal_gap_scan scan = {.gap = gap, .calendar = cal_read_calendar(view), .series = series};
    const uint8_t *last = NULL;
    if (scan.calendar == NULL) return;
    if (gap_is_malformed(gap)) {
        (void)cal_reject(out, gap->after, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    for (uint32_t count = 0; count < CAL_REMOVES_MAX; count++) {
        const uint8_t *identity = next_inside(&scan, last);
        if (identity == NULL || !emit_removal(out, identity, series)) return;
        last = identity;
    }
}

void cal_on_drop_event_gap(const ev_view *view, const ev_head *head, const calendar_drop_event_gap *event, ev_out *out) {
    (void)head;
    remove_inside(view, event, out, false);
}

void cal_on_drop_series_gap(const ev_view *view, const ev_head *head, const calendar_drop_event_gap *event, ev_out *out) {
    (void)head;
    remove_inside(view, event, out, true);
}
