#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

const clockwake_probe icash_sync_clock_probe = {
    .selector = "icash.sync", .wake_offset = offsetof(icash_sync_sync, wake_s), .need = icash_sync_need_view};

clockwake_need icash_sync_need_view(const ev_view *view, int64_t time_us) {
    return icash_sync_need(icash_sync_read_sync(view), icash_sync_read_money(view), icash_sync_read_venue(view), time_us);
}

static icash_sync_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    icash_sync_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

icash_sync_after *icash_sync_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    icash_sync_after *after = scratch_of(out);
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    if (after == NULL) return NULL;
    after->begun = false;
    if (sync == NULL) return NULL;
    memcpy(&after->sync, sync, sizeof after->sync);
    after->head = *head;
    after->begun = true;
    return after;
}

icash_sync_after *icash_sync_after_of(ev_out *out) {
    icash_sync_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

void icash_sync_after_started(ev_out *out, const icash_started *event) {
    icash_sync_after *after = icash_sync_after_of(out);
    if (after != NULL) icash_sync_sync_on_started(&after->sync, &after->head, event);
}

void icash_sync_after_ended(ev_out *out, const icash_ended *event) {
    icash_sync_after *after = icash_sync_after_of(out);
    if (after != NULL) icash_sync_sync_on_ended(&after->sync, &after->head, event);
}

void icash_sync_after_queued(ev_out *out, const icash_queued *event) {
    icash_sync_after *after = icash_sync_after_of(out);
    if (after != NULL) icash_sync_sync_on_queued(&after->sync, &after->head, event);
}

void icash_sync_after_unsure(ev_out *out, const icash_unsure *event) {
    icash_sync_after *after = icash_sync_after_of(out);
    if (after != NULL) icash_sync_sync_on_unsure(&after->sync, &after->head, event);
}

static clockwake_need need_after(const ev_view *view, const ev_head *head, ev_out *out) {
    const icash_sync_after *after = icash_sync_after_of(out);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (after == NULL) return none;
    return icash_sync_need(&after->sync, icash_sync_read_money(view), icash_sync_read_venue(view), head->time_us);
}

static void post_step(const ev_view *view, const ev_head *head, ev_out *out) {
    const icash_sync_sync *before = icash_sync_read_sync(view);
    if (before == NULL || icash_sync_after_of(out) == NULL) return;
    (void)clockwake_after_step(out, ICASH_CLOCK_WAKE, need_after(view, head, out), before->wake_s);
}

void icash_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    icash_sync_after *after = icash_sync_begin(view, head, out);
    if (after != NULL) icash_sync_sync_on_clock_tick(&after->sync, head, event);
    icash_sync_tick_decide(view, head, event, out);
    if (after != NULL) (void)clockwake_after_tick(out, ICASH_CLOCK_WAKE, need_after(view, head, out), event);
}

void icash_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    (void)icash_sync_begin(view, head, out);
    icash_sync_done_decide(view, head, event, out);
    post_step(view, head, out);
}

void icash_sync_on_listed(const ev_view *view, const ev_head *head, const icash_listed *event, ev_out *out) {
    (void)icash_sync_begin(view, head, out);
    icash_sync_listed_decide(view, head, event, out);
    post_step(view, head, out);
}

void icash_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    (void)icash_sync_begin(view, head, out);
    icash_sync_refused_decide(view, head, event, out);
    post_step(view, head, out);
}

void icash_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    icash_sync_after *after = icash_sync_begin(view, head, out);
    if (after == NULL) return;
    icash_sync_sync_on_rt_started(&after->sync, head, event);
    (void)clockwake_after_start(out, ICASH_CLOCK_WAKE, need_after(view, head, out));
}

void icash_sync_on_pull_again(const ev_view *view, const ev_head *head, const icash_pull_again *event, ev_out *out) {
    icash_sync_after *after = icash_sync_begin(view, head, out);
    if (after == NULL) return;
    icash_sync_sync_on_pull_again(&after->sync, head, event);
    post_step(view, head, out);
}
