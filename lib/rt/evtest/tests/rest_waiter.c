#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/rest.h"

static const wait_book *book_of(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(wait_book));
}

static void settle(ev_out *out, uint64_t ticket, uint64_t value, uint16_t outcome) {
    wait_settled settled = {.ticket = ticket, .value = value, .outcome = outcome, .reserved = 0, .spare = 0};
    unsigned char *place = ev_reserve(out, WAIT_SETTLED, sizeof settled);
    if (place == NULL) return;
    memcpy(place, &settled, sizeof settled);
    ev_commit(out);
}

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const wait_book *book = book_of(view);
    unsigned char *place;
    (void)head;
    if (book == NULL || book->open != 0) return;
    place = ev_reserve(out, WAIT_REQUEST, sizeof(rest_note));
    if (place == NULL) return;
    memcpy(place, payload, sizeof(rest_note));
    ev_commit(out);
}

static void on_answer(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const wait_book *book = book_of(view);
    wait_answer answer;
    (void)head;
    memcpy(&answer, payload, sizeof answer);
    if (book == NULL || book->open == 0 || book->ticket != answer.ticket) return;
    settle(out, answer.ticket, answer.value, WAIT_ANSWERED);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const wait_book *book = book_of(view);
    (void)payload;
    if (book == NULL || book->open == 0 || !ev_time_known(head) || head->time_us < book->due_us) return;
    settle(out, book->ticket, 0, WAIT_NO_ANSWER);
}

static void on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const wait_book *book = book_of(view);
    (void)head;
    (void)payload;
    if (book == NULL || book->open == 0) return;
    settle(out, book->ticket, 0, WAIT_UNKNOWN);
}

static int64_t due_after(int64_t time_us) {
    if (time_us == INT64_MIN) return INT64_MIN;
    if (time_us > INT64_MAX - WAIT_SPAN_US) return INT64_MAX;
    return time_us + WAIT_SPAN_US;
}

static void fold_request(void *state, const ev_head *head, const unsigned char *payload) {
    wait_book *book = state;
    rest_note request;
    memcpy(&request, payload, sizeof request);
    book->ticket = request.value;
    book->due_us = due_after(head->time_us);
    book->open = 1;
    book->outcome = 0;
}

static void fold_settled(void *state, const ev_head *head, const unsigned char *payload) {
    wait_book *book = state;
    wait_settled settled;
    (void)head;
    memcpy(&settled, payload, sizeof settled);
    if (book->open == 0 || book->ticket != settled.ticket) return;
    book->open = 0;
    book->outcome = settled.outcome;
    book->value = settled.value;
    if (book->settled < UINT64_MAX) book->settled++;
}

static const ev_emit request_emits[] = {{.kind = WAIT_REQUEST, .most = 1, .entry = &wait_request_entry}};
static const ev_emit settled_emits[] = {{.kind = WAIT_SETTLED, .most = 1, .entry = &wait_settled_entry}};

static const ev_handler waiter_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = on_started,
     .emits = settled_emits, .emit_count = 1},
    {.kind = WAIT_ASK, .least = sizeof(rest_note), .entry = &wait_ask_entry, .handle = on_ask,
     .emits = request_emits, .emit_count = 1},
    {.kind = WAIT_ANSWER, .least = sizeof(wait_answer), .entry = &wait_answer_entry, .handle = on_answer,
     .emits = settled_emits, .emit_count = 1},
    {.kind = WAIT_TICK, .least = sizeof(rest_note), .entry = &wait_tick_entry, .handle = on_tick,
     .emits = settled_emits, .emit_count = 1},
};

static const ev_fold book_folds[] = {
    {.kind = WAIT_REQUEST, .least = sizeof(rest_note), .entry = &wait_request_entry, .fold = fold_request},
    {.kind = WAIT_SETTLED, .least = sizeof(wait_settled), .entry = &wait_settled_entry, .fold = fold_settled},
};

static const ev_selector waiter_selectors[] = {
    {.name = "rest.wait", .offset = 0, .bytes = sizeof(wait_book), .folds = book_folds, .fold_count = 2},
};

static const ev_read waiter_reads[] = {{.selector = "rest.wait", .bytes = sizeof(wait_book)}};

const ev_module rest_waiter_module = {.name = "rest.waiter", .handlers = waiter_handlers, .handler_count = 4,
                                      .reads = waiter_reads, .read_count = 1, .selectors = waiter_selectors,
                                      .selector_count = 1, .state_bytes = sizeof(wait_book)};
