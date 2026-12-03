#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

static calendar_view_plan calendar_view_broken(void) {
    return (calendar_view_plan){.fill = calendar_view_fill_broken, .is_error = 1};
}

static bool calendar_view_nights_hold(const calendar_answered *event) {
    int64_t nights = (int64_t)event->last_night - (int64_t)event->first_night + 1;
    if (event->outcome == CALENDAR_OUTCOME_FOUND) return nights == 1;
    return nights >= 1 && nights <= CALENDAR_VIEW_NIGHTS_MAX;
}

static const rows_fill_fn calendar_view_fills[CALENDAR_OUTCOME_FOUND_RANGE + 1] = {
    [CALENDAR_OUTCOME_UPCOMING] = calendar_view_fill_upcoming,
    [CALENDAR_OUTCOME_FOUND] = calendar_view_fill_find,
    [CALENDAR_OUTCOME_SERIES] = calendar_view_fill_series,
    [CALENDAR_OUTCOME_FOUND_RANGE] = calendar_view_fill_find,
};

static const uint16_t calendar_view_tools[CALENDAR_OUTCOME_FOUND_RANGE + 1] = {
    [CALENDAR_OUTCOME_UPCOMING] = CALENDAR_VIEW_TOOL_UPCOMING,
    [CALENDAR_OUTCOME_FOUND] = CALENDAR_VIEW_TOOL_FIND,
    [CALENDAR_OUTCOME_SERIES] = CALENDAR_VIEW_TOOL_SERIES,
    [CALENDAR_OUTCOME_FOUND_RANGE] = CALENDAR_VIEW_TOOL_FIND,
};

static bool calendar_view_arguments_hold(const calendar_answered *event) {
    if (event->outcome == CALENDAR_OUTCOME_UPCOMING) return event->limit >= 1u && event->limit <= CALENDAR_VIEW_LIMIT_MAX;
    if (event->outcome == CALENDAR_OUTCOME_SERIES) return true;
    return calendar_view_nights_hold(event);
}

static calendar_view_plan calendar_view_read(const calendar_answered *event) {
    if (event->outcome >= sizeof calendar_view_fills / sizeof calendar_view_fills[0]) return calendar_view_broken();
    if (calendar_view_fills[event->outcome] == NULL) return calendar_view_broken();
    if (event->call.ticket.tool != calendar_view_tools[event->outcome]) return calendar_view_broken();
    if (!calendar_view_arguments_hold(event)) return calendar_view_broken();
    return (calendar_view_plan){.fill = calendar_view_fills[event->outcome]};
}

calendar_view_plan calendar_view_plan_for(const calendar_view_subject *subject, uint32_t tail_bytes) {
    const calendar_answered *event = subject->answered;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= CALENDAR_TOOLS) return calendar_view_broken();
    if (subject->calendar == NULL || subject->scratch == NULL) return calendar_view_broken();
    if (event->outcome == CALENDAR_OUTCOME_BAD_ARGUMENTS) {
        return (calendar_view_plan){.fill = calendar_view_fill_bad_arguments, .is_error = 1};
    }
    return calendar_view_read(event);
}

static uint32_t calendar_view_measure(rows_reply *reply, uint64_t conn, call_reply *fixed, bool *invalid) {
    uint32_t bytes = rows_prepare(reply, conn, fixed);
    if (!*invalid || fixed->overflow != 0u) return bytes;
    reply->fill = calendar_view_fill_invalid;
    reply->is_error = 1;
    *invalid = false;
    return rows_prepare(reply, conn, fixed);
}

static calendar_view_subject calendar_view_subject_of(const ev_view *view, const ev_head *head, const calendar_answered *event,
                                                      ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    calendar_view_subject subject = {.answered = event, .calendar = calendar_view_read_calendar(view),
                                     .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                     .now_utc = calendar_view_seconds_of(head->time_us)};
    if (scratch != NULL && scratch_bytes == sizeof(calendar_view_scratch)) subject.scratch = scratch;
    return subject;
}

void calendar_view_on_calendar_answered(const ev_view *view, const ev_head *head, const calendar_answered *event, ev_out *out) {
    bool invalid = false;
    calendar_view_subject subject = calendar_view_subject_of(view, head, event, out);
    calendar_view_plan plan = calendar_view_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes;
    unsigned char *reply_tail;
    subject.invalid = &invalid;
    bytes = calendar_view_measure(&reply, event->call.ticket.conn, &fixed, &invalid);
    reply_tail = calendar_view_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
