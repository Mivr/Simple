#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

static void alerts_thunk_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_raise event;
    memcpy(&event, payload, sizeof event);
    alerts_on_raise(view, head, &event, out);
}

static void alerts_thunk_mark_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    notify_mark_done event;
    memcpy(&event, payload, sizeof event);
    alerts_on_mark_done(view, head, &event, out);
}

static void alerts_list_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    notify_opened event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    alerts_list_on_opened(state, head, &event, tail);
}

static void alerts_list_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    notify_done event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    alerts_list_on_done(state, head, &event, tail);
}

static void alerts_list_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    notify_rejected event;
    memcpy(&event, payload, sizeof event);
    alerts_list_on_rejected(state, head, &event);
}

static void alerts_list_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    notify_refused event;
    memcpy(&event, payload, sizeof event);
    alerts_list_on_refused(state, head, &event);
}

static const ev_emit alerts_raise_emits[] = {
    {.kind = NOTIFY_OPENED, .most = 1, .entry = &notify_opened_entry},
    {.kind = NOTIFY_REJECTED, .most = 1, .entry = &notify_rejected_entry},
};

static const ev_emit alerts_mark_done_emits[] = {
    {.kind = NOTIFY_DONE, .most = 1, .entry = &notify_done_entry},
    {.kind = NOTIFY_REFUSED, .most = 1, .entry = &notify_refused_entry},
    {.kind = NOTIFY_ANSWERED, .most = 1, .entry = &notify_answered_entry},
};

static const ev_handler alerts_handlers[] = {
    {.kind = NOTIFY_RAISE, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .handle = alerts_thunk_raise, .emits = alerts_raise_emits,
     .emit_count = sizeof alerts_raise_emits / sizeof alerts_raise_emits[0]},
    {.kind = NOTIFY_MARK_DONE, .least = sizeof(notify_mark_done), .entry = &notify_mark_done_entry,
     .handle = alerts_thunk_mark_done, .emits = alerts_mark_done_emits,
     .emit_count = sizeof alerts_mark_done_emits / sizeof alerts_mark_done_emits[0]},
};

static const ev_fold alerts_list_folds[] = {
    {.kind = NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .fold = alerts_list_thunk_opened},
    {.kind = NOTIFY_DONE, .least = sizeof(notify_done), .entry = &notify_done_entry,
     .fold = alerts_list_thunk_done},
    {.kind = NOTIFY_REJECTED, .least = sizeof(notify_rejected), .entry = &notify_rejected_entry,
     .fold = alerts_list_thunk_rejected},
    {.kind = NOTIFY_REFUSED, .least = sizeof(notify_refused), .entry = &notify_refused_entry,
     .fold = alerts_list_thunk_refused},
};

static const ev_selector alerts_selectors[] = {
    {.name = "notify.list", .offset = offsetof(alerts_state, list), .bytes = sizeof(alerts_list),
     .folds = alerts_list_folds, .fold_count = sizeof alerts_list_folds / sizeof alerts_list_folds[0]},
};

static const ev_read alerts_reads[] = {
    {.selector = "notify.list", .bytes = sizeof(alerts_list)},
};

const ev_module alerts_module = {
    .name = "notify.alerts",
    .handlers = alerts_handlers,
    .handler_count = sizeof alerts_handlers / sizeof alerts_handlers[0],
    .reads = alerts_reads,
    .read_count = sizeof alerts_reads / sizeof alerts_reads[0],
    .selectors = alerts_selectors,
    .selector_count = sizeof alerts_selectors / sizeof alerts_selectors[0],
    .state_bytes = sizeof(alerts_state),
};

const alerts_list *alerts_read_list(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(alerts_list));
}

unsigned char *alerts_emit_notify_opened(ev_out *out, const notify_opened *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, NOTIFY_OPENED, NOTIFY_OPENED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool alerts_emit_notify_rejected(ev_out *out, const notify_rejected *event) {
    unsigned char *payload = ev_reserve(out, NOTIFY_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool alerts_emit_notify_refused(ev_out *out, const notify_refused *event) {
    unsigned char *payload = ev_reserve(out, NOTIFY_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *alerts_emit_notify_done(ev_out *out, const notify_done *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, NOTIFY_DONE, NOTIFY_DONE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *alerts_emit_notify_answered(ev_out *out, const notify_answered *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, NOTIFY_ANSWERED, NOTIFY_ANSWERED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
