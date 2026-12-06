#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture_beat.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum {
    BEAT_ENTRIES = 7,
    BEAT_OUTLETS = 4,
    LISTENER_HANDLE = 3,
    CLIENT_HANDLE = 10,
    WAIT_MOST_MS = 1000,
    REQUEST_BYTES = 512
};

typedef struct {
    char request[REQUEST_BYTES];
    uint32_t request_len;
    uint32_t taken;
    uint16_t port;
    bool waiting;
    bool open;
} beat_peer;

beat_state beat_front;
bool beat_refuses;
uint32_t beat_wake_after;
beat_answer beat_client_answer;

static beat_state beat_initial;
static beat_peer peer;
static plis_t beat_listener;
static evhost_config beat_hosting;

static const ev_entry *const beat_entries[BEAT_ENTRIES] = {
    &clock_tick_entry,  &clock_wake_entry, &http_received_entry, &http_refused_entry,
    &http_closed_entry, &http_send_entry,  &signin_issuer_entry};
static const ev_catalog *const beat_libraries[] = {&clock_library, &http_library, &signin_library};
static const ev_catalog beat_catalog = {.name = "front.desk", .scope = 1, .entries = beat_entries,
                                        .entry_count = BEAT_ENTRIES, .libraries = beat_libraries,
                                        .library_count = sizeof beat_libraries / sizeof beat_libraries[0]};

static void emit_wake(ev_out *out, uint32_t from_s) {
    clock_wake wake = {.after_s = beat_wake_after, .from_s = from_s};
    unsigned char *bytes = ev_reserve(out, BEAT_WAKE, (uint32_t)sizeof wake);
    if (bytes == NULL) return;
    memcpy(bytes, &wake, sizeof wake);
    ev_commit(out);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick tick;
    (void)view;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    if (beat_wake_after != 0 && tick.at_s != 0) emit_wake(out, tick.at_s);
}

static void on_request(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    if (beat_refuses) (void)ev_reserve(out, EV_KIND_STARTED, head->len);
}

static void log_fold(void *state, const ev_head *head, const unsigned char *payload) {
    beat_log *log = state;
    if (head->kind != BEAT_TICK) {
        log->others++;
        return;
    }
    if (log->count >= BEAT_TICKS_KEPT) return;
    memcpy(&log->ticks[log->count], payload, sizeof log->ticks[0]);
    log->count++;
}

static const ev_emit tick_emits[] = {{.kind = BEAT_WAKE, .most = 1, .entry = &clock_wake_entry}};
static const ev_emit request_emits[] = {{.kind = BEAT_SEND, .most = 1, .entry = &http_send_entry}};

static const ev_handler beat_handlers[] = {
    {.kind = BEAT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = on_tick,
     .emits = tick_emits, .emit_count = 1},
    {.kind = BEAT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .handle = on_request,
     .emits = request_emits, .emit_count = 1},
    {.kind = BEAT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .handle = on_request,
     .emits = request_emits, .emit_count = 1},
};

static const ev_fold log_folds[] = {
    {.kind = BEAT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = log_fold},
    {.kind = BEAT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry, .fold = log_fold},
    {.kind = BEAT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry, .fold = log_fold},
    {.kind = BEAT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry, .fold = log_fold},
    {.kind = BEAT_CLOSED, .least = sizeof(http_closed), .entry = &http_closed_entry, .fold = log_fold},
};

static const ev_selector beat_selectors[] = {
    {.name = "desk.table", .offset = offsetof(beat_state, table), .bytes = sizeof(endpoints_state)},
    {.name = "desk.keys", .offset = offsetof(beat_state, keys), .bytes = sizeof(signin_store)},
    {.name = "desk.log", .offset = offsetof(beat_state, log), .bytes = sizeof(beat_log), .folds = log_folds,
     .fold_count = sizeof log_folds / sizeof log_folds[0]},
};

static const ev_module beat_module = {.name = "desk.beat", .handlers = beat_handlers,
                                      .handler_count = sizeof beat_handlers / sizeof beat_handlers[0],
                                      .selectors = beat_selectors,
                                      .selector_count = sizeof beat_selectors / sizeof beat_selectors[0],
                                      .state_bytes = sizeof(beat_state)};

static const ev_instance beat_instances[] = {
    {.module = &beat_module, .state = &beat_front, .initial = &beat_initial, .state_bytes = sizeof(beat_state)}};

static const ev_subsystem beat_subsystems[] = {
    {.name = "desk", .catalog = &beat_catalog, .instances = beat_instances, .instance_count = 1}};

static const ev_kind_ref beat_inputs[] = {
    {.kind = BEAT_TICK, .entry = &clock_tick_entry},      {.kind = BEAT_RECEIVED, .entry = &http_received_entry},
    {.kind = BEAT_REFUSED, .entry = &http_refused_entry}, {.kind = BEAT_CLOSED, .entry = &http_closed_entry},
    {.kind = BEAT_ISSUER, .entry = &signin_issuer_entry}};

static const ev_kind_ref beat_outlets[BEAT_OUTLETS] = {
    {.kind = BEAT_SEND, .entry = &http_send_entry},
    {.kind = BEAT_RECEIVED, .entry = &http_received_entry},
    {.kind = BEAT_REFUSED, .entry = &http_refused_entry},
    {.kind = BEAT_WAKE, .entry = &clock_wake_entry}};

static const ev_system beat_system = {
    .name = "front", .subsystems = beat_subsystems, .subsystem_count = 1, .inputs = beat_inputs,
    .input_count = sizeof beat_inputs / sizeof beat_inputs[0], .outlets = beat_outlets,
    .outlet_count = BEAT_OUTLETS, .step_bytes = FX_STEP_BYTES, .inbox_bytes = FX_INBOX_BYTES,
    .inbox_inputs = FX_INBOX_INPUTS};

static const ev_system *const beat_systems[] = {&beat_system};

static const ev_application beat_application = {.name = "beatdemo", .systems = beat_systems, .system_count = 1};

static void set_table(void) {
    endpoints_endpoint *endpoint = &beat_initial.table.rows.endpoints[0];
    static const char path[] = "/mcp";
    beat_initial.table.rows.endpoint_count = 1;
    endpoint->path_bytes = (uint8_t)(sizeof path - 1u);
    memcpy(endpoint->path, path, sizeof path - 1u);
    endpoint->verbs = 1;
    endpoint->serve = ENDPOINTS_SERVE_MCP;
    endpoint->accepted = 1;
}

static void default_bindings(void) {
    memset(fx_bindings, 0, sizeof fx_bindings);
    fx_bindings[0] = (root_binding){.system = FX_FRONT, .kind = BEAT_SEND, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[1] = (root_binding){.system = FX_FRONT, .kind = BEAT_RECEIVED, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[2] = (root_binding){.system = FX_FRONT, .kind = BEAT_REFUSED, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[3] = (root_binding){.system = FX_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[4] = (root_binding){.system = FX_FRONT, .kind = BEAT_TICK, .driver = ROOT_DRIVER_CLOCK};
    fx_bindings[5] = (root_binding){.system = FX_FRONT, .kind = BEAT_WAKE, .driver = ROOT_DRIVER_CLOCK};
    fx_bindings[6] = (root_binding){.system = FX_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK};
    fx_config.binding_count = BEAT_DEFAULT_BINDINGS;
}

static bool readable(int handle) {
    if (handle == LISTENER_HANDLE) return peer.waiting;
    return handle == CLIENT_HANDLE && peer.open && peer.taken < peer.request_len;
}

static int64_t net_socket(void *context) {
    (void)context;
    return LISTENER_HANDLE;
}

static int64_t net_reuse(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t net_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)address;
    peer.port = port;
    return 0;
}

static int64_t net_listen(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    return 0;
}

static int64_t net_name(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = peer.port;
    return 0;
}

static int64_t net_accept(void *context, int handle) {
    (void)context;
    if (handle != LISTENER_HANDLE || !peer.waiting) return -EAGAIN;
    peer.waiting = false;
    peer.open = true;
    return CLIENT_HANDLE;
}

static int64_t net_recv(void *context, int handle, void *buffer, size_t cap) {
    size_t left;
    (void)context;
    if (handle != CLIENT_HANDLE || !peer.open) return -EBADF;
    left = peer.request_len - peer.taken;
    if (left == 0) return -EAGAIN;
    if (left > cap) left = cap;
    memcpy(buffer, peer.request + peer.taken, left);
    peer.taken += (uint32_t)left;
    return (int64_t)left;
}

static int64_t net_send(void *context, int handle, const void *buffer, size_t len) {
    size_t room = sizeof beat_client_answer.text - beat_client_answer.len;
    (void)context;
    if (handle != CLIENT_HANDLE || !peer.open) return -EBADF;
    if (room == 0) return -EAGAIN;
    if (len > room) len = room;
    memcpy(beat_client_answer.text + beat_client_answer.len, buffer, len);
    beat_client_answer.len += (uint32_t)len;
    return (int64_t)len;
}

static int64_t net_close(void *context, int handle) {
    (void)context;
    if (handle == CLIENT_HANDLE) peer.open = false;
    return 0;
}

static int64_t net_wait(void *context, const int *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    for (size_t index = 0; index < count; index++) {
        if (readable(handles[index])) return 1;
    }
    simclock_advance(&fx_clock, timeout_ms < WAIT_MOST_MS ? timeout_ms : WAIT_MOST_MS);
    return 0;
}

static int64_t net_wait_one(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    (void)context;
    if (want_write || readable(handle)) return 1;
    simclock_advance(&fx_clock, timeout_ms < WAIT_MOST_MS ? timeout_ms : WAIT_MOST_MS);
    return 0;
}

static const plis_sys_t beat_net = {net_socket, net_reuse, net_bind,  net_listen, net_name,    net_accept,
                                    net_recv,   net_send,  net_close, net_wait,   net_wait_one};

void beat_use(void) {
    memset(&beat_front, 0, sizeof beat_front);
    memset(&beat_initial, 0, sizeof beat_initial);
    memset(&peer, 0, sizeof peer);
    memset(&beat_client_answer, 0, sizeof beat_client_answer);
    beat_refuses = false;
    beat_wake_after = 0;
    set_table();
    beat_hosting = fx_template();
    beat_hosting.application = &beat_application;
    fx_config.host = &beat_hosting;
    fx_config.issuer_kind = BEAT_ISSUER;
    default_bindings();
    (void)plis_init(&beat_listener, &beat_net, NULL);
    fx_world.listener = &beat_listener;
}

void beat_client(const char *request) {
    size_t len = strlen(request);
    memset(&peer.request, 0, sizeof peer.request);
    if (len > sizeof peer.request) len = sizeof peer.request;
    memcpy(peer.request, request, len);
    peer.request_len = (uint32_t)len;
    peer.taken = 0;
    peer.waiting = true;
}

uint32_t beat_bound(uint16_t kind, uint8_t slot) {
    const root_wiring *wiring = &fx_memory.wiring;
    uint32_t found = 0;
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        const drv_binding *binding = &wiring->bindings[index];
        if (binding->system == FX_FRONT && binding->kind == kind && binding->driver == slot) found++;
    }
    return found;
}
