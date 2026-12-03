#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static int push_issuer(root_job *job) {
    root_memory *memory = job->memory;
    signin_issuer fixed = {.host_bytes = (uint16_t)memory->access.host.len};
    evhost_input input = {.system = job->config->front, .kind = job->config->issuer_kind,
                          .len = (uint32_t)(sizeof fixed + memory->access.host.len), .payload = memory->issuer_input};
    if (memory->access.host.len > SIGNIN_HOST_MAX) return root_fail(job, "the issuer host is too long");
    memcpy(memory->issuer_input, &fixed, sizeof fixed);
    if (memory->access.host.len > 0) {
        memcpy(memory->issuer_input + sizeof fixed, memory->access.host.ptr, memory->access.host.len);
    }
    memory->issuer_inlet = (drv_inlet){.host = &memory->host, .bytes = memory->issuer_held, .capacity = ROOT_ISSUER_BYTES};
    if (drv_inlet_push(&memory->issuer_inlet, &input) == DRV_STOPPED) {
        return root_fail(job, "the issuer could not be pushed into the front system");
    }
    return ROOT_GOING;
}

static bool settled(const root_memory *memory) {
    if (memory->counter.exchanges >= ROOT_START_EXCHANGES) return true;
    return drvloop_wait_ms(&memory->loop) > 0 && !drv_inlet_holding(&memory->issuer_inlet);
}

static int run_to_idle(root_job *job) {
    for (uint32_t turn = 0; turn < ROOT_START_TURNS; turn++) {
        int code = root_turn(job);
        if (code != ROOT_GOING || settled(job->memory)) return code;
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

static int check_endpoints(root_job *job) {
    root_memory *memory = job->memory;
    const endpoints_state *table = root_state_named(memory, job->config->endpoints_selector, sizeof(endpoints_state));
    core_str_t path = {NULL, 0};
    if (table == NULL || table->rows.endpoint_count > ENDPOINTS_ROWS_MAX) {
        return root_fail(job, "the tool table is invalid: the endpoint table cannot be read");
    }
    if (!endpoint_path(&table->rows, &path)) return root_fail(job, "the tool table is invalid: no endpoint");
    memset(memory->path, 0, sizeof memory->path);
    memcpy(memory->path, path.ptr, path.len);
    return ROOT_GOING;
}

int root_settle(root_job *job) {
    int code = push_issuer(job);
    if (code == ROOT_GOING) code = run_to_idle(job);
    if (code == ROOT_GOING) code = check_endpoints(job);
    return code;
}
