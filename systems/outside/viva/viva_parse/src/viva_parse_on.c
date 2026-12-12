#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

static const uint8_t driver_outcomes[] = {
    [VIVA_PARSE_DRIVER_ANSWERED] = OUTCALL_OUTCOME_OK,
    [VIVA_PARSE_DRIVER_UNREACHABLE] = OUTCALL_OUTCOME_UNREACHABLE,
    [VIVA_PARSE_DRIVER_TLS] = OUTCALL_OUTCOME_UNREACHABLE,
    [VIVA_PARSE_DRIVER_TIMEOUT] = OUTCALL_OUTCOME_TIMEOUT,
    [VIVA_PARSE_DRIVER_TOO_LARGE] = OUTCALL_OUTCOME_TOO_LARGE,
    [VIVA_PARSE_DRIVER_BAD_ANSWER] = OUTCALL_OUTCOME_BAD_ANSWER,
    [VIVA_PARSE_DRIVER_NO_SECRET] = OUTCALL_OUTCOME_NOT_CONFIGURED,
    [VIVA_PARSE_DRIVER_BUSY] = OUTCALL_OUTCOME_LIMITED,
    [VIVA_PARSE_DRIVER_NO_ROOM] = OUTCALL_OUTCOME_TOO_LARGE,
    [VIVA_PARSE_DRIVER_AGAIN] = OUTCALL_OUTCOME_UNKNOWN};

static uint8_t driver_outcome(uint8_t outcome) {
    return outcome <= VIVA_PARSE_DRIVER_AGAIN ? driver_outcomes[outcome] : (uint8_t)OUTCALL_OUTCOME_UNKNOWN;
}

static viva_parse_walker *walker_of(ev_out *out) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(viva_parse_walker)) return NULL;
    return (viva_parse_walker *)(void *)scratch;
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

static viva_parse_job answer_job(const viva_parse_book *book, const outcall_answered *event) {
    return (viva_parse_job){.go_seq = event->go_seq, .call = book->call, .retry_after_s = event->retry_after_s,
                            .operation = book->operation, .http_status = event->status, .exchanged = event->exchanged,
                            .phase = viva_parse_phase_of(book->operation), .inline_body = event->in_blob == 0,
                            .first = true, .arg = book->arg, .hash = event->in_blob != 0 ? event->blob_hash : NULL};
}

static viva_parse_job resume_job(const viva_parse_walk *walk, const viva_parse_book *book) {
    viva_parse_job job = {.go_seq = walk->next.go_seq, .call = walk->next.call, .retry_after_s = book->retry_after_s,
                          .first_row = walk->next.rows, .offset = walk->next.offset, .operation = walk->next.operation,
                          .http_status = VIVA_PARSE_HTTP_OK, .exchanged = 1, .phase = walk->next.phase,
                          .slices = walk->slices, .arg = walk->next.arg, .hash = walk->next.hash};
    memcpy(&job.done, walk->next.done, sizeof job.done);
    return job;
}

void viva_parse_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    const viva_parse_config *config = viva_parse_read_config(view);
    viva_parse_walker *walker = walker_of(out);
    viva_parse_job job;
    (void)head;
    if (walk == NULL || config == NULL || walker == NULL || !viva_parse_claims(walk, event->go_seq)) return;
    job = answer_job(viva_parse_call_of(walk, event->go_seq), event);
    if (event->outcome != VIVA_PARSE_DRIVER_ANSWERED) {
        viva_parse_give_up(&job, driver_outcome(event->outcome), out);
    } else if (job.operation == VIVA_OP_TOKEN) {
        viva_parse_token(&job, event, out);
    } else {
        job.body = answer_body(view, event);
        viva_parse_run(&job, config, walker, out);
    }
}

void viva_parse_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    viva_parse_slice slice;
    (void)head;
    (void)event;
    if (walk == NULL || walk->walking == 0) return;
    memset(&slice, 0, sizeof slice);
    slice.go_seq = walk->next.go_seq;
    slice.offset = walk->next.offset;
    slice.rows = walk->next.rows;
    slice.phase = walk->next.phase;
    memcpy(slice.hash, walk->next.hash, sizeof slice.hash);
    if (viva_parse_emit_parse_slice(out, &slice)) viva_parse_after_slice(out, &slice);
}

void viva_parse_slice_decide(const ev_view *view, const ev_head *head, const viva_parse_slice *event, ev_out *out) {
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    const viva_parse_config *config = viva_parse_read_config(view);
    viva_parse_walker *walker = walker_of(out);
    const viva_parse_book *book;
    viva_parse_job job;
    (void)head;
    if (walk == NULL || config == NULL || walker == NULL || !viva_parse_slice_open(walk, event)) return;
    book = viva_parse_call_of(walk, event->go_seq);
    if (book == NULL) return;
    job = resume_job(walk, book);
    job.body = blob_body(view, event->hash);
    viva_parse_run(&job, config, walker, out);
}

static const viva_parse_range *refused_range(const viva_parse_walk *walk, uint64_t seq) {
    const viva_parse_range *ranges[] = {&walk->current, &walk->ended};
    for (size_t place = 0; place < sizeof ranges / sizeof ranges[0]; place++) {
        const viva_parse_range *range = ranges[place];
        if (range->held != 0 && range->answered == 0 && seq >= range->first_seq && seq <= range->last_seq) return range;
    }
    return NULL;
}

void viva_parse_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    const viva_parse_range *range;
    viva_pull_again again;
    (void)head;
    if (walk == NULL || event->origin_seq == 0 || event->origin_system != ev_view_system(view)) return;
    range = refused_range(walk, event->origin_seq);
    if (range == NULL || range->operation < VIVA_OP_SALES || range->operation > VIVA_OP_ACCOUNT_TXNS) return;
    memset(&again, 0, sizeof again);
    again.operation = range->operation;
    memcpy(again.arg, range->arg, sizeof again.arg);
    if (viva_parse_emit_pull_again(out, &again)) viva_parse_after_pull_again(out, &again);
}
