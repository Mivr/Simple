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
    if (!outcall_slot_for_go(state, event, &index)) {
        count_up(&state->strays);
        return;
    }
    slot = &state->slots[index];
    slot->phase = OUTCALL_PHASE_FLYING;
    slot->go_seq = head->seq;
    if (slot->attempts < UINT8_MAX) slot->attempts++;
    slot->lost_left_s = outcall_lost_left(event->budget_ms);
    slot->hold_s = 0;
    slot->repeat = 0;
    slot->fresh = 1;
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
    if (!outcall_repeats(slot, event)) return;
    slot->repeat = 1;
    slot->hold_s = outcall_hold_capped(event->retry_after_s);
    slot->fresh = 1;
}

static void hold_service(outcall_calls *state, uint16_t service, uint32_t retry_after_s) {
    outcall_service *hold;
    uint32_t capped = outcall_hold_capped(retry_after_s);
    if (!outcall_service_known(service)) return;
    hold = &state->services[service - 1u];
    if (capped <= hold->hold_left_s) return;
    hold->hold_left_s = capped;
    hold->fresh = 1;
}

void outcall_calls_on_done(outcall_calls *state, const ev_head *head, const outcall_done *event) {
    uint32_t index = 0;
    (void)head;
    if (outcall_slot_for_done(state, event, &index)) remove_slot(state, index);
    hold_service(state, event->service, event->retry_after_s);
}

static void count_slot(outcall_slot *slot, uint32_t missed) {
    if (slot->phase != OUTCALL_PHASE_FLYING) return;
    if (slot->repeat != 0u) slot->hold_s = outcall_left_after(slot->hold_s, slot->fresh, missed);
    else slot->lost_left_s = outcall_left_after(slot->lost_left_s, slot->fresh, missed);
    slot->fresh = 0;
}

static void count_service(outcall_service *hold, uint32_t missed) {
    hold->hold_left_s = outcall_left_after(hold->hold_left_s, hold->fresh, missed);
    hold->fresh = 0;
}

void outcall_calls_on_tick(outcall_calls *state, const ev_head *head, const clock_tick *event) {
    uint32_t count = outcall_count(state);
    (void)head;
    for (uint32_t place = 0; place < count; place++) count_slot(&state->slots[place], event->missed);
    for (uint32_t service = 0; service < OUTCALL_QUEUE_SERVICES; service++) {
        count_service(&state->services[service], event->missed);
    }
    state->wake_s = 0;
}

void outcall_calls_on_started(outcall_calls *state, const ev_head *head, const ev_started *event) {
    (void)head;
    state->starts = event->starts;
    state->wake_s = 0;
    for (uint32_t service = 0; service < OUTCALL_QUEUE_SERVICES; service++) {
        state->services[service].hold_left_s = 0;
        state->services[service].fresh = 0;
    }
}

void outcall_calls_on_wake(outcall_calls *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void outcall_blobs_on_stored(outcall_blobs *state, const ev_head *head, const io_blob_stored *event) {
    (void)head;
    if (state->system == 0u || event->system != state->system) return;
    if (event->source != OUTCALL_BLOB_SOURCE_DRIVER || event->outcome >= OUTCALL_BLOB_OUTCOMES) return;
    count_up(&state->by_outcome[event->outcome]);
}
