#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/tests/fixture.h"

uint32_t net_ready_cost_ms;
uint32_t net_idle_waits;

enum { BOUND_PORT = 18080 };

net_conn socket_kit_net[NET_CONNS];
uint32_t kit_net_count;
static uint32_t next_arrival;
static uint64_t moves;
static uint64_t moves_seen;
static uint64_t last_wait_ms;
static uint64_t (*clock_now)(void);
static void (*clock_advance)(uint64_t);

static uint64_t now_ms(void) {
    return clock_now != NULL ? clock_now() : socket_kit_now();
}

static void advance(uint64_t millis) {
    if (clock_advance != NULL) {
        clock_advance(millis);
        return;
    }
    socket_kit_advance(millis);
}

void net_clock_use(uint64_t (*now)(void), void (*advance_by)(uint64_t)) {
    clock_now = now;
    clock_advance = advance_by;
}

static net_conn *conn_of(int handle) {
    uint32_t index = (uint32_t)(handle - NET_FIRST_FD);
    return handle >= NET_FIRST_FD && index < kit_net_count ? &socket_kit_net[index] : NULL;
}

static bool arrived(void) {
    return next_arrival < kit_net_count && socket_kit_net[next_arrival].arrive_ms <= now_ms();
}

static uint32_t available(const net_conn *conn) {
    uint64_t now = now_ms();
    uint32_t end = 0;
    for (uint32_t index = 0; index < conn->chunk_count && conn->chunks[index].at_ms <= now; index++) {
        end = conn->chunks[index].end;
    }
    return end;
}

static bool ended(const net_conn *conn) {
    return conn->end_ms <= now_ms() && conn->in_taken == conn->in_len;
}

static bool broken(const net_conn *conn) {
    return conn->reset_ms <= now_ms();
}

bool net_readable(const net_conn *conn) {
    return broken(conn) || conn->in_taken < available(conn) || ended(conn);
}

bool net_writable(const net_conn *conn) {
    return broken(conn) || conn->window == 0 || conn->out_len - conn->client_read < conn->window;
}

static int64_t sys_socket(void *context) {
    (void)context;
    return NET_LISTENER_FD;
}

static int64_t sys_reuse(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t sys_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)port;
    return address[0] == 127 && address[1] == 0 && address[2] == 0 && address[3] == 1 ? 0 : -NET_BADF;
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
    *port = BOUND_PORT;
    return 0;
}

static int64_t sys_accept(void *context, int handle) {
    (void)context;
    (void)handle;
    if (!arrived()) return -NET_AGAIN;
    socket_kit_net[next_arrival].accepted = true;
    socket_kit_net[next_arrival].accepted_ms = now_ms();
    moves++;
    return NET_FIRST_FD + (int64_t)next_arrival++;
}

static int64_t sys_recv(void *context, int handle, void *buffer, size_t cap) {
    net_conn *conn = conn_of(handle);
    uint32_t give;
    (void)context;
    if (conn == NULL || conn->closed) return -NET_BADF;
    conn->recv_calls++;
    give = available(conn) - conn->in_taken;
    if (give == 0 && !broken(conn) && !ended(conn)) return -NET_AGAIN;
    moves++;
    if (give == 0) return broken(conn) ? -NET_RESET : 0;
    if (give > cap) give = (uint32_t)cap;
    memcpy(buffer, conn->inbound + conn->in_taken, give);
    conn->in_taken += give;
    return give;
}

static uint64_t send_room(const net_conn *conn) {
    uint64_t room = NET_OUT_BYTES - conn->out_len;
    uint32_t unread = conn->out_len - conn->client_read;
    if (conn->window == 0) return room;
    if (unread >= conn->window) return 0;
    return room < conn->window - unread ? room : conn->window - unread;
}

static int64_t sys_send(void *context, int handle, const void *buffer, size_t len) {
    net_conn *conn = conn_of(handle);
    uint64_t room;
    (void)context;
    if (conn == NULL || conn->closed) return -NET_BADF;
    if (broken(conn)) return -NET_PIPE;
    room = send_room(conn);
    if (room == 0) return -NET_AGAIN;
    moves++;
    if (len > room) len = (size_t)room;
    memcpy(conn->out + conn->out_len, buffer, len);
    conn->out_len += (uint32_t)len;
    return (int64_t)len;
}

static int64_t sys_close(void *context, int handle) {
    net_conn *conn = conn_of(handle);
    (void)context;
    if (conn == NULL) return -NET_BADF;
    conn->closed = true;
    conn->closes++;
    moves++;
    conn->closed_ms = now_ms();
    return 0;
}

static bool fd_ready(int handle, bool want_write) {
    net_conn *conn = conn_of(handle);
    if (handle == NET_LISTENER_FD) return arrived();
    if (conn == NULL || conn->closed) return true;
    return want_write ? net_writable(conn) : net_readable(conn);
}

static uint64_t sooner(uint64_t moment, uint64_t now, uint64_t next) {
    return moment > now && moment < next ? moment : next;
}

static uint64_t conn_next(const net_conn *conn, bool writing, uint64_t now, uint64_t next) {
    if (!conn->accepted || conn->closed) return next;
    next = sooner(conn->reset_ms, now, next);
    if (writing) return next;
    next = sooner(conn->end_ms, now, next);
    for (uint32_t chunk = 0; chunk < conn->chunk_count; chunk++) next = sooner(conn->chunks[chunk].at_ms, now, next);
    return next;
}

static uint64_t fd_next(int handle, bool writing, uint64_t now, uint64_t next) {
    const net_conn *conn = conn_of(handle);
    if (handle == NET_LISTENER_FD && next_arrival < kit_net_count) return sooner(socket_kit_net[next_arrival].arrive_ms, now, next);
    return conn == NULL ? next : conn_next(conn, writing, now, next);
}

static bool due_within(uint64_t moment, uint64_t after, uint64_t until) {
    return moment > after && moment <= until;
}

static bool conn_changed(const net_conn *conn, uint64_t after, uint64_t until) {
    bool changed = due_within(conn->arrive_ms, after, until) || due_within(conn->end_ms, after, until);
    changed = changed || due_within(conn->reset_ms, after, until);
    for (uint32_t chunk = 0; chunk < conn->chunk_count && !changed; chunk++) {
        changed = due_within(conn->chunks[chunk].at_ms, after, until);
    }
    return changed;
}

static bool network_changed(uint64_t after, uint64_t until) {
    for (uint32_t index = 0; index < kit_net_count; index++) {
        if (conn_changed(&socket_kit_net[index], after, until)) return true;
    }
    return false;
}

static int64_t waited(int64_t result, uint64_t began, uint32_t timeout_ms) {
    uint64_t now = now_ms();
    if (now - began < timeout_ms && moves == moves_seen && !network_changed(last_wait_ms, now)) net_idle_waits++;
    last_wait_ms = now;
    moves_seen = moves;
    return result;
}

static int64_t sleep_until_ready(bool ready, uint64_t next, uint32_t timeout_ms) {
    uint64_t now = now_ms();
    if (ready) {
        advance(net_ready_cost_ms < timeout_ms ? net_ready_cost_ms : timeout_ms);
        return waited(1, now, timeout_ms);
    }
    if (next <= now + timeout_ms) {
        advance(next - now);
        return waited(0, now, timeout_ms);
    }
    advance(timeout_ms);
    return waited(0, now, timeout_ms);
}

static int64_t sys_wait_readable(void *context, const int *fds, size_t count, uint32_t timeout_ms) {
    bool ready = false;
    uint64_t next = UINT64_MAX;
    uint64_t now = now_ms();
    (void)context;
    for (size_t index = 0; index < count; index++) {
        ready = ready || fd_ready(fds[index], false);
        next = fd_next(fds[index], false, now, next);
    }
    return sleep_until_ready(ready, next, timeout_ms);
}

static int64_t sys_wait_fd(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    (void)context;
    return sleep_until_ready(fd_ready(handle, want_write), fd_next(handle, want_write, now_ms(), UINT64_MAX), timeout_ms);
}

static const plis_sys_t net_table = {sys_socket, sys_reuse, sys_bind,  sys_listen,        sys_name,   sys_accept,
                                     sys_recv,   sys_send,  sys_close, sys_wait_readable, sys_wait_fd};

const plis_sys_t *net_sys(void) {
    return &net_table;
}

void net_reset(void) {
    net_ready_cost_ms = 0;
    net_idle_waits = 0;
    moves = 0;
    moves_seen = 0;
    last_wait_ms = 0;
    for (uint32_t index = 0; index < kit_net_count; index++) {
        memset(&socket_kit_net[index].chunk_count, 0, sizeof socket_kit_net[index] - offsetof(net_conn, chunk_count));
    }
    kit_net_count = 0;
    next_arrival = 0;
}

void net_died(void) {
    for (uint32_t index = 0; index < kit_net_count; index++) {
        if (socket_kit_net[index].accepted && !socket_kit_net[index].closed) socket_kit_net[index].dead = true;
        socket_kit_net[index].closed = socket_kit_net[index].closed || socket_kit_net[index].accepted;
    }
}

net_conn *net_arrive(uint64_t at_ms) {
    net_conn *conn;
    if (kit_net_count >= NET_CONNS) return NULL;
    conn = &socket_kit_net[kit_net_count++];
    memset(&conn->chunk_count, 0, sizeof *conn - offsetof(net_conn, chunk_count));
    conn->arrive_ms = at_ms;
    conn->end_ms = UINT64_MAX;
    conn->reset_ms = UINT64_MAX;
    return conn;
}

uint32_t net_index(const net_conn *conn) {
    return (uint32_t)(conn - socket_kit_net);
}

void net_give_at(net_conn *conn, uint64_t at_ms, const void *bytes, uint32_t len) {
    uint32_t room = NET_IN_BYTES - conn->in_len;
    uint32_t taken = len < room ? len : room;
    if (conn->chunk_count >= NET_CHUNKS) return;
    memcpy(conn->inbound + conn->in_len, bytes, taken);
    conn->in_len += taken;
    conn->chunks[conn->chunk_count++] = (net_chunk){.at_ms = at_ms, .end = conn->in_len};
}

void net_give(net_conn *conn, const void *bytes, uint32_t len) {
    net_give_at(conn, 0, bytes, len);
}

void net_end_at(net_conn *conn, uint64_t at_ms) {
    conn->end_ms = at_ms;
}

void net_end(net_conn *conn) {
    conn->end_ms = 0;
}

void net_reset_at(net_conn *conn, uint64_t at_ms) {
    conn->reset_ms = at_ms;
}

void net_client_reads(net_conn *conn) {
    conn->client_read = conn->out_len;
    moves++;
}
