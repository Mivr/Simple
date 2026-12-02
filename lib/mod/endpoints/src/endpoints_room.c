#include "lib/mod/endpoints/src/endpoints_internal.h"

static uint32_t view_bytes(const declare_view *declared, uint8_t count, uint8_t first) {
    uint64_t total = 0;
    for (uint8_t index = first; index < count && index < ENDPOINTS_SPANS; index++) total += declared->texts[index].len;
    return total > UINT32_MAX ? UINT32_MAX : (uint32_t)total;
}

uint32_t endpoints_list_share(uint8_t row_kind, const endpoints_run *run) {
    if (row_kind == DECLARE_TOOL) return run->spans[3].bytes;
    if (row_kind == DECLARE_FAMILY || row_kind == DECLARE_ACTION) return endpoints_run_bytes(run);
    return 0;
}

static uint32_t new_list_share(const endpoints_decision *decision) {
    uint8_t row_kind = decision->row.row_kind;
    if (decision->retired) return 0;
    if (row_kind == DECLARE_TOOL) return (uint32_t)decision->view.texts[3].len;
    if (row_kind == DECLARE_FAMILY || row_kind == DECLARE_ACTION) return decision->new_bytes;
    return 0;
}

static void measure_old(const endpoints_state *state, endpoints_decision *decision) {
    endpoints_run run;
    uint8_t row_kind = decision->row.row_kind;
    if (!endpoints_slot_accepted(state, row_kind, decision->slot)) return;
    endpoints_run_get(&state->menu, row_kind, decision->slot, &run);
    if (!endpoints_run_inside(&run, state->texts.used)) return;
    decision->old_bytes = endpoints_run_bytes(&run);
    decision->old_list = endpoints_list_share(row_kind, &run);
}

static bool fits_after(uint32_t held, uint32_t leaving, uint32_t coming, uint32_t limit) {
    uint64_t kept = leaving > held ? 0 : (uint64_t)held - leaving;
    return held <= limit && kept + coming <= limit;
}

bool endpoints_room(const endpoints_state *state, endpoints_decision *decision) {
    uint8_t row_kind = decision->row.row_kind;
    if (decision->slot == ENDPOINTS_NO_SLOT) return false;
    if (row_kind == DECLARE_ENDPOINT) return true;
    decision->new_bytes = decision->retired ? 0 : view_bytes(&decision->view, endpoints_span_count(row_kind), 0);
    decision->new_list = new_list_share(decision);
    measure_old(state, decision);
    if (!fits_after(state->texts.used, decision->old_bytes, decision->new_bytes, ENDPOINTS_TEXT_MAX)) return false;
    return fits_after(state->menu.list_bytes, decision->old_list, decision->new_list, ENDPOINTS_LIST_MAX);
}

static bool path_byte_allowed(unsigned char byte) {
    return byte >= ENDPOINTS_PATH_LOWEST && byte <= ENDPOINTS_PATH_HIGHEST && byte != '?' && byte != '#' && byte != '%';
}

static bool path_valid(core_str_t path) {
    if (path.len == 0 || path.len > ENDPOINTS_PATH_MAX || path.ptr[0] != '/') return false;
    for (size_t index = 0; index < path.len; index++) {
        if (!path_byte_allowed((unsigned char)path.ptr[index])) return false;
    }
    return true;
}

bool endpoints_endpoint_valid(const declare_view *declared) {
    if (declared->verbs == 0 || (declared->verbs & ~ENDPOINTS_VERB_BITS) != 0) return false;
    return declared->serve == ENDPOINTS_SERVE_MCP && path_valid(declared->texts[0]);
}
