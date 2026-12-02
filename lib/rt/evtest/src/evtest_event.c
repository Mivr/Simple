#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/src/evtest_internal.h"

bool evtest_ready(const evtest *bench) {
    return bench != NULL && bench->plan.built;
}

const ev_entry *evtest_entry_of(const evtest *bench, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(&bench->plan, EVTEST_SYSTEM, kind);
    return row == NULL ? NULL : row->entry;
}

static bool values_hold(const ev_entry *entry, const evtest_event *event) {
    if (event->stored) return true;
    return evcat_values(entry, event->payload, event->len) == EVCAT_VALID;
}

evtest_rc evtest_check_event(const evtest *bench, const evtest_event *event) {
    const ev_entry *entry;
    if (!evtest_ready(bench) || event == NULL) return EVTEST_ARG;
    if (event->payload == NULL && event->len > 0) return EVTEST_ARG;
    entry = evtest_entry_of(bench, event->kind);
    if (entry == NULL) return EVTEST_UNKNOWN_KIND;
    if (event->len > EV_MAX_PAYLOAD_BYTES) return EVTEST_INVALID;
    if (evcat_layout(entry, event->payload, event->len) != EVCAT_VALID) return EVTEST_INVALID;
    return values_hold(entry, event) ? EVTEST_OK : EVTEST_INVALID;
}

bool evtest_seq_has_room(const evtest *bench) {
    return bench->next_seq >= 1 && bench->next_seq <= UINT64_MAX - EV_MAX_STEP_BYTES;
}

ev_head evtest_head_of(const evtest_event *event, uint64_t seq) {
    ev_head head = {.len = event->len, .kind = event->kind, .reserved = 0, .seq = seq, .cause = 0,
                    .time_us = event->time_us};
    return head;
}
