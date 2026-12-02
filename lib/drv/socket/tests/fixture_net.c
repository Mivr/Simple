#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/tests/fixture.h"

enum { BOUND_PORT = 18080 };

net_conn fx_net[NET_CONNS];
uint32_t fx_net_count;
static uint32_t next_arrival;

static uint64_t now_ms(void) {
    ports_clock_t mono = simclock_port(&fx_clock);
    return mono.ops->now_ms(mono.ctx);
}

static net_conn *conn_of(int fd) {
    uint32_t index = (uint32_t)(fd - NET_FIRST_FD);
    return fd >= NET_FIRST_FD && index < fx_net_count ? &fx_net[index] : NULL;
}

static bool arrived(void) {
    return next_arrival < fx_net_count && fx_net[next_arrival].arrive_ms <= now_ms();
}

bool net_readable(const net_conn *conn) {
    return conn->reset || conn->in_taken < conn->in_len || conn->in_end;
}

bool net_writable(const net_conn *conn) {
    return conn->reset || conn->window == 0 || conn->out_len - conn->client_read < conn->window;
}

static int64_t sys_socket(void *context) {
    (void)context;
    return NET_LISTENER_FD;
}

static int64_t sys_reuse(void *context, int fd) {
    (void)context;
    (void)fd;
    return 0;
}

static int64_t sys_bind(void *context, int fd, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)fd;
    (void)port;
    return address[0] == 127 && address[1] == 0 && address[2] == 0 && address[3] == 1 ? 0 : -NET_BADF;
}

static int64_t sys_listen(void *context, int fd, int backlog) {
    (void)context;
    (void)fd;
    (void)backlog;
    return 0;
}

static int64_t sys_name(void *context, int fd, uint16_t *port) {
    (void)context;
    (void)fd;
    *port = BOUND_PORT;
    return 0;
}

static int64_t sys_accept(void *context, int fd) {
    (void)context;
    (void)fd;
    if (!arrived()) return -NET_AGAIN;
    fx_net[next_arrival].accepted = true;
    fx_net[next_arrival].accepted_ms = now_ms();
    return NET_FIRST_FD + (int64_t)next_arrival++;
}

static int64_t sys_recv(void *context, int fd, void *buffer, size_t cap) {
    net_conn *conn = conn_of(fd);
    uint32_t give;
    (void)context;
    if (conn == NULL || conn->closed) return -NET_BADF;
    conn->recv_calls++;
    if (conn->reset) return -NET_RESET;
    if (conn->in_taken == conn->in_len) return conn->in_end ? 0 : -NET_AGAIN;
    give = conn->in_len - conn->in_taken;
    if (conn->chunk != 0 && give > conn->chunk) give = conn->chunk;
    if (give > cap) give = (uint32_t)cap;
    memcpy(buffer, conn->in + conn->in_taken, give);
    conn->in_taken += give;
    return give;
}

static int64_t sys_send(void *context, int fd, const void *buffer, size_t len) {
    net_conn *conn = conn_of(fd);
    uint64_t room;
    (void)context;
    if (conn == NULL || conn->closed) return -NET_BADF;
    if (conn->reset) return -NET_PIPE;
    room = NET_OUT_BYTES - conn->out_len;
    if (conn->window != 0 && conn->out_len - conn->client_read >= conn->window) room = 0;
    if (conn->window != 0 && room > conn->window - (conn->out_len - conn->client_read)) {
        room = conn->window - (conn->out_len - conn->client_read);
    }
    if (room == 0) return -NET_AGAIN;
    if (len > room) len = (size_t)room;
    memcpy(conn->out + conn->out_len, buffer, len);
    conn->out_len += (uint32_t)len;
    return (int64_t)len;
}

static int64_t sys_close(void *context, int fd) {
    net_conn *conn = conn_of(fd);
    (void)context;
    if (conn == NULL) return -NET_BADF;
    conn->closed = true;
    conn->closed_ms = now_ms();
    return 0;
}

static bool fd_ready(int fd, bool want_write) {
    net_conn *conn = conn_of(fd);
    if (fd == NET_LISTENER_FD) return arrived();
    if (conn == NULL || conn->closed) return true;
    return want_write ? net_writable(conn) : net_readable(conn);
}

static int64_t sleep_until_ready(bool ready, uint32_t timeout_ms) {
    uint64_t now = now_ms();
    if (ready) return 1;
    if (next_arrival < fx_net_count && fx_net[next_arrival].arrive_ms <= now + timeout_ms) {
        simclock_advance(&fx_clock, fx_net[next_arrival].arrive_ms - now);
        return 0;
    }
    simclock_advance(&fx_clock, timeout_ms);
    return 0;
}

static int64_t sys_wait_readable(void *context, const int *fds, size_t count, uint32_t timeout_ms) {
    bool ready = false;
    (void)context;
    for (size_t index = 0; index < count; index++) ready = ready || fd_ready(fds[index], false);
    return sleep_until_ready(ready, timeout_ms);
}

static int64_t sys_wait_fd(void *context, int fd, bool want_write, uint32_t timeout_ms) {
    (void)context;
    return sleep_until_ready(fd_ready(fd, want_write), timeout_ms);
}

static const plis_sys_t net_table = {sys_socket, sys_reuse, sys_bind,  sys_listen,        sys_name,   sys_accept,
                                     sys_recv,   sys_send,  sys_close, sys_wait_readable, sys_wait_fd};

const plis_sys_t *net_sys(void) {
    return &net_table;
}

void net_reset(void) {
    for (uint32_t index = 0; index < fx_net_count; index++) memset(&fx_net[index], 0, sizeof fx_net[index]);
    fx_net_count = 0;
    next_arrival = 0;
}

void net_died(void) {
    for (uint32_t index = 0; index < fx_net_count; index++) {
        if (fx_net[index].accepted && !fx_net[index].closed) fx_net[index].dead = true;
        fx_net[index].closed = fx_net[index].closed || fx_net[index].accepted;
    }
}

net_conn *net_arrive(uint64_t at_ms) {
    net_conn *conn;
    if (fx_net_count >= NET_CONNS) return NULL;
    conn = &fx_net[fx_net_count++];
    memset(conn, 0, sizeof *conn);
    conn->arrive_ms = at_ms;
    return conn;
}

uint32_t net_index(const net_conn *conn) {
    return (uint32_t)(conn - fx_net);
}

void net_give(net_conn *conn, const void *bytes, uint32_t len) {
    uint32_t room = NET_IN_BYTES - conn->in_len;
    uint32_t taken = len < room ? len : room;
    memcpy(conn->in + conn->in_len, bytes, taken);
    conn->in_len += taken;
}

void net_end(net_conn *conn) {
    conn->in_end = true;
}

void net_client_reads(net_conn *conn) {
    conn->client_read = conn->out_len;
}
