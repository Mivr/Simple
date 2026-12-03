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

static bool awaited(const d1_parse_walk *walk, const outcall_answered *event) {
    const d1_parse_book *book = &walk->book;
    return book->go_seq != 0 && book->go_seq == event->go_seq && book->answered == 0 && walk->walking == 0;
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
    d1_parse_job job;
    memset(&job, 0, sizeof job);
    job.go_seq = event->go_seq;
    job.call = book->call;
    job.retry_after_s = event->retry_after_s;
    job.operation = book->operation;
    job.http_status = event->status;
    job.exchanged = event->exchanged;
    job.inline_body = event->in_blob == 0;
    job.arg = book->arg;
    job.hash = event->blob_hash;
    return job;
}

static d1_parse_job resume_job(const d1_parse_walk *walk) {
    d1_parse_job job;
    memset(&job, 0, sizeof job);
    job.go_seq = walk->next.go_seq;
    job.call = walk->next.call;
    job.retry_after_s = walk->book.retry_after_s;
    job.first_row = walk->next.rows;
    job.resume_offset = walk->next.offset;
    job.operation = walk->next.operation;
    job.http_status = D1_PARSE_HTTP_OK;
    job.exchanged = 1;
    job.arg = walk->next.arg;
    job.hash = walk->next.hash;
    return job;
}

void d1_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    const d1_parse_brands *brands = d1_parse_read_brands(view);
    d1_parse_walker *walker = walker_of(out);
    d1_parse_job job;
    (void)head;
    if (walk == NULL || brands == NULL || walker == NULL || !awaited(walk, event)) return;
    job = answer_job(&walk->book, event);
    if (event->outcome != D1_PARSE_DRIVER_ANSWERED) {
        d1_parse_give_up(&job, driver_outcome(event->outcome), out);
        return;
    }
    job.body = answer_body(view, event);
    d1_parse_run(&job, brands, walker, out);
}

void d1_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const d1_parse_walk *walk = d1_parse_read_walk(view);
    const d1_parse_brands *brands = d1_parse_read_brands(view);
    d1_parse_walker *walker = walker_of(out);
    d1_parse_job job;
    (void)head;
    (void)event;
    if (walk == NULL || brands == NULL || walker == NULL || walk->walking == 0) return;
    job = resume_job(walk);
    job.body = blob_body(view, walk->next.hash);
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
