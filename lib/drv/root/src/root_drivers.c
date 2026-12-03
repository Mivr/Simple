#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

static bool console_take(void *self, const evhost_delivery *delivery) {
    const root_world *world = ((const root_console *)self)->world;
    io_line fixed;
    if (delivery == NULL || delivery->again || delivery->payload == NULL) return true;
    if (delivery->head.len < IO_LINE_BYTES) return true;
    memcpy(&fixed, delivery->payload, sizeof fixed);
    if (fixed.bytes > IO_LINE_MAX || fixed.bytes > delivery->head.len - IO_LINE_BYTES) return true;
    if (fixed.stream != IO_STREAM_OUT && fixed.stream != IO_STREAM_ERROR) return true;
    world->say(world->context, fixed.stream == IO_STREAM_ERROR,
               (core_str_t){(const char *)(delivery->payload + IO_LINE_BYTES), fixed.bytes});
    return true;
}

static uint32_t console_idle(const void *self) {
    (void)self;
    return UINT32_MAX;
}

static void console_turn(void *self, const drv_turn *turn) {
    (void)self;
    (void)turn;
}

static bool console_busy(const void *self) {
    (void)self;
    return false;
}

void root_console_init(root_console *console, const root_world *world) {
    console->world = world;
}

drv root_console_driver(root_console *console) {
    return (drv){.self = console, .take = console_take, .idle_ms = console_idle, .turn = console_turn,
                 .busy = console_busy};
}

static bool idle_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static drv idle_driver(root_console *console) {
    return (drv){.self = console, .take = idle_take, .idle_ms = console_idle, .turn = console_turn,
                 .busy = console_busy};
}

static bool drop_take(void *self, const evhost_delivery *delivery) {
    uint64_t *dropped = self;
    (void)delivery;
    if (*dropped < UINT64_MAX) (*dropped)++;
    return true;
}

drv root_drop_driver(uint64_t *dropped) {
    return (drv){.self = dropped, .take = drop_take, .idle_ms = console_idle, .turn = console_turn, .busy = console_busy};
}

static https_outcome counted(void *context, const https_exchange *exchange, https_reply *reply) {
    root_counter *counter = context;
    if (counter->exchanges < UINT32_MAX) counter->exchanges++;
    return counter->inner.exchange(counter->inner.context, exchange, reply);
}

https_transport root_counter_transport(root_counter *counter, https_transport inner) {
    counter->inner = inner;
    counter->exchanges = 0;
    return (https_transport){.context = counter, .exchange = counted};
}

static ports_lock_err_t hold_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    const root_hold *hold = context;
    (void)key;
    (void)deadline_ms;
    return hold->inner.ops->held(hold->inner.ctx) ? PORTS_LOCK_OK : PORTS_LOCK_E_BUSY;
}

static ports_lock_err_t hold_release(void *context) {
    (void)context;
    return PORTS_LOCK_OK;
}

static bool hold_held(void *context) {
    const root_hold *hold = context;
    return hold->inner.ops->held(hold->inner.ctx);
}

static const ports_lock_ops_t HOLD_OPS = {.acquire = hold_acquire, .release = hold_release, .held = hold_held};

ports_lock_t root_hold_port(root_hold *hold, ports_lock_t inner) {
    hold->inner = inner;
    return (ports_lock_t){.ops = &HOLD_OPS, .ctx = hold};
}

const void *root_state_named(root_memory *memory, const char *name, uint32_t bytes) {
    uint16_t selector = evhost_selector(&memory->host, memory->access.front, name);
    uint32_t found = 0;
    const void *state;
    if (selector == EVHOST_NONE) return NULL;
    state = evhost_state(&memory->host, memory->access.front, selector, &found);
    return found == bytes ? state : NULL;
}

static const signin_store *keys_of(void *context) {
    root_memory *memory = context;
    return root_state_named(memory, memory->access.keys_selector, sizeof(signin_store));
}

static const endpoints_rows *rows_of(void *context) {
    root_memory *memory = context;
    const endpoints_state *table = root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
    return table == NULL ? NULL : &table->rows;
}

static bool init_stores(root_job *job) {
    root_memory *memory = job->memory;
    blobs_config config = {.host = &memory->host, .files = memory->blob_files, .kinds = memory->wiring.stores,
                           .windows = &memory->windows, .keep_free_bytes = memory->push_mark,
                           .kind_count = memory->wiring.store_count};
    return memory->wiring.store_count == 0 || blobs_init(&memory->stores, &config);
}

static void https_say(void *context, bool error, core_str_t text) {
    root_job *job = context;
    core_buf_t line;
    root_line_open(job, &line);
    core_buf_put_str(&line, text);
    root_line_say(job, &line, error);
}

static bool init_calls(root_job *job) {
    root_memory *memory = job->memory;
    https_config config = {.host = &memory->host, .secrets = &memory->store, .blobs = &memory->stores,
                           .mono = job->world->mono, .wall = job->world->wall, .kinds = memory->wiring.calls,
                           .kind_count = memory->wiring.call_count,
                           .sink = {.context = job, .say = https_say}};
    config.transport = root_counter_transport(&memory->counter, job->world->transport);
    return memory->wiring.call_count == 0 || https_init(&memory->calls, &config);
}

static bool init_sockets(root_job *job) {
    root_memory *memory = job->memory;
    sock_config config = {.host = &memory->host, .listener = job->world->listener, .mono = job->world->mono,
                          .wall = job->world->wall, .edge = memory->access.edge, .kinds = memory->wiring.sockets};
    config.edge.keys = keys_of;
    config.edge.keys_context = memory;
    config.edge.endpoints = rows_of;
    config.edge.endpoints_context = memory;
    return sock_init(&memory->sockets, &config);
}

static bool init_loop(root_job *job) {
    root_memory *memory = job->memory;
    root_wiring *wiring = &memory->wiring;
    drvloop_config config = {.host = &memory->host, .mono = job->world->mono, .drivers = wiring->drivers,
                             .bindings = wiring->bindings, .ticks = wiring->ticks, .driver_count = ROOT_SLOTS,
                             .binding_count = wiring->binding_count, .tick_count = wiring->tick_count};
    root_console_init(&memory->console, job->world);
    wiring->drivers[ROOT_SLOT_CONSOLE] = root_console_driver(&memory->console);
    wiring->drivers[ROOT_SLOT_BLOBS] = wiring->store_count == 0 ? idle_driver(&memory->console) : blobs_driver(&memory->stores);
    wiring->drivers[ROOT_SLOT_HTTPS] = wiring->call_count == 0 ? idle_driver(&memory->console) : https_driver(&memory->calls);
    wiring->drivers[ROOT_SLOT_SOCKET] = sock_driver(&memory->sockets);
    wiring->drivers[ROOT_SLOT_DROP] = root_drop_driver(&memory->dropped);
    return drvloop_init(&memory->loop, &config);
}

int root_drivers_init(root_job *job) {
    job->memory->access.front = job->config->front;
    job->memory->access.keys_selector = job->config->keys_selector;
    job->memory->access.endpoints_selector = job->config->endpoints_selector;
    if (!init_stores(job)) return root_fail(job, "cannot start: the blob driver did not initialise");
    if (!init_calls(job)) return root_fail(job, "cannot start: the HTTPS driver did not initialise");
    if (!init_sockets(job)) return root_fail(job, "cannot start: the socket driver did not initialise");
    if (!init_loop(job)) return root_fail(job, "cannot start: the driver loop did not initialise");
    return ROOT_GOING;
}
