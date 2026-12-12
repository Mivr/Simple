#include <stddef.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

const clockwake_probe d1_sync_clock_probe = {
    .selector = "d1.sync", .wake_offset = offsetof(d1_sync_sync, wake_s), .need = d1_sync_need_view};

clockwake_need d1_sync_need_view(const ev_view *view, int64_t time_us) {
    return d1_sync_need(d1_sync_read_sync(view), d1_sync_read_venue(view), time_us);
}

static d1_sync_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    d1_sync_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

d1_sync_after *d1_sync_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    d1_sync_after *after = scratch_of(out);
    const d1_sync_sync *sync = d1_sync_read_sync(view);
    if (after == NULL) return NULL;
    after->begun = false;
    if (sync == NULL) return NULL;
    memcpy(&after->sync, sync, sizeof after->sync);
    after->head = *head;
    after->begun = true;
    return after;
}

d1_sync_after *d1_sync_after_of(ev_out *out) {
    d1_sync_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

void d1_sync_after_started(ev_out *out, const d1_started *event) {
    d1_sync_after *after = d1_sync_after_of(out);
    if (after != NULL) d1_sync_sync_on_started(&after->sync, &after->head, event);
}

void d1_sync_after_ended(ev_out *out, const d1_ended *event) {
    d1_sync_after *after = d1_sync_after_of(out);
    if (after != NULL) d1_sync_sync_on_ended(&after->sync, &after->head, event);
}

void d1_sync_after_unsure(ev_out *out, const d1_unsure *event) {
    d1_sync_after *after = d1_sync_after_of(out);
    if (after != NULL) d1_sync_sync_on_unsure(&after->sync, &after->head, event);
}

void d1_sync_after_apply(ev_out *out, const reservations_outcome *event) {
    d1_sync_after *after = d1_sync_after_of(out);
    if (after != NULL) d1_sync_sync_on_apply(&after->sync, &after->head, event);
}

void d1_sync_after_fail(ev_out *out, const reservations_outcome *event) {
    d1_sync_after *after = d1_sync_after_of(out);
    if (after != NULL) d1_sync_sync_on_fail(&after->sync, &after->head, event);
}

static clockwake_need need_after(const ev_view *view, const ev_head *head, ev_out *out) {
    const d1_sync_after *after = d1_sync_after_of(out);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (after == NULL) return none;
    return d1_sync_need(&after->sync, d1_sync_read_venue(view), head->time_us);
}

void d1_sync_post_step(const ev_view *view, const ev_head *head, ev_out *out) {
    const d1_sync_sync *before = d1_sync_read_sync(view);
    if (before == NULL || d1_sync_after_of(out) == NULL) return;
    (void)clockwake_after_step(out, D1_CLOCK_WAKE, need_after(view, head, out), before->wake_s);
}

void d1_sync_post_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    if (d1_sync_after_of(out) != NULL) (void)clockwake_after_tick(out, D1_CLOCK_WAKE, need_after(view, head, out), event);
}

void d1_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    (void)d1_sync_begin(view, head, out);
    d1_sync_done_decide(view, head, event, out);
    d1_sync_post_step(view, head, out);
}

void d1_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    (void)d1_sync_begin(view, head, out);
    d1_sync_refused_decide(view, head, event, out);
    d1_sync_post_step(view, head, out);
}

void d1_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    d1_sync_after *after = d1_sync_begin(view, head, out);
    if (after == NULL) return;
    d1_sync_sync_on_rt_started(&after->sync, head, event);
    (void)clockwake_after_start(out, D1_CLOCK_WAKE, need_after(view, head, out));
}

void d1_sync_on_pull_again(const ev_view *view, const ev_head *head, const d1_pull_again *event, ev_out *out) {
    d1_sync_after *after = d1_sync_begin(view, head, out);
    if (after == NULL) return;
    d1_sync_sync_on_pull_again(&after->sync, head, event);
    d1_sync_post_step(view, head, out);
}
