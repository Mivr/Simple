#include "systems/club/viva/vivawire/vivawire.h"

const char viva_host_classic[] = "www.vivapayments.com";
const char viva_host_accounts[] = "accounts.vivapayments.com";
const char viva_host_api[] = "api.vivapayments.com";

const ev_type_t viva_types[] = {
    {VIVA_STARTED, VIVA_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(viva_started_t), "viva.started"},
    {VIVA_ENDED, VIVA_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(viva_ended_t), "viva.ended"},
    {VIVA_SYNC_REQUESTED, VIVA_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(viva_sync_requested_t), "viva.sync_requested"},
};

const size_t viva_n_types = sizeof(viva_types) / sizeof(viva_types[0]);

_Static_assert(sizeof(viva_types) / sizeof(viva_types[0]) == 3, "three signals");

const ev_type_t *viva_type(uint16_t type_id) {
    size_t index;
    for (index = 0; index < viva_n_types; index++) {
        if (viva_types[index].id == type_id) return &viva_types[index];
    }
    return NULL;
}
