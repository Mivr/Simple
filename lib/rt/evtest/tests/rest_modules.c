#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/rest.h"

rest_knobs rest_knob;

static uint64_t plus_one(uint64_t count) {
    return count < UINT64_MAX ? count + 1u : count;
}

static void emit_note(ev_out *out, uint16_t kind, uint64_t value) {
    rest_note note = {.value = value};
    unsigned char *place = ev_reserve(out, kind, sizeof note);
    if (place == NULL) return;
    memcpy(place, &note, sizeof note);
    ev_commit(out);
}

static void greet_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    (void)view;
    (void)head;
    memcpy(&started, payload, sizeof started);
    if (rest_knob.refuse_at_starts != 0 && started.starts == rest_knob.refuse_at_starts) {
        (void)ev_reserve(out, WAIT_ASK, sizeof(rest_note));
        return;
    }
    emit_note(out, REST_HELLO, started.starts);
}

static void greet_knock(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    rest_knock knock;
    (void)view;
    (void)head;
    memcpy(&knock, payload, sizeof knock);
    for (uint32_t index = 0; index < knock.count && index < REST_KNOCKS_MOST; index++) {
        emit_note(out, REST_HELLO, (uint64_t)index + 1u);
    }
}

static void fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    rest_hellos *hellos = state;
    ev_started started;
    (void)head;
    memcpy(&started, payload, sizeof started);
    hellos->starts_seen = plus_one(hellos->starts_seen);
    hellos->last_starts = started.starts;
}

static void fold_hello(void *state, const ev_head *head, const unsigned char *payload) {
    rest_hellos *hellos = state;
    rest_note note;
    (void)head;
    memcpy(&note, payload, sizeof note);
    hellos->hellos = plus_one(hellos->hellos);
    hellos->last_hello = note.value;
}

static const ev_emit hello_once[] = {{.kind = REST_HELLO, .most = 1, .entry = &rest_hello_entry}};
static const ev_emit hello_thrice[] = {{.kind = REST_HELLO, .most = REST_KNOCKS_MOST, .entry = &rest_hello_entry}};

static const ev_handler greeter_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = greet_started,
     .emits = hello_once, .emit_count = 1},
    {.kind = REST_KNOCK, .least = sizeof(rest_knock), .entry = &rest_knock_entry, .handle = greet_knock,
     .emits = hello_thrice, .emit_count = 1},
};

static const ev_fold hellos_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_started},
    {.kind = REST_HELLO, .least = sizeof(rest_note), .entry = &rest_hello_entry, .fold = fold_hello},
};

static const ev_selector greeter_selectors[] = {
    {.name = "rest.hellos", .offset = 0, .bytes = sizeof(rest_hellos), .folds = hellos_folds, .fold_count = 2},
};

const ev_module rest_greeter_module = {.name = "rest.greeter", .handlers = greeter_handlers, .handler_count = 2,
                                       .selectors = greeter_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(rest_hellos)};

static void idle_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_handler idle_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = idle_started},
};

const ev_module rest_idle_module = {.name = "rest.idle", .handlers = idle_handlers, .handler_count = 1};

static void take_sent(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    rest_note sent;
    rest_took took;
    unsigned char *place;
    memcpy(&sent, payload, sizeof sent);
    took = (rest_took){.value = sent.value, .seq = head->seq, .cause = head->cause, .time_us = head->time_us,
                       .len = head->len, .system = ev_view_system(view), .base = ev_view_base(view)};
    place = ev_reserve(out, REST_TOOK, sizeof took);
    if (place == NULL) return;
    memcpy(place, &took, sizeof took);
    ev_commit(out);
}

static void fold_took(void *state, const ev_head *head, const unsigned char *payload) {
    rest_taken *taken = state;
    (void)head;
    taken->count = plus_one(taken->count);
    memcpy(&taken->last, payload, sizeof taken->last);
}

static const ev_emit took_emits[] = {{.kind = REST_TOOK, .most = 1, .entry = &rest_took_entry}};

static const ev_handler taker_handlers[] = {
    {.kind = REST_SENT, .least = sizeof(rest_note), .entry = &dock_sent_entry, .handle = take_sent,
     .emits = took_emits, .emit_count = 1},
};

static const ev_fold taken_folds[] = {
    {.kind = REST_TOOK, .least = sizeof(rest_took), .entry = &rest_took_entry, .fold = fold_took},
};

static const ev_selector taker_selectors[] = {
    {.name = "rest.taken", .offset = 0, .bytes = sizeof(rest_taken), .folds = taken_folds, .fold_count = 1},
};

const ev_module rest_taker_module = {.name = "rest.taker", .handlers = taker_handlers, .handler_count = 1,
                                     .selectors = taker_selectors, .selector_count = 1,
                                     .state_bytes = sizeof(rest_taken)};

static void dock_push(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    rest_note note;
    (void)view;
    (void)head;
    memcpy(&note, payload, sizeof note);
    emit_note(out, DOCK_SENT, note.value);
}

static void fold_sent(void *state, const ev_head *head, const unsigned char *payload) {
    dock_book *book = state;
    rest_note note;
    (void)head;
    memcpy(&note, payload, sizeof note);
    book->count = plus_one(book->count);
    book->sum = note.value > UINT64_MAX - book->sum ? UINT64_MAX : book->sum + note.value;
}

static const ev_emit sent_emits[] = {{.kind = DOCK_SENT, .most = 1, .entry = &dock_sent_entry}};

static const ev_handler sender_handlers[] = {
    {.kind = DOCK_PUSH, .least = sizeof(rest_note), .entry = &dock_push_entry, .handle = dock_push,
     .emits = sent_emits, .emit_count = 1},
};

static const ev_fold dock_folds[] = {
    {.kind = DOCK_SENT, .least = sizeof(rest_note), .entry = &dock_sent_entry, .fold = fold_sent},
};

static const ev_selector sender_selectors[] = {
    {.name = "dock.sent", .offset = 0, .bytes = sizeof(dock_book), .folds = dock_folds, .fold_count = 1},
};

const ev_module dock_sender_module = {.name = "dock.sender", .handlers = sender_handlers, .handler_count = 1,
                                      .selectors = sender_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(dock_book)};
