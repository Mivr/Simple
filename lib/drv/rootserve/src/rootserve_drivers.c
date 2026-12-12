#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static const signin_store *keys_of(void *context) {
    root_memory *memory = context;
    return root_state_named(memory, memory->access.keys_selector, sizeof(signin_store));
}

static const signin_pace *pace_of(void *context) {
    root_memory *memory = context;
    if (memory->access.pace_selector == NULL) return NULL;
    return root_state_named(memory, memory->access.pace_selector, sizeof(signin_pace));
}

static const endpoints_rows *rows_of(void *context) {
    root_memory *memory = context;
    const endpoints_state *table = root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
    return table == NULL ? NULL : &table->rows;
}

static bool init_stores(const root_crew *crew) {
    root_memory *memory = crew->memory;
    blobs_config config = {.host = &memory->host, .files = memory->blob_files, .kinds = memory->wiring.stores,
                           .windows = &memory->windows, .keep_free_bytes = memory->push_mark,
                           .kind_count = memory->wiring.store_count};
    return memory->wiring.store_count == 0 || blobs_init(&memory->stores, &config);
}

static void https_say(void *context, bool error, core_str_t text) {
    const root_crew *crew = context;
    core_buf_t line;
    root_line_open(crew, &line);
    core_buf_put_str(&line, text);
    root_line_say(crew, &line, error);
}

static bool init_calls(const root_crew *crew) {
    root_memory *memory = crew->memory;
    https_config config = {.host = &memory->host, .secrets = &memory->store, .blobs = &memory->stores,
                           .mono = crew->world->mono, .wall = crew->world->wall, .kinds = memory->wiring.calls,
                           .kind_count = memory->wiring.call_count,
                           .sink = {.context = &memory->crew, .say = https_say}};
    memory->crew = *crew;
    config.transport = root_counter_transport(&memory->counter, crew->world->transport);
    return memory->wiring.call_count == 0 || https_init(&memory->calls, &config);
}

static bool init_sockets(const root_crew *crew) {
    root_memory *memory = crew->memory;
    sock_config config = {.host = &memory->host, .listener = crew->world->listener, .mono = crew->world->mono,
                          .wall = crew->world->wall, .edge = memory->access.edge, .kinds = memory->wiring.sockets};
    config.edge.keys = keys_of;
    config.edge.keys_context = memory;
    config.edge.endpoints = rows_of;
    config.edge.endpoints_context = memory;
    config.pace = pace_of;
    config.pace_context = memory;
    return sock_init(&memory->sockets, &config);
}

static drv idle_unless(bool used, drv driver) {
    return used ? driver : root_idle_driver();
}

static bool init_clock(const root_crew *crew) {
    root_memory *memory = crew->memory;
    drvclock_config config = {.host = &memory->host, .mono = crew->world->mono, .bindings = memory->wiring.clocks,
                              .binding_count = memory->wiring.tick_count, .mode = memory->wiring.clock_mode};
    return drvclock_init(&memory->clock, &config);
}

static bool init_loop(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_wiring *wiring = &memory->wiring;
    drvloop_config config = {.host = &memory->host, .mono = crew->world->mono, .drivers = wiring->drivers,
                             .bindings = wiring->bindings, .driver_count = ROOT_SLOTS,
                             .binding_count = wiring->binding_count};
    root_console_init(&memory->console, crew->world);
    wiring->drivers[ROOT_SLOT_CLOCK] = drvclock_driver(&memory->clock);
    wiring->drivers[ROOT_SLOT_CONSOLE] = root_console_driver(&memory->console);
    wiring->drivers[ROOT_SLOT_BLOBS] = idle_unless(wiring->store_count > 0, blobs_driver(&memory->stores));
    wiring->drivers[ROOT_SLOT_HTTPS] = idle_unless(wiring->call_count > 0, https_driver(&memory->calls));
    wiring->drivers[ROOT_SLOT_SOCKET] = sock_driver(&memory->sockets);
    wiring->drivers[ROOT_SLOT_DROP] = root_drop_driver(&memory->dropped);
    return drvloop_init(&memory->loop, &config);
}

int32_t root_drivers_init(const root_crew *crew) {
    if (!init_stores(crew)) return root_fail(crew, "cannot start: the blob driver did not initialise");
    if (!init_calls(crew)) return root_fail(crew, "cannot start: the HTTPS driver did not initialise");
    if (!init_sockets(crew)) return root_fail(crew, "cannot start: the socket driver did not initialise");
    if (!init_clock(crew)) return root_fail(crew, "cannot start: the clock driver did not initialise");
    if (!init_loop(crew)) return root_fail(crew, "cannot start: the driver loop did not initialise");
    return ROOT_GOING;
}
