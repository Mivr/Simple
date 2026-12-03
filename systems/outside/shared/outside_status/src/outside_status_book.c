#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

int64_t outside_status_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / OUTSIDE_STATUS_MICROSECONDS;
}

void outside_status_open(outside_status_adapter *adapter, const ev_head *head, uint32_t call) {
    adapter->call = call;
    adapter->started_s = outside_status_seconds_of(head->time_us);
}

static uint32_t add_saturating(uint32_t total, uint32_t more) {
    return more > UINT32_MAX - total ? UINT32_MAX : total + more;
}

static void record(outside_status_adapter *adapter, int64_t moment, const outside_status_verdict *verdict) {
    if (verdict->succeeded) {
        adapter->last_ok_s = moment;
        adapter->skipped = add_saturating(adapter->skipped, verdict->skipped);
    }
    if (verdict->failed) {
        adapter->last_failure_s = moment;
        adapter->last_outcome = verdict->outcome;
    }
}

void outside_status_close(outside_status_adapter *adapter, const ev_head *head, uint32_t call,
                          const outside_status_verdict *verdict) {
    int64_t moment = head->time_us == INT64_MIN ? adapter->started_s : outside_status_seconds_of(head->time_us);
    if (adapter->call == 0 || adapter->call != call) return;
    adapter->call = 0;
    record(adapter, moment, verdict);
}

void outside_status_restart(outside_status_status *state) {
    for (unsigned index = 0; index < OUTSIDE_STATUS_ADAPTERS; index++) {
        outside_status_adapter *adapter = &state->adapters[index];
        uint32_t call = adapter->call;
        int64_t started = call != 0 ? adapter->started_s : 0;
        memset(adapter, 0, sizeof *adapter);
        adapter->call = call;
        adapter->started_s = started;
    }
}
