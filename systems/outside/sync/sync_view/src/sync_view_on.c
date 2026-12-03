#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

static sync_view_plan sync_view_broken(void) {
    return (sync_view_plan){.fill = sync_view_fill_broken, .is_error = 1};
}

static bool sync_view_requested_holds(const sync_answered *event) {
    if (event->call.ticket.tool != SYNC_TOOL_NOW) return false;
    return event->systems >= 1u && event->systems <= SYNC_SYSTEMS_ALL;
}

sync_view_plan sync_view_plan_for(const sync_answered *event, uint32_t tail_bytes) {
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= SYNC_TOOL_COUNT) return sync_view_broken();
    if (event->outcome == SYNC_OUTCOME_BAD_ARGUMENTS) {
        return (sync_view_plan){.fill = sync_view_fill_bad_arguments, .is_error = 1};
    }
    if (event->outcome == SYNC_OUTCOME_STATUS && event->call.ticket.tool == SYNC_TOOL_STATUS) {
        return (sync_view_plan){.fill = sync_view_fill_status};
    }
    if (event->outcome == SYNC_OUTCOME_REQUESTED && sync_view_requested_holds(event)) {
        return (sync_view_plan){.fill = sync_view_fill_requested};
    }
    return sync_view_broken();
}

static sync_view_subject sync_view_subject_of(const ev_view *view, const sync_answered *event, const unsigned char *tail,
                                              uint32_t tail_bytes) {
    return (sync_view_subject){.answered = event,
                               .status = sync_view_read_status(view),
                               .venue = sync_view_read_venue(view),
                               .money = sync_view_read_money(view),
                               .text = {.ptr = (const char *)tail, .len = tail_bytes}};
}

void sync_view_on_sync_answered(const ev_view *view, const ev_head *head, const sync_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    sync_view_plan plan = sync_view_plan_for(event, tail_bytes);
    sync_view_subject subject = sync_view_subject_of(view, event, tail, tail_bytes);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = sync_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
