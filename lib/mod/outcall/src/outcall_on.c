#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/src/outcall_glue.h"
#include "lib/mod/outcall/src/outcall_rules.h"

void outcall_on_want(const ev_view *view, const ev_head *head, const outcall_want *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    outcall_done done;
    (void)head;
    if (calls == NULL || outcall_want_fits(calls, event)) return;
    done = outcall_done_refused(event);
    (void)outcall_emit_done(out, &done);
}

void outcall_on_result(const ev_view *view, const ev_head *head, const outcall_result *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    uint32_t index = 0;
    outcall_done done;
    (void)head;
    if (calls == NULL || !outcall_find_flying(calls, event->go_seq, &index)) return;
    if (outcall_repeats(&calls->slots[index], event)) return;
    done = outcall_done_answered(&calls->slots[index], event);
    (void)outcall_emit_done(out, &done);
}

static bool end_lost(const outcall_calls *calls, int64_t now_us, ev_out *out) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        outcall_done done;
        if (!outcall_slot_lost(&calls->slots[place], now_us)) continue;
        done = outcall_done_unanswered(&calls->slots[place], OUTCALL_OUTCOME_LOST);
        if (!outcall_emit_done(out, &done)) return false;
    }
    return true;
}

static bool service_may_go(const outcall_calls *calls, uint16_t service, int64_t now_us) {
    return !outcall_service_flying(calls, service) && !outcall_service_paced(&calls->services[service - 1u], now_us);
}

static void send_ready(const outcall_calls *calls, int64_t now_us, ev_out *out) {
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t index = 0;
        outcall_go sent;
        if (!service_may_go(calls, service, now_us) || !outcall_oldest_queued(calls, service, &index)) continue;
        sent = outcall_go_of(calls, &calls->slots[index], now_us);
        if (!outcall_emit_go(out, &sent)) return;
    }
}

void outcall_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    (void)event;
    if (calls == NULL || !ev_time_known(head)) return;
    if (!end_lost(calls, head->time_us, out)) return;
    if (!outcall_go_time_fits(head->time_us)) return;
    send_ready(calls, head->time_us, out);
}

void outcall_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const outcall_calls *calls = outcall_read_calls(view);
    uint32_t count;
    (void)head;
    (void)event;
    if (calls == NULL) return;
    count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        outcall_done done;
        if (calls->slots[place].phase != OUTCALL_PHASE_FLYING) continue;
        done = outcall_done_unanswered(&calls->slots[place], OUTCALL_OUTCOME_UNKNOWN);
        if (!outcall_emit_done(out, &done)) return;
    }
}
