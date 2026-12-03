#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum { HTTP_OK = 200 };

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

static void walk_of(const outcall_answered *event, const icash_parse_menu_go *sent, icash_parse_menu_walk *walk) {
    memset(walk, 0, sizeof *walk);
    walk->go_seq = event->go_seq;
    walk->call = sent->call;
    walk->operation = sent->operation;
    walk->open = event->in_blob != 0 ? 1 : 0;
    memcpy(walk->hash, event->blob_hash, sizeof walk->hash);
    memcpy(walk->arg, sent->arg, sizeof walk->arg);
}

static bool list_answer(const outcall_answered *event, const icash_parse_menu_go *sent, menu_run *run, core_str_t body) {
    icash_parse_menu_walk walk;
    run->ended = icash_parse_menu_slice(run, body);
    if (run->ended != MENU_SLICE_REFUSED) {
        walk_of(event, sent, &walk);
        return icash_parse_menu_conclude(run->out, &walk, &run->base, run);
    }
    icash_parse_menu_error(sent->operation, &run->survey, &run->verdict);
    return icash_parse_menu_emit_verdict(run->out, &run->base, &run->verdict, sent->call);
}

static void write_answer(const icash_parse_menu_go *sent, menu_run *run, core_str_t body) {
    if (!icash_parse_menu_survey(&run->reader, body, &run->survey)) return;
    if (run->survey.status == MENU_STATUS_ZERO) icash_parse_menu_error(sent->operation, &run->survey, &run->verdict);
    if (run->survey.status == MENU_STATUS_ONE) {
        icash_parse_menu_write(sent->operation, &run->arg, &run->survey, &run->verdict);
    }
}

static void body_answer(const ev_view *view, const outcall_answered *event, const icash_parse_menu_go *sent,
                        menu_run *run) {
    core_str_t body;
    icash_parse_menu_verdict_of(ICASH_ANSWER_MALFORMED, OUTCALL_OUTCOME_BAD_ANSWER, &run->verdict);
    if (body_of(view, event, &body)) {
        if (icash_parse_menu_is_list(sent->operation)) {
            (void)list_answer(event, sent, run, body);
            return;
        }
        write_answer(sent, run, body);
    }
    (void)icash_parse_menu_emit_verdict(run->out, &run->base, &run->verdict, sent->call);
}

static void login_answer(const ev_view *view, const outcall_answered *event, menu_verdict *verdict) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    icash_parse_menu_login(event, tail, bytes, verdict);
}

static menu_run *run_for(ev_out *out, const icash_parse_menu_go *sent) {
    uint32_t room = 0;
    menu_run *run = ev_scratch(out, &room);
    if (run == NULL || room < sizeof *run) return NULL;
    icash_parse_menu_run_open(run, out, sent->operation, sent->arg);
    return run;
}

void icash_parse_menu_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event,
                                          ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    const icash_parse_menu_go *sent = menu != NULL ? icash_parse_menu_go_of(menu, event->go_seq) : NULL;
    menu_run *run = sent != NULL ? run_for(out, sent) : NULL;
    (void)head;
    if (run == NULL) return;
    base_of(event, &run->base);
    if (event->outcome != ICASH_PARSE_MENU_DRIVER_ANSWERED) {
        icash_parse_menu_verdict_of(ICASH_ANSWER_NONE, icash_parse_menu_driver_outcome(event->outcome), &run->verdict);
    } else if (event->status != HTTP_OK) {
        icash_parse_menu_http(event->status, &run->verdict);
    } else if (sent->operation == ICASH_OP_LOGIN) {
        login_answer(view, event, &run->verdict);
    } else {
        body_answer(view, event, sent, run);
        return;
    }
    (void)icash_parse_menu_emit_verdict(out, &run->base, &run->verdict, sent->call);
}
