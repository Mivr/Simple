#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

const clockwake_probe icash_parse_receipts_clock_probe = {
    .selector = "icash.receipts", .wake_offset = offsetof(icash_parse_receipts_receipts, wake_s), .need = icash_parse_receipts_need_view};

clockwake_need icash_parse_receipts_need(const icash_parse_receipts_receipts *receipts, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    (void)time_us;
    if (receipts != NULL && receipts->walk.open != 0 && icash_parse_receipts_walk_in_ranges(&receipts->walk)) need.seconds = 1;
    return need;
}

clockwake_need icash_parse_receipts_need_view(const ev_view *view, int64_t time_us) {
    return icash_parse_receipts_need(icash_parse_receipts_read_receipts(view), time_us);
}

static receipts_room *room_of(ev_out *out) {
    uint32_t bytes = 0;
    receipts_room *room = ev_scratch(out, &bytes);
    return room != NULL && bytes >= sizeof *room ? room : NULL;
}

static receipts_room *begin(const ev_view *view, const ev_head *head, ev_out *out) {
    receipts_room *room = room_of(out);
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    if (room == NULL || receipts == NULL) return NULL;
    memcpy(&room->after, receipts, sizeof room->after);
    room->head = *head;
    return room;
}

bool icash_parse_receipts_put_result(ev_out *out, const outcall_result *event) {
    receipts_room *room = room_of(out);
    if (!icash_parse_receipts_emit_result(out, event)) return false;
    if (room != NULL) icash_parse_receipts_receipts_on_result(&room->after, &room->head, event);
    return true;
}

bool icash_parse_receipts_put_next(ev_out *out, const icash_parse_next *event) {
    receipts_room *room = room_of(out);
    if (!icash_parse_receipts_emit_parse_next(out, event)) return false;
    if (room != NULL) icash_parse_receipts_receipts_on_parse_next(&room->after, &room->head, event);
    return true;
}

static void post(ev_out *out, const icash_parse_receipts_receipts *after, int64_t time_us, const clock_tick *tick) {
    clockwake_need need = icash_parse_receipts_need(after, time_us);
    if (tick != NULL) (void)clockwake_after_tick(out, ICASH_CLOCK_WAKE, need, tick);
    else (void)clockwake_after_step(out, ICASH_CLOCK_WAKE, need, after->wake_s);
}

void icash_parse_receipts_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event,
                                          ev_out *out) {
    receipts_room *room = begin(view, head, out);
    icash_parse_receipts_answered_decide(view, head, event, out);
    if (room != NULL) post(out, &room->after, head->time_us, NULL);
}

void icash_parse_receipts_on_parse_slice(const ev_view *view, const ev_head *head, const icash_parse_slice *event,
                                     ev_out *out) {
    receipts_room *room = begin(view, head, out);
    icash_parse_receipts_slice_decide(view, head, event, out);
    if (room != NULL) post(out, &room->after, head->time_us, &(clock_tick){.at_s = room->after.tick_at_s});
}

void icash_parse_receipts_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event,
                                      ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    icash_parse_receipts_refused_decide(view, head, event, out);
    if (receipts != NULL) post(out, receipts, head->time_us, NULL);
}

void icash_parse_receipts_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const icash_parse_receipts_receipts *receipts = icash_parse_receipts_read_receipts(view);
    if (!icash_parse_receipts_tick_decide(view, head, event, out) && receipts != NULL) post(out, receipts, head->time_us, event);
}
