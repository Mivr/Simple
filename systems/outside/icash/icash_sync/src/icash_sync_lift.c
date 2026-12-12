#include "systems/outside/icash/icash_sync/src/icash_sync_part.h"

static void post_lifted(const ev_view *view, ev_out *out) {
    const icash_sync_sync *sync = icash_sync_read_sync(view);
    clockwake_need one = {.seconds = 1, .data_time = false};
    if (sync != NULL) (void)clockwake_after_step(out, ICASH_CLOCK_WAKE, one, sync->wake_s);
}

void icash_sync_on_run_wanted(const ev_view *view, const ev_head *head, const sync_run_wanted *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_group_set(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_change_set(const ev_view *view, const ev_head *head, const pos_change_set *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_category_set(const ev_view *view, const ev_head *head, const pos_category_set *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_category_change_set(const ev_view *view, const ev_head *head, const pos_category_change_set *event,
                                       ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_category_applied(const ev_view *view, const ev_head *head, const pos_category_applied *event,
                                    ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}

void icash_sync_on_event_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out) {
    (void)head;
    (void)event;
    post_lifted(view, out);
}
