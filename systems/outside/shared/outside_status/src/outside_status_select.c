#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

const outside_status_adapter *outside_status_adapter_of(const outside_status_status *state, unsigned adapter) {
    if (state == NULL || adapter >= OUTSIDE_STATUS_ADAPTERS) return NULL;
    return &state->adapters[adapter];
}

bool outside_status_line_of(const outside_status_status *state, unsigned adapter, outside_status_line *line) {
    const outside_status_adapter *found = outside_status_adapter_of(state, adapter);
    if (found == NULL || line == NULL) return false;
    memset(line, 0, sizeof *line);
    line->last_ok_utc = found->last_ok_s;
    line->last_failure_utc = found->last_failure_s;
    line->last_outcome = found->last_outcome;
    line->in_flight = found->call != 0 ? 1u : 0u;
    line->skipped_records = found->skipped < OUTSIDE_STATUS_SKIPPED_MAX ? (uint16_t)found->skipped : OUTSIDE_STATUS_SKIPPED_MAX;
    return true;
}
