#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/src/outcall_glue.h"
#include "lib/mod/outcall/src/outcall_rules.h"

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static void remove_slot(outcall_calls *state, uint32_t index) {
    uint32_t count = outcall_count(state);
    if (index >= count) return;
    memmove(&state->slots[index], &state->slots[index + 1u], (count - index - 1u) * sizeof state->slots[0]);
    memset(&state->slots[count - 1u], 0, sizeof state->slots[0]);
    state->count = count - 1u;
}

void outcall_calls_on_want(outcall_calls *state, const ev_head *head, const outcall_want *event) {
    outcall_slot *slot;
    (void)head;
    if (!outcall_want_fits(state, event)) {
        count_up(&state->refused);
        return;
    }
    slot = &state->slots[state->count];
    memset(slot, 0, sizeof *slot);
    slot->want = *event;
    slot->phase = OUTCALL_PHASE_QUEUED;
    state->count++;
}

void outcall_calls_on_go(outcall_calls *state, const ev_head *head, const outcall_go *event) {
    uint32_t index = 0;
    outcall_slot *slot;
    if (!outcall_queued_for_go(state, event, &index)) {
        count_up(&state->strays);
        return;
    }
    slot = &state->slots[index];
    slot->phase = OUTCALL_PHASE_FLYING;
    slot->go_seq = head->seq;
    if (slot->attempts < UINT8_MAX) slot->attempts++;
    slot->lost_at_us = outcall_lost_at(event, head);
    slot->anchored = ev_time_known(head) ? 1u : 0u;
}

static void hold_service(outcall_calls *state, uint16_t service, uint32_t retry_after_s) {
    outcall_service *pace;
    uint32_t capped = outcall_retry_capped(retry_after_s);
    if (capped == 0u || !outcall_service_known(service)) return;
    pace = &state->services[service - 1u];
    if (capped > pace->backoff_pending_s) pace->backoff_pending_s = capped;
}

void outcall_calls_on_result(outcall_calls *state, const ev_head *head, const outcall_result *event) {
    uint32_t index = 0;
    outcall_slot *slot;
    (void)head;
    if (!outcall_find_flying(state, event->go_seq, &index)) {
        count_up(&state->strays);
        return;
    }
    slot = &state->slots[index];
    hold_service(state, slot->want.service, event->retry_after_s);
    if (!outcall_repeats(slot, event)) {
        remove_slot(state, index);
        return;
    }
    slot->phase = OUTCALL_PHASE_QUEUED;
    slot->go_seq = 0;
    slot->lost_at_us = 0;
    slot->anchored = 0;
}

static void remove_lost(outcall_calls *state, int64_t now_us) {
    uint32_t place = 0;
    while (place < outcall_count(state)) {
        if (outcall_slot_lost(&state->slots[place], now_us)) remove_slot(state, place);
        else place++;
    }
}

static void anchor_flying(outcall_calls *state, int64_t now_us) {
    int64_t latest = outcall_later(now_us, OUTCALL_QUEUE_WAIT_MAX_US);
    uint32_t count = outcall_count(state);
    for (uint32_t place = 0; place < count; place++) {
        outcall_slot *slot = &state->slots[place];
        if (slot->phase != OUTCALL_PHASE_FLYING || slot->anchored != 0u) continue;
        if (latest < slot->lost_at_us) slot->lost_at_us = latest;
        slot->anchored = 1u;
    }
}

static void pace_service(outcall_service *pace, int64_t now_us) {
    uint32_t pending = outcall_retry_capped(pace->backoff_pending_s);
    if (pending > 0u) {
        int64_t until = outcall_later(now_us, (int64_t)pending * OUTCALL_QUEUE_US_PER_S);
        if (pace->backing == 0u || until > pace->backoff_until_us) pace->backoff_until_us = until;
        pace->backing = 1u;
        pace->backoff_pending_s = 0;
    } else if (pace->backing != 0u && now_us >= pace->backoff_until_us) {
        pace->backing = 0;
        pace->backoff_until_us = 0;
    }
}

void outcall_calls_on_tick(outcall_calls *state, const ev_head *head, const clock_tick *event) {
    (void)event;
    if (!ev_time_known(head)) return;
    remove_lost(state, head->time_us);
    anchor_flying(state, head->time_us);
    for (uint32_t service = 0; service < OUTCALL_QUEUE_SERVICES; service++) {
        pace_service(&state->services[service], head->time_us);
    }
}

void outcall_calls_on_started(outcall_calls *state, const ev_head *head, const ev_started *event) {
    uint32_t place = 0;
    (void)head;
    state->starts = event->starts;
    while (place < outcall_count(state)) {
        if (state->slots[place].phase == OUTCALL_PHASE_FLYING) remove_slot(state, place);
        else place++;
    }
}
