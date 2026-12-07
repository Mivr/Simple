#include <errno.h>
#include <string.h>

#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

enum { DNS_MAX = 12, FD_MAX = 64, INBOX_MAX = 65536, REQ_MAX = 16384, PUMP_CHUNK = 8192, CHURN_ROUNDS = 256 };

typedef struct dns_entry_t {
    char host[HTTPSX_HOST_MAX];
    size_t len;
    uint8_t octets[4];
    size_t n;
} dns_entry_t;

typedef struct net_t {
    uint64_t now;
    dns_entry_t dns[DNS_MAX];
    size_t n_dns;
    kit_conn_t how[KIT_ADDRS];
    kit_identity_t id[KIT_ADDRS];
    uint32_t lookups;
    uint8_t attempt[KIT_ATTEMPTS];
    uint32_t n_attempts;
    bool open[FD_MAX];
    int next_fd;
    uint8_t octet;
    bool connecting;
    bool stall_writes;
    bool stall_all;
    const char *answer;
    size_t answer_len;
    kit_end_t end;
    unsigned char inbox[INBOX_MAX];
    size_t in_len;
    size_t in_pos;
    char req[REQ_MAX];
    size_t req_len;
    bool answering;
    size_t sent;
    bool ended;
} net_t;

static net_t g;
static unsigned char g_tmp[4096];

void kit_net_reset(void)
{
    tls_peer_stop();
    memset(&g, 0, sizeof g);
    g.now = KIT_T0;
    g.next_fd = 3;
}

static dns_entry_t *dns_slot(core_str_t host)
{
    size_t i;
    for (i = 0; i < g.n_dns; i++) {
        if (g.dns[i].len == host.len && memcmp(g.dns[i].host, host.ptr, host.len) == 0) {
            return &g.dns[i];
        }
    }
    return &g.dns[g.n_dns++];
}

void kit_dns(core_str_t host, const uint8_t *octets, size_t n)
{
    dns_entry_t *d = dns_slot(host);
    memcpy(d->host, host.ptr, host.len);
    d->len = host.len;
    memcpy(d->octets, octets, n);
    d->n = n;
}

void kit_addr(uint8_t octet, kit_conn_t how, kit_identity_t identity)
{
    g.how[octet] = how;
    g.id[octet] = identity;
}

void kit_answer(const char *bytes, size_t len, kit_end_t end)
{
    g.answer = bytes;
    g.answer_len = len;
    g.end = end;
}

void kit_stall_writes(void)
{
    g.stall_writes = true;
}

void kit_stall_every_write(void)
{
    g.stall_all = true;
}

uint64_t kit_now(void)
{
    return g.now;
}

uint32_t kit_lookups(void)
{
    return g.lookups;
}

uint32_t kit_attempts(void)
{
    return g.n_attempts;
}

uint8_t kit_attempt(uint32_t i)
{
    return i < g.n_attempts ? g.attempt[i] : 0u;
}

uint32_t kit_open_fds(void)
{
    uint32_t n = 0;
    int fd;
    for (fd = 0; fd < FD_MAX; fd++) {
        n += g.open[fd] ? 1u : 0u;
    }
    return n;
}

const char *kit_request(size_t *len)
{
    *len = g.req_len;
    return g.req;
}

bool kit_peer_got_close_notify(void)
{
    return tls_peer_client_closed() == 1;
}

static const dns_entry_t *dns_find(const char *host)
{
    size_t i;
    size_t len = strlen(host);
    for (i = 0; i < g.n_dns; i++) {
        if (g.dns[i].len == len && memcmp(g.dns[i].host, host, len) == 0) {
            return &g.dns[i];
        }
    }
    return NULL;
}

static int64_t net_resolve(void *ctx, const char *host, pnet_addr_t *out, size_t cap, size_t *n)
{
    const dns_entry_t *d = dns_find(host);
    size_t i;
    (void) ctx;
    g.lookups++;
    if (d == NULL || d->n > cap) {
        return -ENOENT;
    }
    for (i = 0; i < d->n; i++) {
        memset(&out[i], 0, sizeof out[i]);
        out[i].family = PNET_V4;
        out[i].ip[0] = 10;
        out[i].ip[3] = d->octets[i];
    }
    *n = d->n;
    return 0;
}

static int64_t net_socket(void *ctx, uint8_t family)
{
    (void) ctx;
    if (family != PNET_V4 || g.next_fd >= FD_MAX) {
        return -EMFILE;
    }
    g.open[g.next_fd] = true;
    return g.next_fd++;
}

static tls_peer_identity_t peer_identity(kit_identity_t id)
{
    switch (id) {
    case KIT_ID_WRONG_HOST:
        return TLS_PEER_WRONG_HOST;
    case KIT_ID_UNKNOWN_CA:
        return TLS_PEER_UNKNOWN_CA;
    default:
        return TLS_PEER_EC_VALID;
    }
}

static void connection_start(uint8_t octet)
{
    g.octet = octet;
    g.in_len = 0;
    g.in_pos = 0;
    g.req_len = 0;
    g.answering = false;
    g.sent = 0;
    g.ended = false;
    (void) tls_peer_start(peer_identity(g.id[octet]), TLS_PEER_BOTH_VERSIONS);
}

static int64_t net_connect(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port)
{
    uint8_t octet = addr->ip[3];
    (void) ctx;
    (void) fd;
    if (g.n_attempts < KIT_ATTEMPTS) {
        g.attempt[g.n_attempts++] = octet;
    }
    if (octet >= KIT_ADDRS || port != HTTPSX_PORT || g.how[octet] == KIT_REFUSE) {
        return -ECONNREFUSED;
    }
    g.octet = octet;
    g.connecting = true;
    if (g.how[octet] == KIT_STALL) {
        return -EINPROGRESS;
    }
    connection_start(octet);
    if (g.how[octet] == KIT_ACCEPT_AT_ONCE) {
        g.connecting = false;
        return 0;
    }
    return -EINPROGRESS;
}

static int64_t net_so_error(void *ctx, int fd)
{
    (void) ctx;
    (void) fd;
    g.connecting = false;
    return 0;
}

static void inbox_push(const unsigned char *p, size_t n)
{
    if (g.in_len + n <= INBOX_MAX) {
        memcpy(g.inbox + g.in_len, p, n);
        g.in_len += n;
    }
}

static size_t drain_out(void)
{
    size_t total = 0;
    size_t n = tls_peer_take(g_tmp, sizeof g_tmp);
    while (n > 0) {
        inbox_push(g_tmp, n);
        total += n;
        n = tls_peer_take(g_tmp, sizeof g_tmp);
    }
    return total;
}

static size_t drain_rx(void)
{
    size_t total = 0;
    size_t n = tls_peer_received(g_tmp, sizeof g_tmp);
    while (n > 0 && g.req_len + n <= REQ_MAX) {
        memcpy(g.req + g.req_len, g_tmp, n);
        g.req_len += n;
        total += n;
        n = tls_peer_received(g_tmp, sizeof g_tmp);
    }
    return total;
}

static size_t declared_body(core_str_t head)
{
    static const core_str_t name = {"\r\nContent-Length: ", 18u};
    size_t at = core_str_find(head, name);
    size_t v = 0;
    size_t i;
    if (at == CORE_NPOS) {
        return 0;
    }
    for (i = at + name.len; i < head.len && head.ptr[i] >= '0' && head.ptr[i] <= '9'; i++) {
        v = v * 10u + (size_t) (head.ptr[i] - '0');
    }
    return v;
}

static void check_request_complete(void)
{
    static const core_str_t blank = {"\r\n\r\n", 4u};
    core_str_t all = {g.req, g.req_len};
    size_t at = core_str_find(all, blank);
    core_str_t head = {g.req, at};
    if (at != CORE_NPOS && g.req_len >= at + blank.len + declared_body(head)) {
        g.answering = true;
    }
}

static void churn(void)
{
    int rounds;
    size_t progress = 1;
    for (rounds = 0; rounds < CHURN_ROUNDS && progress > 0; rounds++) {
        (void) tls_peer_step();
        progress = drain_out() + drain_rx();
    }
    check_request_complete();
}

static bool writes_stalled(void)
{
    return g.stall_all || (g.stall_writes && tls_peer_established() == 1);
}

static void pump(void)
{
    size_t chunk;
    if (g.in_pos < g.in_len || !g.answering) {
        return;
    }
    g.in_len = 0;
    g.in_pos = 0;
    if (g.sent < g.answer_len) {
        chunk = g.answer_len - g.sent < PUMP_CHUNK ? g.answer_len - g.sent : PUMP_CHUNK;
        (void) tls_peer_send((const unsigned char *) g.answer + g.sent, chunk);
        g.sent += chunk;
        (void) drain_out();
    } else if (!g.ended) {
        g.ended = true;
        if (g.end == KIT_END_CLOSE_NOTIFY) {
            (void) tls_peer_close_notify();
            (void) drain_out();
        }
    }
}

static bool stream_over(void)
{
    return g.answering && g.sent == g.answer_len && g.ended && g.end != KIT_END_HANG;
}

static bool readable(void)
{
    pump();
    return g.in_pos < g.in_len || stream_over();
}

static bool writable(void)
{
    return !(g.connecting && g.how[g.octet] == KIT_STALL) && !writes_stalled();
}

static int64_t net_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms)
{
    bool ready = events == PNET_POLL_IN ? readable() : writable();
    (void) ctx;
    (void) fd;
    if (!ready) {
        if (timeout_ms < 0) {
            return -EIO;
        }
        g.now += (uint64_t) timeout_ms;
        return 0;
    }
    if (events == PNET_POLL_OUT && g.connecting && g.how[g.octet] == KIT_SLOW) {
        g.now += KIT_SLOW_MS;
    }
    return 1;
}

static int64_t net_send(void *ctx, int fd, const void *buf, size_t len)
{
    (void) ctx;
    (void) fd;
    if (g.how[g.octet] == KIT_MUTE) {
        return (int64_t) len;
    }
    if (writes_stalled()) {
        return -EAGAIN;
    }
    if (tls_peer_put(buf, len) != 0) {
        return -EIO;
    }
    churn();
    return (int64_t) len;
}

static int64_t net_recv(void *ctx, int fd, void *buf, size_t cap)
{
    size_t n;
    (void) ctx;
    (void) fd;
    pump();
    if (g.in_pos == g.in_len) {
        return stream_over() ? 0 : -EAGAIN;
    }
    n = g.in_len - g.in_pos < cap ? g.in_len - g.in_pos : cap;
    memcpy(buf, g.inbox + g.in_pos, n);
    g.in_pos += n;
    return (int64_t) n;
}

static int64_t net_close(void *ctx, int fd)
{
    (void) ctx;
    if (fd >= 0 && fd < FD_MAX) {
        g.open[fd] = false;
    }
    return 0;
}

static uint64_t net_now(void *ctx)
{
    (void) ctx;
    return g.now;
}

static const pnet_sys_t k_net = {net_resolve, net_socket, net_connect, net_so_error, net_poll,
                                 net_send,    net_recv,   net_close,   net_now};

const pnet_sys_t *kit_net(void)
{
    return &k_net;
}
