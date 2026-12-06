#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"

enum { LISTENER_HANDLE = 3, WAIT_MOST_MS = 1000, STATUS_OK = 200 };

static const char ANSWER[] = "{}";

uint32_t fx_exchanges;
uint32_t fx_exchanges_at_listen;
uint32_t fx_lock_acquires;
uint32_t fx_lock_releases;
bool fx_lock_busy;
bool fx_lock_held;
bool fx_port_in_use;
uint32_t fx_opens;
uint32_t fx_turns;
uint32_t fx_turns_left;
fx_turn_fn fx_on_turn;
bool fx_store_loaded_while_running;

static fx_line lines[FX_LINES];
static uint32_t line_count;
static uint16_t bound_port;

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    fx_lock_acquires++;
    if (fx_lock_busy || fx_lock_held) return PORTS_LOCK_E_BUSY;
    fx_lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    fx_lock_releases++;
    if (!fx_lock_held) return PORTS_LOCK_E_NOT_HELD;
    fx_lock_held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return fx_lock_held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

ports_lock_t fx_lock_port(void) {
    return (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
}

static int64_t sys_socket(void *context) {
    (void)context;
    return LISTENER_HANDLE;
}

static int64_t sys_reuse(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t sys_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)address;
    fx_exchanges_at_listen = fx_exchanges;
    if (fx_port_in_use) return -EADDRINUSE;
    bound_port = port;
    return 0;
}

static int64_t sys_listen(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    return 0;
}

static int64_t sys_name(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = bound_port;
    return 0;
}

static int64_t sys_accept(void *context, int handle) {
    (void)context;
    (void)handle;
    return -EAGAIN;
}

static int64_t sys_recv(void *context, int handle, void *buffer, size_t cap) {
    (void)context;
    (void)handle;
    (void)buffer;
    (void)cap;
    return -EAGAIN;
}

static int64_t sys_send(void *context, int handle, const void *buffer, size_t len) {
    (void)context;
    (void)handle;
    (void)buffer;
    (void)len;
    return -EAGAIN;
}

static int64_t sys_close(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t sys_wait(void *context, const int *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)handles;
    (void)count;
    simclock_advance(&fx_clock, timeout_ms < WAIT_MOST_MS ? timeout_ms : WAIT_MOST_MS);
    return 0;
}

static int64_t sys_wait_one(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    (void)context;
    (void)handle;
    (void)want_write;
    simclock_advance(&fx_clock, timeout_ms < WAIT_MOST_MS ? timeout_ms : WAIT_MOST_MS);
    return 0;
}

static const plis_sys_t listen_table = {sys_socket, sys_reuse, sys_bind,  sys_listen, sys_name,    sys_accept,
                                        sys_recv,   sys_send,  sys_close, sys_wait,   sys_wait_one};

bool fx_listener_init(plis_t *listener) {
    bound_port = 0;
    return plis_init(listener, &listen_table, NULL);
}

static https_outcome exchange(void *context, const root_asked *asked) {
    const https_exchange *call = asked->exchange;
    https_reply *reply = asked->reply;
    (void)context;
    fx_exchanges++;
    memset(reply, 0, sizeof *reply);
    reply->exchanged = 1;
    reply->status = STATUS_OK;
    if (call->capacity >= sizeof ANSWER - 1u) {
        memcpy(call->answer, ANSWER, sizeof ANSWER - 1u);
        reply->body_len = sizeof ANSWER - 1u;
    }
    return HTTPS_ANSWERED;
}

root_exchanger fx_transport(void) {
    return (root_exchanger){.context = NULL, .exchange = exchange};
}

void fx_say(void *context, const root_said *said) {
    fx_line *kept;
    core_str_t line = said->line;
    size_t len = line.len < FX_LINE_BYTES - 1u ? line.len : FX_LINE_BYTES - 1u;
    (void)context;
    if (line_count >= FX_LINES) return;
    kept = &lines[line_count++];
    kept->error = said->error;
    kept->said_ms = simclock_port(&fx_clock).ops->now_ms(&fx_clock);
    memset(kept->text, 0, sizeof kept->text);
    if (len > 0) memcpy(kept->text, line.ptr, len);
}

static bool store_loaded(void) {
    const unsigned char *bytes = (const unsigned char *)&fx_memory.store;
    for (size_t index = 0; index < sizeof fx_memory.store; index++) {
        if (bytes[index] != 0) return true;
    }
    return false;
}

bool fx_stopping(void *context) {
    (void)context;
    fx_turns++;
    if (store_loaded()) fx_store_loaded_while_running = true;
    if (fx_on_turn != NULL) fx_on_turn(fx_turns);
    if (fx_turns_left == 0) return true;
    fx_turns_left--;
    return false;
}

void fx_lines_reset(void) {
    memset(lines, 0, sizeof lines);
    line_count = 0;
}

uint32_t fx_line_count(void) {
    return line_count;
}

const fx_line *fx_line_at(uint32_t index) {
    return index < line_count ? &lines[index] : NULL;
}

uint32_t fx_said_count(const char *text) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < line_count; index++) {
        if (strstr(lines[index].text, text) != NULL) found++;
    }
    return found;
}

bool fx_said(const char *text) {
    return fx_said_count(text) > 0;
}

bool fx_said_error(const char *text) {
    for (uint32_t index = 0; index < line_count; index++) {
        if (lines[index].error && strstr(lines[index].text, text) != NULL) return true;
    }
    return false;
}

bool fx_store_zero(void) {
    return !store_loaded();
}
