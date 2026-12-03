#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

enum { RETRY_AFTER_MOST = 3600 };

static void end_range(d1_parse_walk *state) {
    if (state->current.held != 0) state->ended = state->current;
    memset(&state->current, 0, sizeof state->current);
}

static void close_call(d1_parse_walk *state) {
    state->book.answered = 1;
    state->walking = 0;
    memset(&state->next, 0, sizeof state->next);
    end_range(state);
}

static void note_put(d1_parse_walk *state, const ev_head *head) {
    d1_parse_range *range = &state->current;
    if (state->book.go_seq == 0) return;
    if (range->held == 0) {
        range->held = 1;
        range->first_seq = head->seq;
        range->operation = state->book.operation;
        memcpy(range->arg, state->book.arg, sizeof range->arg);
    }
    range->last_seq = head->seq;
}

void d1_parse_walk_on_go(d1_parse_walk *state, const ev_head *head, const outcall_go *event) {
    memset(&state->book, 0, sizeof state->book);
    state->book.go_seq = head->seq;
    state->book.call = event->call;
    state->book.operation = event->operation;
    memcpy(state->book.arg, event->arg, sizeof state->book.arg);
    state->walking = 0;
    memset(&state->next, 0, sizeof state->next);
    end_range(state);
}

void d1_parse_walk_on_answered(d1_parse_walk *state, const ev_head *head, const outcall_answered *event) {
    (void)head;
    if (state->book.go_seq == 0 || event->go_seq != state->book.go_seq) return;
    state->book.retry_after_s = event->retry_after_s < RETRY_AFTER_MOST ? event->retry_after_s : RETRY_AFTER_MOST;
}

void d1_parse_walk_on_done(d1_parse_walk *state, const ev_head *head, const outcall_done *event) {
    (void)head;
    if (state->book.go_seq == 0 || event->call != state->book.call) return;
    close_call(state);
}

void d1_parse_walk_on_parse_next(d1_parse_walk *state, const ev_head *head, const d1_parse_next *event) {
    (void)head;
    if (state->book.go_seq == 0 || event->go_seq != state->book.go_seq || state->book.answered != 0) return;
    state->next = *event;
    state->walking = 1;
}

void d1_parse_walk_on_result(d1_parse_walk *state, const ev_head *head, const outcall_result *event) {
    (void)head;
    if (state->book.go_seq == 0 || event->go_seq != state->book.go_seq) return;
    close_call(state);
}

static void mark_pulled(d1_parse_range *range, const d1_pull_again *event) {
    if (range->held == 0 || range->operation != event->operation) return;
    if (memcmp(range->arg, event->arg, sizeof range->arg) == 0) range->answered = 1;
}

void d1_parse_walk_on_pull_again(d1_parse_walk *state, const ev_head *head, const d1_pull_again *event) {
    (void)head;
    mark_pulled(&state->current, event);
    mark_pulled(&state->ended, event);
}

void d1_parse_walk_on_started(d1_parse_walk *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}

void d1_parse_walk_on_calendar_put_event(d1_parse_walk *state, const ev_head *head, const calendar_put_event *event) {
    (void)event;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_put_name(d1_parse_walk *state, const ev_head *head, const calendar_put_name *event,
                                        ev_bytes tail) {
    (void)event;
    (void)tail;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_put_slug(d1_parse_walk *state, const ev_head *head, const calendar_put_name *event,
                                        ev_bytes tail) {
    (void)event;
    (void)tail;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_put_brand(d1_parse_walk *state, const ev_head *head, const calendar_put_brand *event,
                                         ev_bytes tail) {
    (void)event;
    (void)tail;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_put_event_series(d1_parse_walk *state, const ev_head *head,
                                                const calendar_put_event_series *event) {
    (void)event;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_put_series(d1_parse_walk *state, const ev_head *head, const calendar_put_series *event,
                                          ev_bytes tail) {
    (void)event;
    (void)tail;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_drop_event_gap(d1_parse_walk *state, const ev_head *head,
                                              const calendar_drop_event_gap *event) {
    (void)event;
    note_put(state, head);
}

void d1_parse_walk_on_calendar_drop_series_gap(d1_parse_walk *state, const ev_head *head,
                                               const calendar_drop_event_gap *event) {
    (void)event;
    note_put(state, head);
}

void d1_parse_walk_on_reservations_put(d1_parse_walk *state, const ev_head *head, const reservations_core *event,
                                       ev_bytes tail) {
    (void)event;
    (void)tail;
    note_put(state, head);
}

void d1_parse_walk_on_reservations_put_cancelled(d1_parse_walk *state, const ev_head *head,
                                                 const reservations_cancelled *event) {
    (void)event;
    note_put(state, head);
}

void d1_parse_walk_on_reservations_drop(d1_parse_walk *state, const ev_head *head, const reservations_removal *event) {
    (void)event;
    note_put(state, head);
}
