#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"

static const root_wire_fn WIRE_BY_DRIVER[] = {
    [ROOT_DRIVER_SOCKET] = root_wire_socket, [ROOT_DRIVER_HTTPS] = root_wire_call,
    [ROOT_DRIVER_BLOBS] = root_wire_store,   [ROOT_DRIVER_CONSOLE] = root_wire_console,
    [ROOT_DRIVER_CLOCK] = root_wire_clock,   [ROOT_DRIVER_DROP] = root_wire_drop};

static bool wire_one(root_wiring *wiring, const ev_application *application, const root_binding *binding) {
    size_t drivers = sizeof WIRE_BY_DRIVER / sizeof WIRE_BY_DRIVER[0];
    root_wish wish = {.system = binding->system, .kind = binding->kind, .reply = binding->reply};
    const ev_system *system;
    if (binding->system >= application->system_count || binding->system >= EV_MAX_SYSTEMS) return false;
    system = application->systems[binding->system];
    if (system == NULL || binding->driver == 0 || binding->driver >= drivers) return false;
    return WIRE_BY_DRIVER[binding->driver](wiring, system, &wish);
}

static int32_t binding_misfit(const root_crew *crew, uint16_t system, uint16_t kind) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "the binding ");
    core_buf_put_u64(&line, system);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, kind);
    root_line_put(&line, " does not fit the application");
    root_line_say(crew, &line, true);
    return ROOT_EXIT_FAILED;
}

int32_t root_wire(root_job *job) {
    const ev_application *application = job->config->host->application;
    const ev_system *front = application->systems[job->config->front];
    root_crew crew = root_crew_of(job);
    uint16_t system = 0;
    uint16_t kind = 0;
    if (!root_wire_front(&job->memory->wiring, front, job->config->front)) {
        return root_fail_on(&crew, "the front system lacks an http input: ", core_str_from_cstr(front->name));
    }
    for (uint16_t index = 0; index < job->config->binding_count; index++) {
        const root_binding *binding = &job->config->bindings[index];
        if (!wire_one(&job->memory->wiring, application, binding)) {
            return binding_misfit(&crew, binding->system, binding->kind);
        }
    }
    if (root_clock_misfit(&job->memory->wiring, &system, &kind)) return binding_misfit(&crew, system, kind);
    return ROOT_GOING;
}

int32_t root_outlets_bound(root_job *job) {
    const ev_application *application = job->config->host->application;
    root_crew crew = root_crew_of(job);
    uint16_t system = 0;
    uint16_t kind = 0;
    core_buf_t line;
    if (!root_unbound_outlet(&job->memory->wiring, application, &system, &kind)) return ROOT_GOING;
    root_line_open(&crew, &line);
    root_line_put(&line, "the outlet ");
    root_line_put(&line, application->systems[system]->name);
    root_line_put(&line, " ");
    core_buf_put_u64(&line, kind);
    root_line_put(&line, " has no driver");
    root_line_say(&crew, &line, true);
    return ROOT_EXIT_FAILED;
}

static void keep_front(root_job *job) {
    root_access *access = &job->memory->access;
    access->front = job->config->front;
    access->keys_selector = job->config->keys_selector;
    access->endpoints_selector = job->config->endpoints_selector;
    access->pace_selector = job->config->pace_selector;
    job->memory->wiring.clock_mode = job->config->clock_mode;
}

static int32_t start_drivers(root_job *job) {
    root_crew crew = root_crew_of(job);
    int32_t code;
    root_hosting_prepare(&crew, job->config->host);
    keep_front(job);
    code = root_drivers_init(&crew);
    if (code == ROOT_GOING) code = root_events_open(&crew);
    if (code == ROOT_GOING) code = root_outlets_bound(job);
    if (code == ROOT_GOING) code = root_settle(&crew, job->config->issuer_kind);
    return code;
}

int32_t root_start(root_job *job) {
    root_crew crew = root_crew_of(job);
    int code = root_wire(job);
    if (code == ROOT_GOING) code = root_places_open(&crew);
    if (code != ROOT_GOING) return code;
    return start_drivers(job);
}
