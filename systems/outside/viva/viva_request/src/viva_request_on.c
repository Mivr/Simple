#include <string.h>

#include "systems/outside/viva/viva_request/src/viva_request_glue.h"

static viva_request_work *work_of(ev_out *out) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(viva_request_work)) return NULL;
    return (viva_request_work *)(void *)scratch;
}

static void refuse(ev_out *out, const ev_head *head) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = head->seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    (void)viva_request_emit_result(out, &result);
}

static bool built(viva_request_work *work, const viva_parse_config *config, const outcall_go *event) {
    if (work == NULL || config == NULL) return false;
    memset(work, 0, sizeof *work);
    return viva_request_plan_of(config, event, &work->plan) && viva_request_templates(work);
}

void viva_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    viva_request_work *work = work_of(out);
    outcall_request fixed;
    unsigned char *tail;
    if (!built(work, viva_request_read_config(view), event)) {
        refuse(out, head);
        return;
    }
    viva_request_fixed_of(work, head, event, &fixed);
    tail = viva_request_emit_request(out, &fixed, viva_request_tail_bytes(work));
    if (tail == NULL) return;
    viva_request_tail_of(work, tail);
    ev_commit(out);
}
