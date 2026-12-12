#include "systems/outside/d1/d1_sync/src/d1_sync_part.h"

static void post_lifted(const ev_view *view, ev_out *out) {
    const d1_sync_sync *sync = d1_sync_read_sync(view);
    clockwake_need one = {.seconds = 1, .data_time = false};
    if (sync != NULL) (void)clockwake_after_step(out, D1_CLOCK_WAKE, one, sync->wake_s);
}

void d1_sync_on_run_wanted(const ev_view *view, const ev_head *head, const sync_run_wanted *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void d1_sync_on_requested(const ev_view *view, const ev_head *head, const reservations_requested *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void d1_sync_on_applied(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void d1_sync_on_failed(const ev_view *view, const ev_head *head, const reservations_outcome *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void d1_sync_on_forgotten(const ev_view *view, const ev_head *head, const reservations_forgotten *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void d1_sync_on_resv_set(const ev_view *view, const ev_head *head, const reservations_core *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}
