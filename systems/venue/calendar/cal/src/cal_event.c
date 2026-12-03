#include <string.h>

#include "systems/venue/calendar/cal/src/cal_glue.h"

bool cal_reject(ev_out *out, const uint8_t *subject, uint8_t reason) {
    calendar_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.subject, subject, CAL_ID_BYTES);
    rejected.reason = reason;
    return cal_emit_calendar_rejected(out, &rejected);
}

static uint8_t room_problem(const venue_calendar_calendar *calendar, const uint8_t *identity) {
    bool known = venue_calendar_event(calendar, identity) != NULL;
    return !known && cal_events_full(calendar) ? CALENDAR_REJECTED_FULL : CAL_NO_PROBLEM;
}

static bool core_unchanged(const venue_calendar_calendar *calendar, const calendar_put_event *event) {
    const venue_calendar_entry *entry = venue_calendar_event(calendar, event->event_id);
    return entry != NULL && memcmp(&entry->core, event, sizeof *event) == 0;
}

void cal_on_put_event(const ev_view *view, const ev_head *head, const calendar_put_event *event, ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    calendar_event_set fact;
    uint8_t problem;
    (void)head;
    if (calendar == NULL) return;
    problem = cal_core_problem(calendar, event);
    if (problem == CAL_NO_PROBLEM) problem = room_problem(calendar, event->event_id);
    if (problem != CAL_NO_PROBLEM) {
        (void)cal_reject(out, event->event_id, problem);
        return;
    }
    if (core_unchanged(calendar, event)) return;
    memcpy(&fact, event, sizeof fact);
    (void)cal_emit_calendar_event_set(out, &fact);
}

void cal_on_drop_event(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    (void)head;
    if (calendar == NULL || venue_calendar_event(calendar, event->event_id) == NULL) return;
    (void)cal_emit_calendar_event_removed(out, event);
}

static void put_text(const ev_view *view, const calendar_put_name *event, ev_out *out, bool slug) {
    const venue_calendar_calendar *calendar = cal_read_calendar(view);
    const venue_calendar_entry *entry;
    core_str_t text = {NULL, 0};
    uint8_t problem = CAL_NO_PROBLEM;
    if (calendar == NULL) return;
    if (!cal_tail_text(view, event->text_bytes, &text) || !cal_text_valid(text)) problem = CALENDAR_REJECTED_BAD_TEXT;
    if (problem == CAL_NO_PROBLEM) problem = room_problem(calendar, event->event_id);
    if (problem != CAL_NO_PROBLEM) {
        (void)cal_reject(out, event->event_id, problem);
        return;
    }
    entry = venue_calendar_event(calendar, event->event_id);
    if (entry != NULL && cal_padded_equal(slug ? entry->slug : entry->name, VENUE_CALENDAR_TEXT, text)) return;
    (void)cal_emit_text_fact(out, event, text, slug);
}

void cal_on_put_name(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out) {
    (void)head;
    put_text(view, event, out, false);
}

void cal_on_put_slug(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out) {
    (void)head;
    put_text(view, event, out, true);
}
