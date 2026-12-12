#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/fetch/src/fetch_glue.h"
#include "lib/mod/signin/fetch/src/signin_fetch_rules.h"

const clockwake_probe fetch_clock_probe = {
    .selector = "signin.pace", .wake_offset = offsetof(signin_pace, wake_s), .need = fetch_need_view};

clockwake_need fetch_need_view(const ev_view *view, int64_t time_us) {
    const signin_pace *pace = fetch_read_pace(view);
    clockwake_need none = {.seconds = 0, .data_time = false};
    return pace == NULL ? none : fetch_need_at(pace, time_us);
}

static signin_fetch_after *after_room(ev_out *out) {
    uint32_t bytes = 0;
    signin_fetch_scratch *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof *room) return NULL;
    return &room->after;
}

static signin_fetch_after *begin(const ev_view *view, const ev_head *head, ev_out *out) {
    signin_fetch_after *after = after_room(out);
    const signin_pace *pace = fetch_read_pace(view);
    if (after == NULL) return NULL;
    after->begun = 0;
    after->gave_keys = 0;
    if (pace == NULL) return NULL;
    after->pace = *pace;
    after->head = *head;
    after->begun = 1;
    return after;
}

signin_fetch_after *fetch_after_of(ev_out *out) {
    signin_fetch_after *after = after_room(out);
    return after != NULL && after->begun != 0u ? after : NULL;
}

bool fetch_send_status(ev_out *out, const signin_fetch_status *event) {
    signin_fetch_after *after;
    if (!fetch_emit_fetch_status(out, event)) return false;
    after = fetch_after_of(out);
    if (after != NULL) fetch_pace_on_fetch_status(&after->pace, &after->head, event);
    return true;
}

void fetch_note_keys(ev_out *out) {
    signin_fetch_after *after = fetch_after_of(out);
    if (after != NULL) after->gave_keys = 1;
}

static void post_step(const ev_view *view, ev_out *out) {
    const signin_pace *before = fetch_read_pace(view);
    const signin_fetch_after *after = fetch_after_of(out);
    clockwake_need keys = {.seconds = 1, .data_time = false};
    clockwake_need need;
    if (before == NULL || after == NULL) return;
    need = fetch_need_at(&after->pace, after->head.time_us);
    if (after->gave_keys != 0u) need = clockwake_least(need, keys);
    (void)clockwake_after_step(out, FETCH_SLOT_WAKE, need, before->wake_s);
}

void fetch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    signin_fetch_after *after = begin(view, head, out);
    if (after != NULL) fetch_pace_on_tick(&after->pace, head, event);
    fetch_tick_decide(view, head, event, out);
    after = fetch_after_of(out);
    if (after != NULL) (void)clockwake_after_tick(out, FETCH_SLOT_WAKE, fetch_need(&after->pace), event);
}

void fetch_on_issuer(const ev_view *view, const ev_head *head, const signin_issuer *event, ev_out *out) {
    signin_fetch_after *after = begin(view, head, out);
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    ev_bytes host = {.bytes = tail, .len = tail_bytes};
    if (after != NULL) fetch_pace_on_issuer(&after->pace, head, event, host);
    fetch_issuer_decide(view, head, event, out);
    post_step(view, out);
}

void fetch_on_keys_wanted(const ev_view *view, const ev_head *head, const signin_keys_wanted *event,
                          ev_out *out) {
    (void)begin(view, head, out);
    fetch_wanted_decide(view, head, event, out);
    post_step(view, out);
}

void fetch_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    signin_fetch_after *after = begin(view, head, out);
    if (after != NULL) fetch_pace_on_go(&after->pace, head, event);
    fetch_go_decide(view, head, event, out);
    post_step(view, out);
}

void fetch_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    (void)begin(view, head, out);
    fetch_answered_decide(view, head, event, out);
    post_step(view, out);
}

void fetch_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    (void)begin(view, head, out);
    fetch_done_decide(view, head, event, out);
    post_step(view, out);
}

void fetch_on_fetch_now(const ev_view *view, const ev_head *head, const signin_fetch_now *event, ev_out *out) {
    signin_fetch_after *after = begin(view, head, out);
    if (after != NULL) fetch_pace_on_fetch_now(&after->pace, head, event);
    post_step(view, out);
}

void fetch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    signin_fetch_after *after = begin(view, head, out);
    if (after == NULL) return;
    fetch_pace_on_started(&after->pace, head, event);
    (void)clockwake_after_start(out, FETCH_SLOT_WAKE, fetch_need_at(&after->pace, head->time_us));
}
