#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/tests/fixture.h"

uint32_t net_ready_cost_ms;

enum { BOUND_PORT = 18080 };

net_conn kit_net[NET_CONNS];
uint32_t kit_net_count;
static uint32_t next_arrival;
static uint64_t (*clock_now)(void);
static void (*clock_advance)(uint64_t);

static uint64_t now_ms(void) {
    return clock_now != NULL ? clock_now() : kit_now();
}

static void advance(uint64_t millis) {
    if (clock_advance != NULL) {
        clock_advance(millis);
        return;
    }
    kit_advance(millis);
}

void net_clock_use(uint64_t (*now)(void), void (*advance_by)(uint64_t)) {
    clock_now = now;
    clock_advance = advance_by;
}

static net_conn *conn_of(int handle) {
    uint32_t index = (uint32_t)(handle - NET_FIRST_FD);
    return handle >= NET_FIRST_FD && index < kit_net_count ? &kit_net[index] : NULL;
}

static bool arrived(void) {
    return next_arrival < kit_net_count && kit_net[next_arrival].arrive_ms <= now_ms();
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
    kit_net[next_arrival].accepted = true;
    kit_net[next_arrival].accepted_ms = now_ms();
    return NET_FIRST_FD + (int64_t)next_arrival++;
}

static int64_t sys_recv(void *context, int handle, void *buffer, size_t cap) {
    net_conn *conn = conn_of(handle);
    uint32_t give;
    (void)context;
    if (conn == NULL || conn->closed) return -NET_BADF;
    conn->recv_calls++;
    give = available(conn) - conn->in_taken;
    if (give == 0 && broken(conn)) return -NET_RESET;
    if (give == 0) return ended(conn) ? 0 : -NET_AGAIN;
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

static uint64_t next_event(uint64_t now) {
    uint64_t next = UINT64_MAX;
    if (next_arrival < kit_net_count) next = sooner(kit_net[next_arrival].arrive_ms, now, next);
    for (uint32_t index = 0; index < kit_net_count; index++) {
        const net_conn *conn = &kit_net[index];
        if (!conn->accepted || conn->closed) continue;
        next = sooner(conn->end_ms, now, next);
        next = sooner(conn->reset_ms, now, next);
        for (uint32_t chunk = 0; chunk < conn->chunk_count; chunk++) next = sooner(conn->chunks[chunk].at_ms, now, next);
    }
    return next;
}

static int64_t sleep_until_ready(bool ready, uint32_t timeout_ms) {
    uint64_t now = now_ms();
    uint64_t next = next_event(now);
    if (ready) {
        advance(net_ready_cost_ms < timeout_ms ? net_ready_cost_ms : timeout_ms);
        return 1;
    }
    if (next <= now + timeout_ms) {
        advance(next - now);
        return 0;
    }
    advance(timeout_ms);
    return 0;
}

static int64_t sys_wait_readable(void *context, const int *fds, size_t count, uint32_t timeout_ms) {
    bool ready = false;
    (void)context;
    for (size_t index = 0; index < count; index++) ready = ready || fd_ready(fds[index], false);
    return sleep_until_ready(ready, timeout_ms);
}

static int64_t sys_wait_fd(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    (void)context;
    return sleep_until_ready(fd_ready(handle, want_write), timeout_ms);
}

static const plis_sys_t net_table = {sys_socket, sys_reuse, sys_bind,  sys_listen,        sys_name,   sys_accept,
                                     sys_recv,   sys_send,  sys_close, sys_wait_readable, sys_wait_fd};

const plis_sys_t *net_sys(void) {
    return &net_table;
}

void net_reset(void) {
    net_ready_cost_ms = 0;
    for (uint32_t index = 0; index < kit_net_count; index++) {
        memset(&kit_net[index].chunk_count, 0, sizeof kit_net[index] - offsetof(net_conn, chunk_count));
    }
    kit_net_count = 0;
    next_arrival = 0;
}

void net_died(void) {
    for (uint32_t index = 0; index < kit_net_count; index++) {
        if (kit_net[index].accepted && !kit_net[index].closed) kit_net[index].dead = true;
        kit_net[index].closed = kit_net[index].closed || kit_net[index].accepted;
    }
}

net_conn *net_arrive(uint64_t at_ms) {
    net_conn *conn;
    if (kit_net_count >= NET_CONNS) return NULL;
    conn = &kit_net[kit_net_count++];
    memset(&conn->chunk_count, 0, sizeof *conn - offsetof(net_conn, chunk_count));
    conn->arrive_ms = at_ms;
    conn->end_ms = UINT64_MAX;
    conn->reset_ms = UINT64_MAX;
    return conn;
}

uint32_t net_index(const net_conn *conn) {
    return (uint32_t)(conn - kit_net);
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
}
