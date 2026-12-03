#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

static void answer(ev_out *out, const desk_answer *event) {
    (void)desk_emit_answer(out, event);
}

static bool marked(const uint64_t *bitmap, uint32_t request) {
    return ((bitmap[request / 64u] >> (request % 64u)) & 1u) != 0u;
}

static bool is_taken(const desk_book *book, uint32_t request) {
    return marked(book->forwarded, request) || marked(book->answered, request);
}

static bool is_open(const desk_book *book, uint32_t request) {
    return marked(book->forwarded, request) && !marked(book->answered, request);
}

static bool ask_is_valid(const desk_ask *event) {
    return event->counter >= 1u && event->counter <= DESK_COUNTER_MAX && event->amount >= -DESK_AMOUNT_LIMIT &&
           event->amount <= DESK_AMOUNT_LIMIT;
}

static void forward(const ev_view *view, ev_out *out, const desk_ask *event) {
    counts_add add = {.ticket = event->request, .counter = event->counter, .amount = event->amount,
                      .label_bytes = event->label_bytes};
    desk_waiting waiting = {.request = event->request};
    uint32_t label_bytes = 0;
    const unsigned char *label = ev_view_tail(view, &label_bytes);
    unsigned char *tail;
    if (label_bytes > DESK_LABEL_MAX || label_bytes != event->label_bytes) return;
    tail = desk_emit_counts_add(out, &add, label_bytes);
    if (tail == NULL) return;
    if (label_bytes > 0) memcpy(tail, label, label_bytes);
    ev_commit(out);
    (void)desk_emit_waiting(out, &waiting);
}

void desk_on_ask(const ev_view *view, const ev_head *head, const desk_ask *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.counter = event->counter, .request = event->request};
    (void)head;
    if (book == NULL || event->request > DESK_REQUEST_MAX) return;
    if (is_taken(book, event->request)) {
        reply.outcome = DESK_OUTCOME_DUPLICATE;
        answer(out, &reply);
    } else if (!ask_is_valid(event)) {
        reply.outcome = DESK_OUTCOME_REJECTED;
        answer(out, &reply);
    } else {
        forward(view, out, event);
    }
}

void desk_on_added(const ev_view *view, const ev_head *head, const counts_added *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.total = event->total, .counter = event->counter, .request = (uint32_t)event->ticket,
                         .outcome = DESK_OUTCOME_ADDED};
    (void)head;
    if (book == NULL || event->ticket > DESK_REQUEST_MAX || !is_open(book, reply.request)) return;
    answer(out, &reply);
}

void desk_on_refused(const ev_view *view, const ev_head *head, const counts_refused *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.counter = event->counter, .request = (uint32_t)event->ticket};
    (void)head;
    if (book == NULL || event->ticket > DESK_REQUEST_MAX || !is_open(book, reply.request)) return;
    if (event->reason == COUNTS_REFUSED_FULL) reply.outcome = DESK_OUTCOME_FULL;
    else if (event->reason == COUNTS_REFUSED_UNKNOWN) reply.outcome = DESK_OUTCOME_UNKNOWN;
    else reply.outcome = DESK_OUTCOME_OTHER;
    answer(out, &reply);
}

static bool sent_request(const desk_book *book, uint64_t origin_seq, uint32_t *request) {
    for (uint32_t index = 0; index <= DESK_REQUEST_MAX; index++) {
        if (book->sent[index] == origin_seq && is_open(book, index)) {
            *request = index;
            return true;
        }
    }
    return false;
}

void desk_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.total = 0, .counter = 0, .outcome = DESK_OUTCOME_OTHER};
    (void)head;
    if (book == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    if (!sent_request(book, event->origin_seq, &reply.request)) return;
    answer(out, &reply);
}
