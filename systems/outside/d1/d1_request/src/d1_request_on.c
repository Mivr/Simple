#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_glue.h"

static d1_request_work *work_of(ev_out *out) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(d1_request_work)) return NULL;
    return (d1_request_work *)(void *)scratch;
}

static void refuse(ev_out *out, const ev_head *head) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = head->seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    result.exchanged = 0;
    (void)d1_request_emit_result(out, &result);
}

static bool built(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event) {
    if (work == NULL || venue == NULL || !d1_request_go_valid(event)) return false;
    return d1_request_body_write(work, venue, event) && d1_request_templates(work);
}

void d1_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    d1_request_work *work = work_of(out);
    outcall_request fixed;
    unsigned char *tail;
    if (!built(work, d1_request_read_venue(view), event)) {
        refuse(out, head);
        return;
    }
    d1_request_fixed_of(work, head, event, &fixed);
    tail = d1_request_emit_request(out, &fixed, d1_request_tail_bytes(work));
    if (tail == NULL) return;
    d1_request_tail_of(work, tail);
    ev_commit(out);
}
