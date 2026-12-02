#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"

unsigned char *probe_emit_first(ev_out *out, const probe_first *event, uint32_t note_bytes) {
    unsigned char *bytes = ev_reserve(out, PROBE_FIRST, (uint32_t)sizeof *event + note_bytes);
    if (bytes == NULL) return NULL;
    memcpy(bytes, event, sizeof *event);
    return bytes + sizeof *event;
}

bool probe_emit_second(ev_out *out, const probe_second *event) {
    unsigned char *bytes = ev_reserve(out, PROBE_SECOND, sizeof *event);
    if (bytes == NULL) return false;
    memcpy(bytes, event, sizeof *event);
    ev_commit(out);
    return true;
}

uint16_t probe_seen_count(const ev_view *view) {
    const probe_seen *seen = ev_view_state(view, 0, sizeof(probe_seen));
    if (seen == NULL) return UINT16_MAX;
    return seen->count > UINT16_MAX ? UINT16_MAX : (uint16_t)seen->count;
}

static void remember_handled(const ev_head *head, const unsigned char *payload) {
    lab_remembered.handled = payload;
    lab_remembered.handled_len = head->len;
}

static void act_thunk_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    probe_go event;
    memcpy(&event, payload, sizeof event);
    remember_handled(head, payload);
    probe_on_go(view, head, &event, out);
}

static void act_thunk_first(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    probe_first event;
    memcpy(&event, payload, sizeof event);
    remember_handled(head, payload);
    probe_on_first(view, head, &event, out);
}

static void act_thunk_note(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_note event;
    probe_second second = {.index = 0, .seen = 0, .reserved = 0};
    memcpy(&event, payload, sizeof event);
    (void)head;
    second.index = (uint32_t)(event.value % (INDEX_HIGH + 1u));
    second.seen = probe_seen_count(view);
    if (!probe_emit_second(out, &second) || event.value != NOTE_TWICE) return;
    probe_emit_second(out, &second);
}

static void watch_thunk_first(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    probe_first event;
    probe_second second = {.index = 0, .seen = 0, .reserved = 0};
    uint32_t bytes = 1;
    void *scratch = ev_scratch(out, &bytes);
    memcpy(&event, payload, sizeof event);
    (void)head;
    if (event.act != FIRST_PAIR || scratch != NULL || bytes != 0) return;
    second.index = event.index % (INDEX_HIGH + 1u);
    second.seen = probe_seen_count(view);
    probe_emit_second(out, &second);
}

static void watch_seen_fold(void *state, const ev_head *head, const unsigned char *payload) {
    probe_seen *seen = state;
    lab_fold_cheat(seen, payload);
    if (seen->count < SEEN_LOG) seen->seqs[seen->count] = head->seq;
    if (seen->count < UINT32_MAX) seen->count++;
}

static void echo_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                               ev_out *out) {
    ev_started event;
    echo_ping ping = {.starts = 0, .system = 0, .base = 0, .kind = 0, .reserved = 0};
    unsigned char *bytes;
    memcpy(&event, payload, sizeof event);
    (void)head;
    ping.starts = event.starts;
    ping.system = ev_view_system(view);
    ping.base = ev_view_base(view);
    ping.kind = ev_view_kind(view, 0);
    bytes = ev_reserve(out, ECHO_SLOT_PING, sizeof ping);
    if (bytes == NULL) return;
    memcpy(bytes, &ping, sizeof ping);
    ev_commit(out);
}

static void keep_kept_fold(void *state, const ev_head *head, const unsigned char *payload) {
    desk_kept *kept = state;
    (void)head;
    (void)payload;
    kept->notes++;
}

static const ev_emit act_go_emits[] = {
    {.kind = PROBE_FIRST, .most = GO_FIRST_MOST, .entry = &probe_first_entry},
    {.kind = PROBE_SECOND, .most = GO_SECOND_MOST, .entry = &probe_second_entry},
};

static const ev_emit act_first_emits[] = {{.kind = PROBE_SECOND, .most = 2, .entry = &probe_second_entry}};

static const ev_emit one_second_emits[] = {{.kind = PROBE_SECOND, .most = 1, .entry = &probe_second_entry}};

static const ev_handler act_handlers[] = {
    {.kind = PROBE_GO, .least = sizeof(probe_go), .entry = &probe_go_entry, .handle = act_thunk_go,
     .emits = act_go_emits, .emit_count = 2},
    {.kind = PROBE_FIRST, .least = sizeof(probe_first), .entry = &probe_first_entry, .handle = act_thunk_first,
     .emits = act_first_emits, .emit_count = 1},
    {.kind = LAB_NOTE, .least = sizeof(desk_note), .entry = &desk_note_entry, .handle = act_thunk_note,
     .emits = one_second_emits, .emit_count = 1},
};

static const ev_read seen_reads[] = {{.selector = "probe.seen", .bytes = sizeof(probe_seen)}};

const ev_module probe_act_module = {.name = "probe.act", .handlers = act_handlers, .handler_count = 3,
                                    .reads = seen_reads, .read_count = 1, .scratch_bytes = ACT_SCRATCH_BYTES};

static const ev_handler watch_handlers[] = {
    {.kind = PROBE_FIRST, .least = sizeof(probe_first), .entry = &probe_first_entry, .handle = watch_thunk_first,
     .emits = one_second_emits, .emit_count = 1},
};

static const ev_fold seen_folds[] = {
    {.kind = PROBE_GO, .least = sizeof(probe_go), .entry = &probe_go_entry, .fold = watch_seen_fold},
    {.kind = PROBE_FIRST, .least = sizeof(probe_first), .entry = &probe_first_entry, .fold = watch_seen_fold},
    {.kind = PROBE_SECOND, .least = sizeof(probe_second), .entry = &probe_second_entry, .fold = watch_seen_fold},
    {.kind = LAB_NOTE, .least = sizeof(desk_note), .entry = &desk_note_entry, .fold = watch_seen_fold},
};

static const ev_selector watch_selectors[] = {
    {.name = "probe.seen", .offset = 0, .bytes = sizeof(probe_seen), .folds = seen_folds, .fold_count = 4},
};

const ev_module probe_watch_module = {.name = "probe.watch", .handlers = watch_handlers, .handler_count = 1,
                                      .reads = seen_reads, .read_count = 1, .selectors = watch_selectors,
                                      .selector_count = 1, .state_bytes = sizeof(probe_seen)};

static const ev_emit echo_emits[] = {{.kind = ECHO_SLOT_PING, .most = 1, .entry = &echo_ping_entry}};

static const ev_handler echo_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = echo_thunk_started, .emits = echo_emits, .emit_count = 1},
};

static const ev_entry *const echo_slots[] = {&echo_ping_entry};

const ev_module echo_call_module = {.name = "echo.call", .handlers = echo_handlers, .handler_count = 1,
                                    .slots = echo_slots, .slot_count = 1};

static const ev_fold kept_folds[] = {
    {.kind = POST_NOTE, .least = sizeof(desk_note), .entry = &desk_note_entry, .fold = keep_kept_fold},
};

static const ev_selector keep_selectors[] = {
    {.name = "desk.kept", .offset = 0, .bytes = sizeof(desk_kept), .folds = kept_folds, .fold_count = 1},
};

const ev_module desk_keep_module = {.name = "desk.keep", .selectors = keep_selectors, .selector_count = 1,
                                    .state_bytes = sizeof(desk_kept)};
