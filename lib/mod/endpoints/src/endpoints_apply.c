#include <string.h>

#include "lib/mod/endpoints/src/endpoints_internal.h"

static void count_ignored(endpoints_menu *menu) {
    if (menu->ignored < UINT16_MAX) menu->ignored++;
}

static void endpoint_set(endpoints_state *state, const endpoints_decision *decision) {
    uint16_t slot = decision->slot;
    endpoints_endpoint endpoint;
    core_str_t path = decision->view.texts[0];
    memset(&endpoint, 0, sizeof endpoint);
    if (slot >= ENDPOINTS_ROWS_MAX || path.len == 0 || path.len > ENDPOINTS_PATH_MAX) return;
    memcpy(endpoint.path, path.ptr, path.len);
    endpoint.path_bytes = (uint8_t)path.len;
    endpoint.verbs = decision->view.verbs;
    endpoint.serve = decision->view.serve;
    endpoint.accepted = 1;
    state->rows.endpoints[slot] = endpoint;
    memcpy(state->endpoint_hash[slot], decision->row.hash, ENDPOINTS_HASH_BYTES);
    if (state->rows.endpoint_count > ENDPOINTS_ROWS_MAX) state->rows.endpoint_count = ENDPOINTS_ROWS_MAX;
    if (state->rows.endpoint_count <= slot) state->rows.endpoint_count = (uint8_t)(slot + 1);
}

static void list_update(endpoints_menu *menu, const endpoints_decision *decision) {
    uint32_t kept = decision->old_list > menu->list_bytes ? 0 : menu->list_bytes - decision->old_list;
    menu->list_bytes = kept + decision->new_list;
}

void endpoints_apply(endpoints_state *state, const endpoints_decision *decision) {
    if (state == NULL || decision == NULL) return;
    if (decision->ignored) count_ignored(&state->menu);
    if (!decision->changes) return;
    state->menu.generation = decision->generation;
    if (decision->row.row_kind == DECLARE_ENDPOINT) {
        endpoint_set(state, decision);
        return;
    }
    if (decision->slot >= endpoints_slot_cap(decision->row.row_kind)) return;
    endpoints_texts_remove(state, decision->row.row_kind, decision->slot);
    endpoints_texts_append(state, decision);
    endpoints_fields_set(state, decision);
    list_update(&state->menu, decision);
}
