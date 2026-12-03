#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

typedef bool (*root_wire_fn)(root_wiring *wiring, const ev_system *system, const root_binding *binding);

static const ev_catalog *catalog_of(const ev_system *system, uint16_t scope) {
    if (scope == EV_SCOPE_FOREIGN) return system->foreign;
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const ev_catalog *catalog = system->subsystems[index].catalog;
        if (catalog != NULL && catalog->scope == scope) return catalog;
    }
    return NULL;
}

const ev_entry *root_entry_of(const ev_system *system, uint16_t kind) {
    const ev_catalog *catalog;
    uint16_t index = kind % EV_SCOPE_KINDS;
    if (kind == EV_KIND_STEP_REFUSED) return &ev_rt_step_refused_entry;
    if (kind == EV_KIND_STARTED) return &ev_rt_started_entry;
    catalog = kind / EV_SCOPE_KINDS == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, kind / EV_SCOPE_KINDS);
    if (catalog == NULL || catalog->entries == NULL || index >= catalog->entry_count) return NULL;
    return catalog->entries[index];
}

static uint16_t kind_in_scope(const ev_system *system, uint16_t kind, const ev_entry *entry) {
    uint16_t scope = kind / EV_SCOPE_KINDS;
    const ev_catalog *catalog = scope == EV_SCOPE_RUNTIME ? NULL : catalog_of(system, scope);
    if (catalog == NULL || catalog->entries == NULL) return EVHOST_NONE;
    for (uint16_t index = 0; index < catalog->entry_count && index < EV_SCOPE_KINDS; index++) {
        if (catalog->entries[index] == entry) return (uint16_t)(scope * EV_SCOPE_KINDS + index);
    }
    return EVHOST_NONE;
}

static bool add_binding(root_wiring *wiring, const root_binding *binding, uint8_t slot) {
    if (wiring->binding_count >= DRVLOOP_BINDINGS) return false;
    wiring->bindings[wiring->binding_count++] = (drv_binding){.system = binding->system, .kind = binding->kind, .driver = slot};
    return true;
}

static bool add_store(root_wiring *wiring, const ev_system *system, uint16_t index, uint16_t kind) {
    blobs_kinds row = {.system = index, .part_kind = kind_in_scope(system, kind, &io_blob_part_entry),
                       .close_kind = kind_in_scope(system, kind, &io_blob_close_entry),
                       .stored_kind = kind_in_scope(system, kind, &io_blob_stored_entry)};
    if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
    for (uint16_t earlier = 0; earlier < wiring->store_count; earlier++) {
        if (wiring->stores[earlier].system == index && wiring->stores[earlier].stored_kind == row.stored_kind) return true;
    }
    if (wiring->store_count >= BLOBS_KINDS) return false;
    wiring->stores[wiring->store_count++] = row;
    return true;
}

static bool answered_by(const ev_system *system, const root_binding *binding, const ev_entry *answer) {
    if (binding->reply / EV_SCOPE_KINDS != binding->kind / EV_SCOPE_KINDS) return false;
    return root_entry_of(system, binding->reply) == answer;
}

static bool socket_entry(const ev_entry *entry) {
    return entry == &http_send_entry || entry == &http_received_entry || entry == &http_refused_entry ||
           entry == &ev_rt_step_refused_entry;
}

static bool wire_socket(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    const ev_entry *entry = root_entry_of(system, binding->kind);
    if (binding->system != wiring->sockets.system) return false;
    if (!socket_entry(entry)) return false;
    return add_binding(wiring, binding, ROOT_SLOT_SOCKET);
}

static bool wire_call(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    https_kinds row = {.system = binding->system, .answered_kind = binding->reply,
                       .stored_kind = kind_in_scope(system, binding->kind, &io_blob_stored_entry)};
    if (root_entry_of(system, binding->kind) != &outcall_request_entry) return false;
    if (!answered_by(system, binding, &outcall_answered_entry) || wiring->call_count >= HTTPS_SYSTEMS) return false;
    if (!add_store(wiring, system, binding->system, binding->kind)) return false;
    wiring->calls[wiring->call_count++] = row;
    return add_binding(wiring, binding, ROOT_SLOT_HTTPS);
}

static bool wire_store(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    const ev_entry *entry = root_entry_of(system, binding->kind);
    if (entry != &io_blob_part_entry && entry != &io_blob_close_entry) return false;
    if (!answered_by(system, binding, &io_blob_stored_entry)) return false;
    return add_store(wiring, system, binding->system, binding->kind) && add_binding(wiring, binding, ROOT_SLOT_BLOBS);
}

static bool wire_console(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    if (root_entry_of(system, binding->kind) != &io_line_entry) return false;
    return add_binding(wiring, binding, ROOT_SLOT_CONSOLE);
}

static bool wire_clock(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    if (root_entry_of(system, binding->kind) != &clock_tick_entry || wiring->tick_count >= DRVLOOP_TICKS) return false;
    wiring->ticks[wiring->tick_count++] = (drv_tick){.system = binding->system, .kind = binding->kind};
    return true;
}

static bool driven_entry(const ev_entry *entry) {
    return entry == &outcall_request_entry || entry == &io_blob_part_entry || entry == &io_blob_close_entry ||
           entry == &io_line_entry || socket_entry(entry);
}

static bool front_kind(const root_wiring *wiring, const root_binding *binding) {
    const sock_kinds *kinds = &wiring->sockets;
    if (binding->system != kinds->system) return false;
    return binding->kind == kinds->received_kind || binding->kind == kinds->refused_kind || binding->kind == kinds->closed_kind;
}

static bool wire_drop(root_wiring *wiring, const ev_system *system, const root_binding *binding) {
    const ev_entry *entry = root_entry_of(system, binding->kind);
    if (entry == NULL || driven_entry(entry) || front_kind(wiring, binding)) return false;
    return add_binding(wiring, binding, ROOT_SLOT_DROP);
}

static const root_wire_fn WIRE_BY_DRIVER[] = {
    [ROOT_DRIVER_SOCKET] = wire_socket, [ROOT_DRIVER_HTTPS] = wire_call, [ROOT_DRIVER_BLOBS] = wire_store,
    [ROOT_DRIVER_CONSOLE] = wire_console, [ROOT_DRIVER_CLOCK] = wire_clock,
    [ROOT_DRIVER_DROP] = wire_drop};

static bool wire_one(root_wiring *wiring, const ev_application *application, const root_binding *binding) {
    size_t drivers = sizeof WIRE_BY_DRIVER / sizeof WIRE_BY_DRIVER[0];
    const ev_system *system;
    if (binding->system >= application->system_count || binding->system >= EV_MAX_SYSTEMS) return false;
    system = application->systems[binding->system];
    if (system == NULL || binding->driver == 0 || binding->driver >= drivers) return false;
    return WIRE_BY_DRIVER[binding->driver](wiring, system, binding);
}

static uint16_t input_of(const ev_system *system, const ev_entry *entry) {
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].entry == entry) return system->inputs[index].kind;
    }
    return EVHOST_NONE;
}

static int wire_front(root_job *job, const ev_system *front) {
    sock_kinds *kinds = &job->memory->wiring.sockets;
    kinds->system = job->config->front;
    kinds->received_kind = input_of(front, &http_received_entry);
    kinds->refused_kind = input_of(front, &http_refused_entry);
    kinds->closed_kind = input_of(front, &http_closed_entry);
    if (kinds->received_kind != EVHOST_NONE && kinds->refused_kind != EVHOST_NONE && kinds->closed_kind != EVHOST_NONE) {
        return ROOT_GOING;
    }
    return root_fail_on(job, "the front system lacks an http input: ", core_str_from_cstr(front->name));
}

static int binding_misfit(root_job *job, const root_binding *binding) {
    core_buf_t line;
    root_line_open(job, &line);
    root_line_put(&line, "the binding ");
    core_buf_put_u64(&line, binding->system);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, binding->kind);
    root_line_put(&line, " does not fit the application");
    root_line_say(job, &line, true);
    return ROOT_EXIT_FAILED;
}

int root_wire(root_job *job) {
    const ev_application *application = job->config->host->application;
    int code = wire_front(job, application->systems[job->config->front]);
    for (uint16_t index = 0; code == ROOT_GOING && index < job->config->binding_count; index++) {
        const root_binding *binding = &job->config->bindings[index];
        if (!wire_one(&job->memory->wiring, application, binding)) code = binding_misfit(job, binding);
    }
    return code;
}

static bool bound(const root_wiring *wiring, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        if (wiring->bindings[index].system == system && wiring->bindings[index].kind == kind) return true;
    }
    return false;
}

static int unbound(root_job *job, const ev_system *system, uint16_t kind) {
    core_buf_t line;
    root_line_open(job, &line);
    root_line_put(&line, "the outlet ");
    root_line_put(&line, system->name);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, kind);
    root_line_put(&line, " has no driver");
    root_line_say(job, &line, true);
    return ROOT_EXIT_FAILED;
}

int root_outlets_bound(root_job *job) {
    const ev_application *application = job->config->host->application;
    for (uint16_t index = 0; index < application->system_count; index++) {
        const ev_system *system = application->systems[index];
        for (uint16_t outlet = 0; outlet < system->outlet_count; outlet++) {
            uint16_t kind = system->outlets[outlet].kind;
            if (kind != EV_KIND_STEP_REFUSED && !bound(&job->memory->wiring, index, kind)) return unbound(job, system, kind);
        }
    }
    return ROOT_GOING;
}

static uint64_t sum_of(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

uint64_t root_drain_bound(const ev_application *application) {
    uint64_t drain = 0;
    for (uint16_t index = 0; index < application->system_count; index++) {
        const ev_system *system = application->systems[index];
        if (system->input_count > 0) drain = sum_of(drain, (uint64_t)system->inbox_inputs * system->step_bytes);
    }
    return drain;
}

uint64_t root_push_mark(const evhost_config *hosting) {
    const ev_application *application = hosting->application;
    uint64_t slack = 2u * (uint64_t)hosting->block_bytes;
    uint64_t group = sum_of((uint64_t)hosting->group_bytes + RAWFILE_COMMIT_BYTES, slack);
    uint64_t floor = sum_of(sum_of(RAWFILE_CUT_HEAD_BYTES, group), RAWFILE_FIRST_GROUP_MAX + slack);
    for (uint16_t index = 0; index < application->system_count; index++) {
        floor = sum_of(floor, (uint64_t)application->systems[index]->step_bytes + RAWFILE_COMMIT_BYTES + slack);
    }
    return sum_of(sum_of(floor, group), hosting->reserve_bytes);
}
