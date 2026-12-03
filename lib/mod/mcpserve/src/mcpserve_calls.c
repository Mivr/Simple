#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

uint32_t mcpserve_call_of(const mcpserve_calls *calls, uint64_t conn) {
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used == 1u && calls->calls[index].pending.conn == conn) return index;
    }
    return MCPSERVE_CALLS_MAX;
}

uint32_t mcpserve_call_free(const mcpserve_calls *calls) {
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        if (calls->calls[index].used != 1u) return index;
    }
    return MCPSERVE_CALLS_MAX;
}

bool mcpserve_call_waits(const mcpserve_call *call) {
    return call->used == 1u && call->refused == 0u && (call->fresh != 0u || call->left_s > 0u);
}

bool mcpserve_call_ends_at(const mcpserve_call *call, const clock_tick *tick) {
    return call->fresh == 0u && (uint64_t)call->left_s <= 1u + (uint64_t)tick->missed;
}

uint32_t mcpserve_left_after(uint32_t left_s, uint32_t missed) {
    uint64_t passed = 1u + (uint64_t)missed;
    return left_s > passed ? (uint32_t)(left_s - passed) : 0u;
}

static bool lengths_fit(const mcpserve_pending *pending, uint64_t *sum) {
    *sum = (uint64_t)pending->id_bytes + pending->version_bytes + pending->method_bytes + pending->name_bytes +
           pending->email_bytes + pending->args_bytes;
    return pending->id_bytes <= MCPSERVE_ID_MAX && pending->email_bytes <= MCPSERVE_EMAIL_MAX &&
           *sum <= MCPSERVE_PENDING_TAIL_MAX;
}

bool mcpserve_call_parts(const mcpserve_call *call, mcpserve_stored *stored) {
    const mcpserve_pending *pending = &call->pending;
    const uint32_t lengths[MCPSERVE_STORED_PARTS] = {pending->id_bytes,   pending->version_bytes, pending->method_bytes,
                                                     pending->name_bytes, pending->email_bytes,   pending->args_bytes};
    uint64_t sum = 0;
    uint32_t place = 0;
    if (!lengths_fit(pending, &sum)) return false;
    for (uint32_t part = 0; part < MCPSERVE_STORED_PARTS; part++) {
        stored->parts[part] = (core_str_t){(const char *)call->tail + place, lengths[part]};
        place += lengths[part];
    }
    return true;
}

bool mcpserve_pending_sound(const mcpserve_pending *event, uint32_t tail_bytes) {
    uint64_t sum = 0;
    if (event->state < MCPSERVE_SENT || event->state > MCPSERVE_PARKED || event->reader > 1u) return false;
    if (event->family > MCPSERVE_FAMILY_MAX || event->action > MCPSERVE_ACTION_MAX) return false;
    if (event->tool > MCPSERVE_TOOL_MAX || event->reserved != 0u) return false;
    return lengths_fit(event, &sum) && sum == tail_bytes;
}

uint32_t mcpserve_parked_next(const mcpserve_calls *calls, uint64_t after_seq) {
    uint32_t best = MCPSERVE_CALLS_MAX;
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *call = &calls->calls[index];
        if (!mcpserve_call_waits(call) || call->pending.state != MCPSERVE_PARKED || call->opened_seq <= after_seq) {
            continue;
        }
        if (best == MCPSERVE_CALLS_MAX || call->opened_seq < calls->calls[best].opened_seq) best = index;
    }
    return best;
}

bool mcpserve_parked_email(const mcpserve_call *call, core_str_t *email) {
    mcpserve_stored stored;
    if (!mcpserve_call_parts(call, &stored) || stored.parts[MCPSERVE_PART_EMAIL].len == 0u) return false;
    *email = stored.parts[MCPSERVE_PART_EMAIL];
    return true;
}

uint32_t mcpserve_person_of(const mcpserve_directory *directory, core_str_t email) {
    uint32_t count = 0;
    if (directory == NULL || email.len == 0u) return 0;
    count = directory->count < MCPSERVE_DIRECTORY_CAP ? directory->count : MCPSERVE_DIRECTORY_CAP;
    for (uint32_t index = 0; index < count; index++) {
        const mcpserve_directory_entry *entry = &directory->entries[index];
        uint16_t bytes = entry->email_bytes < MCPSERVE_DIRECTORY_EMAIL_MAX ? entry->email_bytes : MCPSERVE_DIRECTORY_EMAIL_MAX;
        if (entry->person != 0u && caller_email_equal((core_str_t){entry->email, bytes}, email)) return entry->person;
    }
    return 0;
}
