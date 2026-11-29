#include "systems/club/icash/icashwire/icashwire.h"

const char icash_host[] = "v5.icash.bg";

const ev_type_t icash_types[] = {
    {ICASH_LISTED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_listed_t), "icash.listed"},
    {ICASH_STARTED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_started_t), "icash.started"},
    {ICASH_ENDED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_ended_t), "icash.ended"},
    {ICASH_QUEUED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_queued_t), "icash.queued"},
    {ICASH_COUNTS, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_counts_t), "icash.counts"},
    {ICASH_SYNC_REQUESTED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_sync_requested_t), "icash.sync_requested"},
    {ICASH_REJECTED, ICASH_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(icash_rejected_t), "icash.rejected"},
};

const size_t icash_n_types = sizeof(icash_types) / sizeof(icash_types[0]);

_Static_assert(sizeof(icash_types) / sizeof(icash_types[0]) == 7, "one command and six signals");

const ev_type_t *icash_type(uint16_t id) {
    size_t index;
    for (index = 0; index < sizeof(icash_types) / sizeof(icash_types[0]); index++) {
        if (icash_types[index].id == id) return &icash_types[index];
    }
    return NULL;
}
