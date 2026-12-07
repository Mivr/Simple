#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static int32_t push_issuer(const root_crew *crew, uint16_t issuer_kind) {
    root_memory *memory = crew->memory;
    signin_issuer fixed = {.host_bytes = memory->access.host.len & UINT16_MAX};
    evhost_input input = {.system = memory->access.front, .kind = issuer_kind,
                          .len = (sizeof fixed + memory->access.host.len) & UINT32_MAX, .payload = memory->issuer_input};
    if (memory->access.host.len > SIGNIN_HOST_MAX) return root_fail(crew, "the issuer host is too long");
    memcpy(memory->issuer_input, &fixed, sizeof fixed);
    if (memory->access.host.len > 0) {
        memcpy(memory->issuer_input + sizeof fixed, memory->access.host.ptr, memory->access.host.len);
    }
    memory->issuer_inlet = (drv_inlet){.host = &memory->host, .bytes = memory->issuer_held, .capacity = ROOT_ISSUER_BYTES};
    if (drv_inlet_push(&memory->issuer_inlet, &input) == DRV_STOPPED) {
        return root_fail(crew, "the issuer could not be pushed into the front system");
    }
    return ROOT_GOING;
}

static bool settled(const root_memory *memory) {
    if (memory->counter.exchanges >= ROOT_START_EXCHANGES) return true;
    if (drv_inlet_holding(&memory->issuer_inlet) || root_settings_holding(memory)) return false;
    return drvloop_wait_ms(&memory->loop) > 0;
}

static int32_t run_to_idle(const root_crew *crew) {
    for (uint32_t turn = 0; turn < ROOT_START_TURNS; turn++) {
        int32_t code = root_turn_one(crew);
        if (code != ROOT_GOING || settled(crew->memory)) return code;
    }
    return ROOT_GOING;
}

static bool endpoint_path(const endpoints_rows *rows, core_str_t *path) {
    for (uint32_t index = 0; index < rows->endpoint_count && index < ENDPOINTS_ROWS_MAX; index++) {
        const endpoints_endpoint *endpoint = &rows->endpoints[index];
        if (endpoint->accepted == 0 || endpoint->path_bytes == 0 || endpoint->path_bytes > ENDPOINTS_PATH_MAX) continue;
        *path = (core_str_t){endpoint->path, endpoint->path_bytes};
        return true;
    }
    return false;
}

static int32_t check_endpoints(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const endpoints_state *table = root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
    core_str_t path = {NULL, 0};
    if (table == NULL || table->rows.endpoint_count > ENDPOINTS_ROWS_MAX) {
        return root_fail(crew, "the tool table is invalid: the endpoint table cannot be read");
    }
    if (!endpoint_path(&table->rows, &path)) return root_fail(crew, "the tool table is invalid: no endpoint");
    memset(memory->path, 0, sizeof memory->path);
    memcpy(memory->path, path.ptr, path.len);
    return ROOT_GOING;
}

int32_t root_settle(const root_crew *crew, uint16_t issuer_kind) {
    int32_t code = push_issuer(crew, issuer_kind);
    if (code == ROOT_GOING) code = root_settings_push(crew);
    if (code == ROOT_GOING) code = run_to_idle(crew);
    if (code == ROOT_GOING) code = check_endpoints(crew);
    return code;
}
