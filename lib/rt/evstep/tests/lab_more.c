#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"

typedef struct more_call {
    const ev_view *view;
    const probe_go *event;
    ev_out *out;
} more_call;

typedef void (*more_act_fn)(const more_call *call);

static uint16_t all_zero(const unsigned char *bytes, uint32_t count) {
    if (bytes == NULL) return 2;
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return 0;
    }
    return 1;
}

static void report(ev_out *out, uint32_t index, uint16_t seen) {
    probe_second second = {.index = index, .seen = seen, .reserved = 0};
    probe_emit_second(out, &second);
}

static void emit_first(ev_out *out, uint32_t index, uint16_t act) {
    probe_first first = {.index = index, .seen = 0, .act = act, .note_bytes = 0};
    if (probe_emit_first(out, &first, 0) != NULL) ev_commit(out);
}

static void go_scratch(const more_call *call) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(call->out, &bytes);
    report(call->out, bytes, all_zero(scratch, bytes));
    if (scratch != NULL) memset(scratch, 0xEE, bytes);
    emit_first(call->out, 9, FIRST_SCRATCH);
}

static void go_tail(const more_call *call) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(call->view, &bytes);
    uint16_t seen = 0;
    if (tail == NULL) seen = 2;
    if (tail != NULL && tail == lab_remembered.handled + sizeof(probe_go)) seen = 1;
    report(call->out, bytes, seen);
}

static void go_blob(const more_call *call) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(call->view, &tail_bytes);
    const unsigned char *hash = lab_other_hash;
    uint32_t bytes = 7;
    const unsigned char *window;
    if (call->event->arg == 0 && tail != NULL && tail_bytes >= EV_BLOB_HASH_BYTES) hash = tail;
    window = ev_view_blob(call->view, hash, &bytes);
    report(call->out, bytes, window == NULL ? 0 : 1);
}

static void go_remember(const more_call *call) {
    lab_remembered.input_payload = lab_remembered.handled;
    emit_first(call->out, 5, FIRST_WRITE_INPUT);
}

static void go_pending(const more_call *call) {
    probe_first first = {.index = 7, .seen = 0, .act = FIRST_QUIET, .note_bytes = 0};
    unsigned char *tail;
    emit_first(call->out, 6, FIRST_WRITE_PENDING);
    tail = probe_emit_first(call->out, &first, 0);
    if (tail == NULL) return;
    lab_remembered.pending = tail - sizeof first;
    ev_commit(call->out);
}

static void go_script(const more_call *call) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(call->view, &bytes);
    lab_script(call->view, call->out, tail, bytes);
}

static const more_act_fn more_acts[] = {go_scratch, go_tail, go_blob, go_remember, go_pending, go_script};

_Static_assert(sizeof more_acts / sizeof more_acts[0] == GO_HANDLED_CHANGE - GO_SCRATCH, "one behaviour per act");

void lab_go_more(const ev_view *view, const probe_go *event, ev_out *out) {
    more_call call = {.view = view, .event = event, .out = out};
    uint32_t act = event->act;
    if (act >= GO_HANDLED_CHANGE) lab_go_cheat(view, event, out);
    if (act < GO_SCRATCH || act >= GO_HANDLED_CHANGE) return;
    more_acts[act - GO_SCRATCH](&call);
}

typedef struct first_call {
    const ev_view *view;
    const probe_first *event;
    ev_out *out;
} first_call;

typedef void (*first_act_fn)(const first_call *call);

static void first_quiet(const first_call *call) {
    (void)call;
}

static void first_pair(const first_call *call) {
    uint32_t base = (call->event->index % 100u) * 10u;
    report(call->out, base, probe_seen_count(call->view));
    report(call->out, base + 1u, probe_seen_count(call->view));
}

static void first_scratch(const first_call *call) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(call->out, &bytes);
    report(call->out, bytes, all_zero(scratch, bytes));
}

static void first_write_input(const first_call *call) {
    unsigned char *bytes = (unsigned char *)(uintptr_t)lab_remembered.input_payload;
    (void)call;
    if (lab_remembered.cheats && bytes != NULL) bytes[offsetof(probe_go, arg)] ^= 1;
}

static void first_write_pending(const first_call *call) {
    (void)call;
    if (lab_remembered.pending != NULL) lab_remembered.pending[0] ^= 1;
}

static void first_script(const first_call *call) {
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(call->view, &bytes);
    lab_script(call->view, call->out, tail, bytes);
}

static const first_act_fn first_acts[] = {first_quiet,       first_pair,          first_scratch,
                                          first_write_input, first_write_pending, first_script};

_Static_assert(sizeof first_acts / sizeof first_acts[0] == FIRST_KEEP, "one behaviour per first act");

void probe_on_first(const ev_view *view, const ev_head *head, const probe_first *event, ev_out *out) {
    first_call call = {.view = view, .event = event, .out = out};
    (void)head;
    if (event->act < FIRST_KEEP) first_acts[event->act](&call);
    else if (event->act < FIRST_ACT_COUNT) lab_first_cheat(view, event, out);
}
