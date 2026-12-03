#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_money/src/view_money_glue.h"

static view_money_plan view_money_broken(void) {
    return (view_money_plan){.fill = view_money_fill_broken, .is_error = 1};
}

static bool view_money_night_holds(int32_t night) {
    return night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
}

static bool view_money_range_holds(const money_answered_money *event) {
    int64_t nights = (int64_t)event->last_night - (int64_t)event->first_night + 1;
    if (!view_money_night_holds(event->first_night) || !view_money_night_holds(event->last_night)) return false;
    if (nights < 1 || nights > VIEW_MONEY_NIGHTS_MAX) return false;
    return event->offset <= MONEY_LIST_OFFSET_MAX;
}

static view_money_plan view_money_read(const money_answered_money *event) {
    if (event->call.ticket.tool == VIEW_MONEY_TOOL_GET && view_money_night_holds(event->night)) {
        return (view_money_plan){.fill = view_money_fill_get};
    }
    if (event->call.ticket.tool == VIEW_MONEY_TOOL_LIST && view_money_range_holds(event)) {
        return (view_money_plan){.fill = view_money_fill_list};
    }
    return view_money_broken();
}

static bool view_money_writes(const money_answered_money *event) {
    if (event->call.ticket.tool != VIEW_MONEY_TOOL_SET) return false;
    return event->outcome == MONEY_OUTCOME_CHANGED || event->outcome == MONEY_OUTCOME_UNCHANGED ||
           event->outcome == MONEY_OUTCOME_REFUSED;
}

static view_money_plan view_money_write(const money_answered_money *event) {
    if (!view_money_writes(event)) return view_money_broken();
    return (view_money_plan){.fill = view_money_fill_set, .is_error = event->outcome == MONEY_OUTCOME_REFUSED};
}

view_money_plan view_money_plan_for(const view_money_subject *subject, uint32_t tail_bytes) {
    const money_answered_money *event = subject->answered;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= MONEY_TOOLS_OF_MONEY) return view_money_broken();
    if (subject->sales == NULL || subject->venue == NULL || subject->forecasts == NULL) return view_money_broken();
    if (event->outcome == MONEY_OUTCOME_BAD_ARGUMENTS) {
        return (view_money_plan){.fill = view_money_fill_bad_arguments, .is_error = 1};
    }
    if (event->outcome == MONEY_OUTCOME_READ) return view_money_read(event);
    return view_money_write(event);
}

static view_money_subject view_money_subject_of(const ev_view *view, const ev_head *head,
                                                const money_answered_money *event) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    return (view_money_subject){.answered = event, .sales = view_money_read_sales(view),
                                .venue = view_money_read_venue(view), .forecasts = view_money_read_forecasts(view),
                                .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                .now_utc = view_money_seconds_of(head->time_us)};
}

void view_money_on_answered_money(const ev_view *view, const ev_head *head, const money_answered_money *event,
                                  ev_out *out) {
    view_money_subject subject = view_money_subject_of(view, head, event);
    view_money_plan plan = view_money_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_money_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
