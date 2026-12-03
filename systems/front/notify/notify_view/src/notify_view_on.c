#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

static notify_view_subject notify_view_subject_of(const ev_view *view, const notify_answered *event) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    notify_view_subject subject = {.answered = event, .list = notify_view_read_list(view),
                                   .people = notify_view_read_people(view),
                                   .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    return subject;
}

void notify_view_on_answered(const ev_view *view, const ev_head *head, const notify_answered *event, ev_out *out) {
    notify_view_subject subject = notify_view_subject_of(view, event);
    notify_view_plan plan = notify_view_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = notify_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
