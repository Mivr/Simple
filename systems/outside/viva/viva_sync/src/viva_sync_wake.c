#include <stddef.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/src/viva_sync_part.h"

const clockwake_probe viva_sync_clock_probe = {
    .selector = "viva.sync", .wake_offset = offsetof(viva_sync_sync, wake_s), .need = viva_sync_need_view};

clockwake_need viva_sync_need_view(const ev_view *view, int64_t time_us) {
    return viva_sync_need(viva_sync_read_sync(view), viva_sync_read_money(view), viva_sync_read_venue(view), time_us);
}

static viva_sync_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    viva_sync_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

viva_sync_after *viva_sync_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    viva_sync_after *after = scratch_of(out);
    const viva_sync_sync *sync = viva_sync_read_sync(view);
    if (after == NULL) return NULL;
    after->begun = false;
    if (sync == NULL) return NULL;
    memcpy(&after->sync, sync, sizeof after->sync);
    after->head = *head;
    after->begun = true;
    return after;
}

viva_sync_after *viva_sync_after_of(ev_out *out) {
    viva_sync_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

void viva_sync_after_raise(ev_out *out, const notify_raise *event, ev_bytes tail) {
    viva_sync_after *after = viva_sync_after_of(out);
    if (after != NULL) viva_sync_sync_on_raise(&after->sync, &after->head, event, tail);
}

void viva_sync_after_started(ev_out *out, const viva_started *event) {
    viva_sync_after *after = viva_sync_after_of(out);
    if (after != NULL) viva_sync_sync_on_started(&after->sync, &after->head, event);
}

void viva_sync_after_ended(ev_out *out, const viva_ended *event) {
    viva_sync_after *after = viva_sync_after_of(out);
    if (after != NULL) viva_sync_sync_on_ended(&after->sync, &after->head, event);
}

void viva_sync_after_refused(ev_out *out, const viva_raise_refused *event) {
    viva_sync_after *after = viva_sync_after_of(out);
    if (after != NULL) viva_sync_sync_on_raise_refused(&after->sync, &after->head, event);
}

static clockwake_need need_after(const ev_view *view, const ev_head *head, ev_out *out) {
    const viva_sync_after *after = viva_sync_after_of(out);
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (after == NULL) return none;
    return viva_sync_need(&after->sync, viva_sync_read_money(view), viva_sync_read_venue(view), head->time_us);
}

void viva_sync_post_step(const ev_view *view, const ev_head *head, ev_out *out) {
    const viva_sync_sync *before = viva_sync_read_sync(view);
    if (before == NULL || viva_sync_after_of(out) == NULL) return;
    (void)clockwake_after_step(out, VIVA_CLOCK_WAKE, need_after(view, head, out), before->wake_s);
}

void viva_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after != NULL) viva_sync_sync_on_clock_tick(&after->sync, head, event);
    viva_sync_tick_decide(view, head, event, out);
    if (after != NULL) (void)clockwake_after_tick(out, VIVA_CLOCK_WAKE, need_after(view, head, out), event);
}

void viva_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after != NULL) viva_sync_sync_on_outcall_done(&after->sync, head, event);
    viva_sync_done_decide(view, head, event, out);
    viva_sync_post_step(view, head, out);
}

void viva_sync_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    (void)viva_sync_begin(view, head, out);
    viva_sync_refused_decide(view, head, event, out);
    viva_sync_post_step(view, head, out);
}

void viva_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after == NULL) return;
    viva_sync_sync_on_rt_started(&after->sync, head, event);
    (void)clockwake_after_start(out, VIVA_CLOCK_WAKE, need_after(view, head, out));
}

void viva_sync_on_pull_again(const ev_view *view, const ev_head *head, const viva_pull_again *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after == NULL) return;
    viva_sync_sync_on_pull_again(&after->sync, head, event);
    viva_sync_post_step(view, head, out);
}

static void post_lifted(const ev_view *view, ev_out *out) {
    const viva_sync_sync *sync = viva_sync_read_sync(view);
    clockwake_need one = {.seconds = 1, .data_time = false};
    if (sync != NULL) (void)clockwake_after_step(out, VIVA_CLOCK_WAKE, one, sync->wake_s);
}

void viva_sync_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after == NULL) return;
    viva_sync_sync_on_opened(&after->sync, head, event, (ev_bytes){0});
    viva_sync_post_step(view, head, out);
}

void viva_sync_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    viva_sync_after *after = viva_sync_begin(view, head, out);
    if (after == NULL) return;
    viva_sync_sync_on_rejected(&after->sync, head, event);
    viva_sync_post_step(view, head, out);
}

void viva_sync_on_run_wanted(const ev_view *view, const ev_head *head, const sync_run_wanted *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void viva_sync_on_cardpay_sale_set(const ev_view *view, const ev_head *head, const bank_cardpay_sale *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void viva_sync_on_cardpay_taken_up_to(const ev_view *view, const ev_head *head, const bank_cardpay_mark *event,
                                      ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void viva_sync_on_calendar_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event,
                                     ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void viva_sync_on_calendar_event_removed(const ev_view *view, const ev_head *head, const calendar_drop_event *event,
                                         ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}
