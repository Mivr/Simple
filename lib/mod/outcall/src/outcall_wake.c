#include <stddef.h>
#include <string.h>

#include "lib/mod/outcall/src/outcall_glue.h"

const clockwake_probe outcall_clock_probe = {
    .selector = "outcall.calls", .wake_offset = offsetof(outcall_calls, wake_s), .need = outcall_need_view};

clockwake_need outcall_need_view(const ev_view *view, int64_t time_us) {
    return outcall_need(outcall_read_calls(view), time_us);
}

static outcall_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    outcall_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

static outcall_after *begin(const ev_view *view, const ev_head *head, ev_out *out) {
    outcall_after *after = scratch_of(out);
    const outcall_calls *calls = outcall_read_calls(view);
    if (after == NULL) return NULL;
    after->begun = false;
    if (calls == NULL) return NULL;
    memcpy(&after->calls, calls, sizeof after->calls);
    after->head = *head;
    after->begun = true;
    return after;
}

outcall_after *outcall_after_of(ev_out *out) {
    outcall_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

static clockwake_need need_after(const ev_head *head, ev_out *out) {
    const outcall_after *after = outcall_after_of(out);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (after == NULL) return none;
    return outcall_need(&after->calls, head->time_us);
}

static void post_step(const ev_view *view, const ev_head *head, ev_out *out) {
    const outcall_calls *before = outcall_read_calls(view);
    if (before == NULL || outcall_after_of(out) == NULL) return;
    (void)clockwake_after_step(out, OUTCALL_SLOT_WAKE, need_after(head, out), before->wake_s);
}

void outcall_on_want(const ev_view *view, const ev_head *head, const outcall_want *event, ev_out *out) {
    outcall_after *after = begin(view, head, out);
    if (after != NULL) outcall_calls_on_want(&after->calls, head, event);
    outcall_want_decide(view, head, event, out);
    post_step(view, head, out);
}

void outcall_on_result(const ev_view *view, const ev_head *head, const outcall_result *event, ev_out *out) {
    outcall_after *after = begin(view, head, out);
    if (after != NULL) outcall_calls_on_result(&after->calls, head, event);
    outcall_result_decide(view, head, event, out);
    post_step(view, head, out);
}

void outcall_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    outcall_after *after = begin(view, head, out);
    if (after != NULL) outcall_calls_on_tick(&after->calls, head, event);
    outcall_tick_decide(view, head, event, out);
    if (outcall_after_of(out) != NULL) (void)clockwake_after_tick(out, OUTCALL_SLOT_WAKE, need_after(head, out), event);
}

void outcall_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    outcall_after *after = begin(view, head, out);
    if (after != NULL) outcall_calls_on_started(&after->calls, head, event);
    outcall_started_decide(view, head, event, out);
    if (outcall_after_of(out) != NULL) (void)clockwake_after_start(out, OUTCALL_SLOT_WAKE, need_after(head, out));
}

bool outcall_send_go(ev_out *out, const outcall_go *event) {
    outcall_after *after;
    if (!outcall_emit_go(out, event)) return false;
    after = outcall_after_of(out);
    if (after != NULL) outcall_calls_on_go(&after->calls, &after->head, event);
    return true;
}

bool outcall_send_done(ev_out *out, const outcall_done *event) {
    outcall_after *after;
    if (!outcall_emit_done(out, event)) return false;
    after = outcall_after_of(out);
    if (after != NULL) outcall_calls_on_done(&after->calls, &after->head, event);
    return true;
}
