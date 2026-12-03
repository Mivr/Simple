#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

static bool series_unchanged(const venue_calendar_calendar *calendar, const calendar_put_event_series *event) {
    const venue_calendar_entry *entry = venue_calendar_event(calendar, event->event_id);
    if (entry == NULL) return cal_all_zero(event->series_id, CAL_ID_BYTES);
    return memcmp(entry->series, event->series_id, CAL_ID_BYTES) == 0;
}

void cal_on_put_event_series(const ev_view *view, const ev_head *head, const calendar_put_event_series *event,
                             ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    bool known;
    (void)head;
    if (calendar == NULL) return;
    known = venue_calendar_event(calendar, event->event_id) != NULL;
    if (!known && !cal_all_zero(event->series_id, CAL_ID_BYTES) && cal_events_full(calendar)) {
        (void)cal_reject(out, event->event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    if (series_unchanged(calendar, event)) return;
    (void)cal_emit_calendar_event_series_set(out, event);
}

static uint8_t series_problem(const venue_calendar_calendar *calendar, const calendar_put_series *event, core_str_t text,
                              bool shaped) {
    bool known = venue_calendar_series(calendar, event->series_id) != NULL;
    if (cal_all_zero(event->series_id, CAL_ID_BYTES)) return CALENDAR_REJECTED_BAD_SERIES;
    if (!shaped || !cal_text_valid(text)) return CALENDAR_REJECTED_BAD_TEXT;
    if (!known && cal_series_full(calendar)) return CALENDAR_REJECTED_FULL;
    return CAL_NO_PROBLEM;
}

static bool emit_series(ev_out *out, const calendar_put_series *event, core_str_t text) {
    unsigned char *tail = cal_emit_calendar_series_set(out, event, (uint32_t)text.len);
    if (tail == NULL) return false;
    if (text.len > 0) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}

void cal_on_put_series(const ev_view *view, const ev_head *head, const calendar_put_series *event, ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    const venue_calendar_series_entry *stored;
    core_str_t text;
    bool shaped = cal_tail_text(view, event->name_bytes, &text);
    uint8_t problem;
    (void)head;
    if (calendar == NULL) return;
    problem = series_problem(calendar, event, text, shaped);
    if (problem != CAL_NO_PROBLEM) {
        (void)cal_reject(out, event->series_id, problem);
        return;
    }
    stored = venue_calendar_series(calendar, event->series_id);
    if (stored != NULL && cal_padded_equal(stored->name, sizeof stored->name, text)) return;
    (void)emit_series(out, event, text);
}

void cal_on_drop_series(const ev_view *view, const ev_head *head, const calendar_drop_series *event, ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    (void)head;
    if (calendar == NULL || venue_calendar_series(calendar, event->series_id) == NULL) return;
    (void)cal_emit_calendar_series_removed(out, event);
}
