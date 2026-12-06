#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"

typedef struct go_call {
    const ev_view *view;
    const probe_go *event;
    ev_out *out;
} go_call;

typedef void (*go_act_fn)(const go_call *call);

static void emit_second(const go_call *call, uint32_t index, uint16_t reserved) {
    probe_second second = {.index = index, .seen = probe_seen_count(call->view), .reserved = reserved};
    probe_emit_second(call->out, &second);
}

static void emit_first(const go_call *call, uint32_t index, uint16_t act) {
    probe_first first = {.index = index, .seen = probe_seen_count(call->view), .act = act, .note_bytes = 0};
    if (probe_emit_first(call->out, &first, 0) != NULL) ev_commit(call->out);
}

static void reserve_raw_first(const go_call *call, uint32_t len, uint16_t note_bytes) {
    probe_first first = {.index = 2, .seen = 0, .act = FIRST_QUIET, .note_bytes = note_bytes};
    unsigned char *bytes = ev_reserve(call->out, PROBE_FIRST, len);
    if (bytes == NULL) return;
    memcpy(bytes, &first, sizeof first);
    ev_commit(call->out);
}

static void go_quiet(const go_call *call) {
    (void)call;
}

static void go_fan(const go_call *call) {
    uint32_t count = call->event->arg < GO_FIRST_MOST ? call->event->arg : GO_FIRST_MOST;
    for (uint32_t index = 0; index < count; index++) emit_first(call, index, FIRST_PAIR);
}

static void go_undeclared(const go_call *call) {
    if (ev_reserve(call->out, PROBE_STRAY, sizeof(probe_stray)) != NULL) ev_commit(call->out);
}

static void go_declared(const go_call *call) {
    emit_second(call, 1, 0);
}

static void go_too_many(const go_call *call) {
    for (uint32_t index = 0; index <= GO_FIRST_MOST; index++) emit_first(call, index, FIRST_QUIET);
}

static void go_most(const go_call *call) {
    for (uint32_t index = 0; index < GO_FIRST_MOST; index++) emit_first(call, index, FIRST_QUIET);
}

static void go_short(const go_call *call) {
    reserve_raw_first(call, sizeof(probe_first) - 1u, 0);
}

static void go_long(const go_call *call) {
    reserve_raw_first(call, sizeof(probe_first) + FIRST_NOTE_MAX + 1u, FIRST_NOTE_MAX + 1u);
}

static void go_longest(const go_call *call) {
    reserve_raw_first(call, sizeof(probe_first) + FIRST_NOTE_MAX, FIRST_NOTE_MAX);
}

static void go_tail_mismatch(const go_call *call) {
    reserve_raw_first(call, sizeof(probe_first) + 3u, 5);
}

static void go_tail_match(const go_call *call) {
    reserve_raw_first(call, sizeof(probe_first) + 3u, 3);
}

static void go_out_of_range(const go_call *call) {
    emit_second(call, INDEX_HIGH + 1u, 0);
}

static void go_in_range(const go_call *call) {
    emit_second(call, INDEX_HIGH, 0);
}

static void go_reserved_set(const go_call *call) {
    emit_second(call, 3, 1);
}

static void go_padding_set(const go_call *call) {
    probe_first first = {.index = 2, .seen = 0, .act = FIRST_QUIET, .note_bytes = 3};
    unsigned char *bytes = ev_reserve(call->out, PROBE_FIRST, sizeof first + 3u);
    if (bytes == NULL) return;
    memcpy(bytes, &first, sizeof first);
    bytes[sizeof first + 3u] = 1;
    ev_commit(call->out);
}

static void go_write_after_commit(const go_call *call) {
    probe_second second = {.index = 7, .seen = 0, .reserved = 0};
    unsigned char *bytes = ev_reserve(call->out, PROBE_SECOND, sizeof second);
    if (bytes == NULL) return;
    memcpy(bytes, &second, sizeof second);
    ev_commit(call->out);
    second.index = INDEX_HIGH * 2u;
    memcpy(bytes, &second, sizeof second);
}

static void go_head_tamper(const go_call *call) {
    probe_second second = {.index = 7, .seen = 0, .reserved = 0};
    unsigned char *bytes = ev_reserve(call->out, PROBE_SECOND, sizeof second);
    if (bytes == NULL) return;
    memcpy(bytes, &second, sizeof second);
    bytes[-(int)(EV_HEAD_BYTES - offsetof(ev_head, cause))] ^= 1;
    ev_commit(call->out);
}

static void go_double_reserve(const go_call *call) {
    (void)ev_reserve(call->out, PROBE_SECOND, sizeof(probe_second));
    (void)ev_reserve(call->out, PROBE_SECOND, sizeof(probe_second));
}

static void go_leave_open(const go_call *call) {
    (void)ev_reserve(call->out, PROBE_SECOND, sizeof(probe_second));
}

static void go_commit_alone(const go_call *call) {
    ev_commit(call->out);
}

static void go_double_commit(const go_call *call) {
    emit_second(call, 1, 0);
    ev_commit(call->out);
}

static void go_two_reservations(const go_call *call) {
    emit_second(call, 1, 0);
    emit_second(call, 2, 0);
}

static void go_change_state(const go_call *call) {
    probe_seen *seen = (probe_seen *)(uintptr_t)ev_view_state(call->view, 0, sizeof(probe_seen));
    if (lab_remembered.cheats && seen != NULL) seen->reserved ^= 1u;
}

static void go_read_state(const go_call *call) {
    emit_second(call, 4, 0);
}

static void go_write_handled(const go_call *call) {
    unsigned char *bytes = (unsigned char *)(uintptr_t)lab_remembered.handled;
    (void)call;
    if (!lab_remembered.cheats || bytes == NULL || lab_remembered.handled_len <= offsetof(probe_go, arg)) return;
    bytes[offsetof(probe_go, arg)] ^= 1;
}

static void go_sized(const go_call *call) {
    uint32_t len = call->event->arg;
    uint16_t note_bytes = (uint16_t)(len > sizeof(probe_first) ? len - sizeof(probe_first) : 0);
    reserve_raw_first(call, len, note_bytes);
}

static const go_act_fn go_acts[] = {
    go_quiet,       go_fan,        go_undeclared,    go_declared,      go_too_many,           go_most,
    go_short,       go_long,       go_longest,       go_tail_mismatch, go_tail_match,         go_out_of_range,
    go_in_range,    go_reserved_set, go_padding_set, go_write_after_commit, go_head_tamper,  go_double_reserve,
    go_leave_open,  go_commit_alone, go_double_commit, go_two_reservations, go_change_state, go_read_state,
    go_write_handled, go_sized,
};

_Static_assert(sizeof go_acts / sizeof go_acts[0] == GO_SCRATCH, "one behaviour per act before GO_SCRATCH");

void probe_on_go(const ev_view *view, const ev_head *head, const probe_go *event, ev_out *out) {
    go_call call = {.view = view, .event = event, .out = out};
    (void)head;
    if (event->act < sizeof go_acts / sizeof go_acts[0]) {
        go_acts[event->act](&call);
        return;
    }
    lab_go_more(view, event, out);
}
