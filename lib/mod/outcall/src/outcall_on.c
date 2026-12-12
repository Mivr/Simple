#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/src/outcall_glue.h"
#include "lib/mod/outcall/src/outcall_rules.h"

void outcall_want_decide(const ev_view *view, const ev_head *head, const outcall_want *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    outcall_done done;
    (void)head;
    if (calls == NULL || outcall_want_fits(calls, event)) return;
    done = outcall_done_refused(event);
    (void)outcall_send_done(out, &done);
}

void outcall_result_decide(const ev_view *view, const ev_head *head, const outcall_result *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    uint32_t index = 0;
    outcall_done done;
    (void)head;
    if (calls == NULL || !outcall_find_flying(calls, event->go_seq, &index)) return;
    if (outcall_repeats(&calls->slots[index], event)) return;
    done = outcall_done_answered(&calls->slots[index], event);
    (void)outcall_send_done(out, &done);
}

static bool end_lost(const outcall_calls *calls, uint32_t missed, ev_out *out) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        outcall_done done;
        if (!outcall_slot_lost(&calls->slots[place], missed)) continue;
        done = outcall_done_unanswered(&calls->slots[place], OUTCALL_OUTCOME_LOST);
        if (!outcall_send_done(out, &done)) return false;
    }
    return true;
}

static bool ready_to_go(const outcall_calls *calls, uint16_t service, uint32_t missed, uint32_t *index) {
    if (outcall_service_flying(calls, service)) return false;
    if (outcall_service_held(&calls->services[service - 1u], missed)) return false;
    if (!outcall_next_to_go(calls, service, index)) return false;
    return !outcall_slot_held(&calls->slots[*index], missed);
}

static void send_ready(const outcall_calls *calls, int64_t now_us, uint32_t missed, ev_out *out) {
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t index = 0;
        outcall_go sent;
        if (!ready_to_go(calls, service, missed, &index)) continue;
        sent = outcall_go_of(calls, &calls->slots[index], now_us);
        if (!outcall_send_go(out, &sent)) return;
    }
}

void outcall_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    if (calls == NULL || !end_lost(calls, event->missed, out)) return;
    if (ev_time_known(head)) send_ready(calls, head->time_us, event->missed, out);
}

void outcall_started_decide(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    uint32_t count;
    (void)head;
    (void)event;
    if (calls == NULL) return;
    count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        outcall_done done;
        if (slot->phase != OUTCALL_PHASE_FLYING || slot->repeat != 0u) continue;
        done = outcall_done_unanswered(slot, OUTCALL_OUTCOME_UNKNOWN);
        if (!outcall_send_done(out, &done)) return;
    }
}
