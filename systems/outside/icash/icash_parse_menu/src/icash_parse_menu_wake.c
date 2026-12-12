#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

const clockwake_probe icash_parse_menu_clock_probe = {
    .selector = "icash.menu", .wake_offset = offsetof(icash_parse_menu_menu, wake_s), .need = icash_parse_menu_need_view};

clockwake_need icash_parse_menu_need(const icash_parse_menu_menu *menu, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    (void)time_us;
    if (menu != NULL && menu->walk.open != 0 && icash_parse_menu_walk_in_ranges(&menu->walk)) need.seconds = 1;
    return need;
}

clockwake_need icash_parse_menu_need_view(const ev_view *view, int64_t time_us) {
    return icash_parse_menu_need(icash_parse_menu_read_menu(view), time_us);
}

static menu_room *room_of(ev_out *out) {
    uint32_t bytes = 0;
    menu_room *room = ev_scratch(out, &bytes);
    return room != NULL && bytes >= sizeof *room ? room : NULL;
}

static menu_room *begin(const ev_view *view, const ev_head *head, ev_out *out) {
    menu_room *room = room_of(out);
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    if (room == NULL || menu == NULL) return NULL;
    memcpy(&room->after, menu, sizeof room->after);
    room->head = *head;
    return room;
}

bool icash_parse_menu_put_result(ev_out *out, const outcall_result *event) {
    menu_room *room = room_of(out);
    if (!icash_parse_menu_emit_result(out, event)) return false;
    if (room != NULL) icash_parse_menu_menu_on_result(&room->after, &room->head, event);
    return true;
}

bool icash_parse_menu_put_next(ev_out *out, const icash_parse_next *event) {
    menu_room *room = room_of(out);
    if (!icash_parse_menu_emit_parse_next(out, event)) return false;
    if (room != NULL) icash_parse_menu_menu_on_parse_next(&room->after, &room->head, event);
    return true;
}

static void post(ev_out *out, const icash_parse_menu_menu *after, int64_t time_us, const clock_tick *tick) {
    clockwake_need need = icash_parse_menu_need(after, time_us);
    if (tick != NULL) (void)clockwake_after_tick(out, ICASH_CLOCK_WAKE, need, tick);
    else (void)clockwake_after_step(out, ICASH_CLOCK_WAKE, need, after->wake_s);
}

void icash_parse_menu_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event,
                                          ev_out *out) {
    menu_room *room = begin(view, head, out);
    icash_parse_menu_answered_decide(view, head, event, out);
    if (room != NULL) post(out, &room->after, head->time_us, NULL);
}

void icash_parse_menu_on_parse_slice(const ev_view *view, const ev_head *head, const icash_parse_slice *event,
                                     ev_out *out) {
    menu_room *room = begin(view, head, out);
    icash_parse_menu_slice_decide(view, head, event, out);
    if (room != NULL) post(out, &room->after, head->time_us, &(clock_tick){.at_s = room->after.tick_at_s});
}

void icash_parse_menu_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event,
                                      ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    icash_parse_menu_refused_decide(view, head, event, out);
    if (menu != NULL) post(out, menu, head->time_us, NULL);
}

void icash_parse_menu_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    if (!icash_parse_menu_tick_decide(view, head, event, out) && menu != NULL) post(out, menu, head->time_us, event);
}
