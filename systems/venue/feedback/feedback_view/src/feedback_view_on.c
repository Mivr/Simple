#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

enum { FEEDBACK_VIEW_MICROSECONDS = 1000000 };

static feedback_view_subject feedback_view_subject_of(const ev_view *view, const ev_head *head, const feedback_answered *event) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    feedback_view_subject subject = {.answered = event, .book = feedback_view_read_book(view),
                                     .people = feedback_view_read_people(view),
                                     .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                     .time_known = ev_time_known(head)};
    if (subject.time_known) subject.now = head->time_us / FEEDBACK_VIEW_MICROSECONDS;
    return subject;
}

void feedback_view_on_answered(const ev_view *view, const ev_head *head, const feedback_answered *event, ev_out *out) {
    feedback_view_subject subject = feedback_view_subject_of(view, head, event);
    feedback_view_plan plan = feedback_view_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = feedback_view_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
