#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

static const uint8_t driver_outcomes[] = {
    [D1_PARSE_DRIVER_ANSWERED] = OUTCALL_OUTCOME_OK,          [D1_PARSE_DRIVER_UNREACHABLE] = OUTCALL_OUTCOME_UNREACHABLE,
    [D1_PARSE_DRIVER_TLS] = OUTCALL_OUTCOME_UNREACHABLE,      [D1_PARSE_DRIVER_TIMEOUT] = OUTCALL_OUTCOME_TIMEOUT,
    [D1_PARSE_DRIVER_TOO_LARGE] = OUTCALL_OUTCOME_TOO_LARGE,  [D1_PARSE_DRIVER_BAD_ANSWER] = OUTCALL_OUTCOME_BAD_ANSWER,
    [D1_PARSE_DRIVER_NO_SECRET] = OUTCALL_OUTCOME_NOT_CONFIGURED, [D1_PARSE_DRIVER_BUSY] = OUTCALL_OUTCOME_LIMITED,
    [D1_PARSE_DRIVER_NO_ROOM] = OUTCALL_OUTCOME_TOO_LARGE,    [D1_PARSE_DRIVER_AGAIN] = OUTCALL_OUTCOME_UNKNOWN};

static uint8_t driver_outcome(uint8_t outcome) {
    return outcome <= D1_PARSE_DRIVER_AGAIN ? driver_outcomes[outcome] : (uint8_t)OUTCALL_OUTCOME_UNKNOWN;
}

static d1_parse_walker *walker_of(ev_out *out) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(d1_parse_walker)) return NULL;
    return (d1_parse_walker *)(void *)scratch;
}

static core_str_t blob_body(const ev_view *view, const uint8_t *hash) {
    uint32_t bytes = 0;
    const unsigned char *body = ev_view_blob(view, hash, &bytes);
    return body == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)body, bytes};
}

static core_str_t answer_body(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *body;
    if (event->in_blob != 0) return blob_body(view, event->blob_hash);
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    body = ev_view_tail(view, &bytes);
    if (body == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)body, event->body_bytes};
}

static d1_parse_job answer_job(const d1_parse_book *book, const outcall_answered *event) {
    return (d1_parse_job){.go_seq = event->go_seq, .call = book->call, .retry_after_s = event->retry_after_s,
                          .operation = book->operation, .http_status = event->status, .exchanged = event->exchanged,
                          .inline_body = event->in_blob == 0, .arg = book->arg, .hash = event->blob_hash};
}

static d1_parse_job resume_job(const d1_parse_walk *walk, const d1_parse_book *call) {
    return (d1_parse_job){.go_seq = walk->next.go_seq, .call = walk->next.call, .retry_after_s = call->retry_after_s,
                          .first_row = walk->next.rows, .resume_offset = walk->next.offset, .operation = walk->next.operation,
                          .http_status = D1_PARSE_HTTP_OK, .exchanged = 1, .arg = walk->next.arg, .hash = walk->next.hash};
}

void d1_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    const d1_parse_brands *brands = d1_parse_read_brands(view);
    d1_parse_walker *walker = walker_of(out);
    d1_parse_job job;
    (void)head;
    if (walk == NULL || brands == NULL || walker == NULL || !d1_parse_claims(walk, event->go_seq)) return;
    job = answer_job(d1_parse_call_of(walk, event->go_seq), event);
    if (event->outcome != D1_PARSE_DRIVER_ANSWERED) {
        d1_parse_give_up(&job, driver_outcome(event->outcome), out);
        return;
    }
    job.body = answer_body(view, event);
    d1_parse_run(&job, brands, walker, out);
}

void d1_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    d1_parse_slice slice;
    (void)head;
    (void)event;
    if (walk == NULL || walk->walking == 0) return;
    slice = (d1_parse_slice){.go_seq = walk->next.go_seq, .offset = walk->next.offset, .rows = walk->next.rows,
                             .phase = walk->next.phase};
    memcpy(slice.hash, walk->next.hash, sizeof slice.hash);
    (void)d1_parse_emit_parse_slice(out, &slice);
}

void d1_parse_on_parse_slice(const ev_view *view, const ev_head *head, const d1_parse_slice *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    const d1_parse_brands *brands = d1_parse_read_brands(view);
    d1_parse_walker *walker = walker_of(out);
    const d1_parse_book *call;
    d1_parse_job job;
    (void)head;
    if (walk == NULL || brands == NULL || walker == NULL || !d1_parse_slice_open(walk, event)) return;
    call = d1_parse_call_of(walk, event->go_seq);
    if (call == NULL) return;
    job = resume_job(walk, call);
    job.body = blob_body(view, event->hash);
    d1_parse_run(&job, brands, walker, out);
}

static const d1_parse_range *refused_range(const d1_parse_walk *walk, uint64_t seq) {
    const d1_parse_range *ranges[] = {&walk->current, &walk->ended};
    for (size_t index = 0; index < sizeof ranges / sizeof ranges[0]; index++) {
        const d1_parse_range *range = ranges[index];
        if (range->held != 0 && range->answered == 0 && seq >= range->first_seq && seq <= range->last_seq) return range;
    }
    return NULL;
}

void d1_parse_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    const d1_parse_range *range;
    d1_pull_again again;
    (void)head;
    if (walk == NULL || event->origin_seq == 0 || event->origin_system != ev_view_system(view)) return;
    range = refused_range(walk, event->origin_seq);
    if (range == NULL || range->operation < D1_OP_RESV_CHANGED || range->operation > D1_OP_SERIES) return;
    memset(&again, 0, sizeof again);
    again.operation = range->operation;
    memcpy(again.arg, range->arg, sizeof again.arg);
    (void)d1_parse_emit_pull_again(out, &again);
}
