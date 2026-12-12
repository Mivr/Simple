#include <stddef.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

const clockwake_probe viva_parse_clock_probe = {
    .selector = "viva.walk", .wake_offset = offsetof(viva_parse_walk, wake_s), .need = viva_parse_need_view};

clockwake_need viva_parse_need(const viva_parse_walk *walk, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    (void)time_us;
    if (walk != NULL && walk->walking != 0) need.seconds = 1;
    return need;
}

clockwake_need viva_parse_need_view(const ev_view *view, int64_t time_us) {
    return viva_parse_need(viva_parse_read_walk(view), time_us);
}

static viva_parse_room *room_of(ev_out *out) {
    uint32_t bytes = 0;
    viva_parse_room *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof *room) return NULL;
    return room;
}

static viva_parse_room *begin(const ev_view *view, const ev_head *head, ev_out *out) {
    viva_parse_room *room = room_of(out);
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    if (room == NULL || walk == NULL) return NULL;
    memcpy(&room->after, walk, sizeof room->after);
    room->head = *head;
    room->begun = true;
    return room;
}

static viva_parse_room *after_of(ev_out *out) {
    viva_parse_room *room = room_of(out);
    return room != NULL && room->begun ? room : NULL;
}

void viva_parse_after_slice(ev_out *out, const viva_parse_slice *event) {
    viva_parse_room *room = after_of(out);
    if (room == NULL) return;
    viva_parse_walk_on_parse_slice(&room->after, &room->head, event);
    room->sliced = true;
}

void viva_parse_after_pull_again(ev_out *out, const viva_pull_again *event) {
    viva_parse_room *room = after_of(out);
    if (room != NULL) viva_parse_walk_on_pull_again(&room->after, &room->head, event);
}

void viva_parse_after_result(ev_out *out, const outcall_result *event) {
    viva_parse_room *room = after_of(out);
    if (room != NULL) viva_parse_walk_on_result(&room->after, &room->head, event);
}

void viva_parse_after_next(ev_out *out, const viva_parse_next *event) {
    viva_parse_room *room = after_of(out);
    if (room != NULL) viva_parse_walk_on_parse_next(&room->after, &room->head, event);
}

static clockwake_need need_after(ev_out *out) {
    const viva_parse_room *room = after_of(out);
    clockwake_need none = {.seconds = 0, .data_time = false};
    return room == NULL ? none : viva_parse_need(&room->after, room->head.time_us);
}

static void post_step(const ev_view *view, ev_out *out) {
    const viva_parse_walk *walk = viva_parse_read_walk(view);
    if (walk != NULL && after_of(out) != NULL) (void)clockwake_after_step(out, VIVA_CLOCK_WAKE, need_after(out), walk->wake_s);
}

void viva_parse_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    viva_parse_room *room = begin(view, head, out);
    if (room != NULL) viva_parse_walk_on_answered(&room->after, head, event);
    viva_parse_answered_decide(view, head, event, out);
    post_step(view, out);
}

void viva_parse_on_parse_slice(const ev_view *view, const ev_head *head, const viva_parse_slice *event, ev_out *out) {
    viva_parse_room *room = begin(view, head, out);
    if (room != NULL) viva_parse_walk_on_parse_slice(&room->after, head, event);
    viva_parse_slice_decide(view, head, event, out);
    if (room != NULL) (void)clockwake_after_tick(out, VIVA_CLOCK_WAKE, need_after(out), &(clock_tick){.at_s = room->after.tick_at_s});
}

void viva_parse_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    (void)begin(view, head, out);
    viva_parse_refused_decide(view, head, event, out);
    post_step(view, out);
}

void viva_parse_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    viva_parse_room *room = begin(view, head, out);
    if (room != NULL) viva_parse_walk_on_clock_tick(&room->after, head, event);
    viva_parse_tick_decide(view, head, event, out);
    if (room != NULL && !room->sliced) (void)clockwake_after_tick(out, VIVA_CLOCK_WAKE, need_after(out), event);
}
