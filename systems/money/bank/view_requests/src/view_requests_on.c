#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_requests/src/view_requests_glue.h"

int32_t view_requests_today_of(int64_t time_us) {
    int64_t seconds = time_us == INT64_MIN ? 0 : time_us / VIEW_REQUESTS_MICROSECONDS;
    return eutime_local_day(seconds, VIEW_REQUESTS_UTC_OFFSET_S);
}

static view_requests_subject view_requests_subject_of(const ev_view *view, const bank_answered_requests *event, int64_t time_us,
                                                    ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_requests_subject subject = {.answered = event,
                                     .bank = view_requests_read_bank(view),
                                     .invoices = view_requests_read_invoices(view),
                                     .venue = view_requests_read_venue(view),
                                     .wallet = view_requests_read_wallet(view),
                                     .reasons = view_requests_read_reasons(view),
                                     .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                     .today = view_requests_today_of(time_us)};
    if (scratch != NULL && scratch_bytes == sizeof(view_requests_scratch)) subject.scratch = scratch;
    return subject;
}

void view_requests_on_answered(const ev_view *view, const ev_head *head, const bank_answered_requests *event, ev_out *out) {
    view_requests_subject subject = view_requests_subject_of(view, event, head->time_us, out);
    view_requests_plan plan = view_requests_plan_for(&subject);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_requests_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
