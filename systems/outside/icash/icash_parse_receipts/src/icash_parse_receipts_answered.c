#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum { HTTP_OK = 200 };

static const icash_parse_receipts_tills no_tills = {.door_count = 0};

static void base_of(const outcall_answered *event, outcall_result *base) {
    memset(base, 0, sizeof *base);
    base->go_seq = event->go_seq;
    base->retry_after_s = event->retry_after_s;
    base->http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0;
    base->exchanged = event->exchanged != 0 ? 1 : 0;
}

static bool body_of(const ev_view *view, const outcall_answered *event, core_str_t *body) {
    uint32_t bytes = 0;
    const unsigned char *data;
    if (event->in_blob != 0) {
        data = ev_view_blob(view, event->blob_hash, &bytes);
        if (data == NULL) return false;
    } else {
        data = ev_view_tail(view, &bytes);
        if (event->body_bytes > bytes || (data == NULL && event->body_bytes > 0)) return false;
        bytes = event->body_bytes;
    }
    if (bytes > ICASH_WALK_BYTES_MAX) return false;
    body->ptr = (const char *)data;
    body->len = bytes;
    return true;
}

static void walk_of(const outcall_answered *event, const icash_parse_receipts_go *sent, icash_parse_receipts_walk *walk) {
    memset(walk, 0, sizeof *walk);
    walk->go_seq = event->go_seq;
    walk->call = sent->call;
    walk->operation = sent->operation;
    walk->open = event->in_blob != 0 ? 1 : 0;
    memcpy(walk->hash, event->blob_hash, sizeof walk->hash);
    memcpy(walk->arg, sent->arg, sizeof walk->arg);
}

static void body_answer(const ev_view *view, const outcall_answered *event, const icash_parse_receipts_go *sent,
                        receipts_run *run) {
    icash_parse_receipts_walk walk;
    core_str_t body;
    run->ended = RECEIPTS_SLICE_MALFORMED;
    if (body_of(view, event, &body)) run->ended = icash_parse_receipts_slice(run, body);
    if (run->ended == RECEIPTS_SLICE_REFUSED) {
        icash_parse_receipts_error(&run->survey, &run->verdict);
        (void)icash_parse_receipts_emit_verdict(run->out, &run->base, &run->verdict);
        return;
    }
    walk_of(event, sent, &walk);
    (void)icash_parse_receipts_conclude(run->out, &walk, &run->base, run);
}

const icash_parse_receipts_tills *icash_parse_receipts_tills_of(const ev_view *view) {
    const icash_parse_receipts_tills *tills = icash_parse_receipts_read_tills(view);
    return tills != NULL ? tills : &no_tills;
}

static receipts_run *run_for(const ev_view *view, ev_out *out, const icash_parse_receipts_go *sent) {
    uint32_t room = 0;
    receipts_run *run = ev_scratch(out, &room);
    if (run == NULL || room < sizeof *run) return NULL;
    icash_parse_receipts_run_open(run, out, sent->operation, sent->arg);
    run->tills = icash_parse_receipts_tills_of(view);
    return run;
}

void icash_parse_receipts_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event,
                                              ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    const icash_parse_receipts_go *sent = receipts != NULL ? icash_parse_receipts_go_of(receipts, event->go_seq) : NULL;
    receipts_run *run = sent != NULL ? run_for(view, out, sent) : NULL;
    (void)head;
    if (run == NULL) return;
    base_of(event, &run->base);
    if (event->outcome != ICASH_PARSE_RECEIPTS_DRIVER_ANSWERED) {
        icash_parse_receipts_verdict_of(ICASH_ANSWER_NONE, icash_parse_receipts_driver_outcome(event->outcome),
                                        &run->verdict);
    } else if (event->status != HTTP_OK) {
        icash_parse_receipts_http(event->status, &run->verdict);
    } else {
        body_answer(view, event, sent, run);
        return;
    }
    (void)icash_parse_receipts_emit_verdict(out, &run->base, &run->verdict);
}
