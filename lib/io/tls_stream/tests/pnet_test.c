/* The production transport over posix_net: against listeners this test creates on LOOPBACK only (127.0.0.1 and
 * ::1), plus a table derived from the real one with single functions overridden to force the error paths.
 * Nothing here connects to any other address. Public headers only. */
#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/tls_stream/tls_stream.h"

#define WAIT_MS 3000

static pnet_t g_pnet;
static pnet_sys_t g_sys;
static int64_t g_poll_ret;
static int64_t g_poll_timeout;
static int64_t g_send_ret;
static int64_t g_recv_ret;
static int g_poll_calls;
static uint64_t g_now;

static uint64_t now(void)
{
    return pnet_sys_libc.now_ms(NULL);
}

static int listen_on(int family, uint16_t *port)
{
    struct sockaddr_storage ss;
    socklen_t len = family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);
    int fd = socket(family, SOCK_STREAM | SOCK_CLOEXEC, 0);
    memset(&ss, 0, sizeof ss);
    if (fd < 0) {
        return -1;
    }
    if (family == AF_INET) {
        struct sockaddr_in *a = (struct sockaddr_in *) &ss;
        a->sin_family = AF_INET;
        a->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    } else {
        struct sockaddr_in6 *a = (struct sockaddr_in6 *) &ss;
        a->sin6_family = AF_INET6;
        a->sin6_addr = in6addr_loopback;
    }
    if (bind(fd, (struct sockaddr *) &ss, len) != 0 || listen(fd, 4) != 0 ||
        getsockname(fd, (struct sockaddr *) &ss, &len) != 0) {
        (void) close(fd);
        return -1;
    }
    *port = ntohs(family == AF_INET ? ((struct sockaddr_in *) &ss)->sin_port
                                    : ((struct sockaddr_in6 *) &ss)->sin6_port);
    return fd;
}

static bool readable(int fd)
{
    struct pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, WAIT_MS) > 0;
}

static int accept_one(int lfd)
{
    return readable(lfd) ? accept(lfd, NULL, NULL) : -1;
}

static tls_stream_transport_t real_transport(void)
{
    (void) pnet_init_real(&g_pnet);
    return tls_stream_pnet_transport(&g_pnet);
}

/* Connect the real transport to host:port of a fresh listener; returns the accepted fd, or -1. */
static int open_pair(ctest_t *t, tls_stream_transport_t tr, int family, const char *host)
{
    uint16_t port = 0;
    int lfd = listen_on(family, &port);
    int sfd;
    CHECK(t, lfd >= 0);
    if (lfd < 0) {
        return -1;
    }
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr(host), port, now() + WAIT_MS), 0);
    sfd = accept_one(lfd);
    CHECK(t, sfd >= 0);
    (void) close(lfd);
    return sfd;
}

static void t_table_is_complete(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    CHECK(t, tr.ctx == &g_pnet);
    CHECK(t, tr.ops != NULL);
    if (tr.ops == NULL) {
        return;
    }
    CHECK(t, tr.ops->connect != NULL && tr.ops->send != NULL && tr.ops->recv != NULL);
    CHECK(t, tr.ops->wait != NULL && tr.ops->close != NULL);
}

static void t_null_pnet_reports_errors(ctest_t *t)
{
    tls_stream_transport_t tr = tls_stream_pnet_transport(NULL);
    unsigned char b[4] = {0};
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), 9, 0), EINVAL);
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, b, sizeof b), -EINVAL);
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, b, sizeof b), -EINVAL);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 0), EINVAL);
    tr.ops->close(tr.ctx);
}

static void t_connect_argument_errors(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    core_str_t empty = {"x", 0};
    static char big[300];
    core_str_t huge = {big, 256};
    memset(big, 'a', sizeof big);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, empty, 443, 0), EINVAL);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), 0, 0), EINVAL);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, huge, 443, 0), EINVAL);
    CHECK(t, !pnet_is_open(&g_pnet));
}

static void t_connect_with_a_passed_deadline_is_etimedout(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), 9, 1), ETIMEDOUT);
    CHECK(t, !pnet_is_open(&g_pnet));
}

static void t_connect_refused_is_eio(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    (void) close(lfd); /* nothing listens on the port any more */
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), port, now() + WAIT_MS), EIO);
    CHECK(t, !pnet_is_open(&g_pnet));
}

static void t_io_on_a_transport_that_is_not_open(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    unsigned char b[4] = {0};
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, b, sizeof b), -ENOTCONN);
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, b, sizeof b), -ENOTCONN);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 5000), ENOTCONN);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, true, 0), ENOTCONN);
    tr.ops->close(tr.ctx);
    CHECK(t, !pnet_is_open(&g_pnet));
}

static void t_roundtrip_over_v4(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    int sfd = open_pair(t, tr, AF_INET, "127.0.0.1");
    unsigned char rx[8] = {0};
    CHECK(t, pnet_is_open(&g_pnet));
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), 9, 0), EIO); /* already open */
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, "hello", 5), 5);
    CHECK(t, readable(sfd));
    CHECK_EQ_I64(t, read(sfd, rx, sizeof rx), 5);
    CHECK_EQ_MEM(t, rx, 5, "hello", 5);
    CHECK_EQ_I64(t, write(sfd, "abc", 3), 3);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, now() + WAIT_MS), 0);
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, rx, sizeof rx), 3);
    CHECK_EQ_MEM(t, rx, 3, "abc", 3);
    (void) close(sfd);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, now() + WAIT_MS), 0); /* hang-up is readiness */
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, rx, sizeof rx), 0);         /* end of file */
    tr.ops->close(tr.ctx);
    CHECK(t, !pnet_is_open(&g_pnet));
}

static void t_roundtrip_over_v6(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    int sfd = open_pair(t, tr, AF_INET6, "::1");
    unsigned char rx[4] = {0};
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, "xy", 2), 2);
    CHECK(t, readable(sfd));
    CHECK_EQ_I64(t, read(sfd, rx, sizeof rx), 2);
    CHECK_EQ_MEM(t, rx, 2, "xy", 2);
    (void) close(sfd);
    tr.ops->close(tr.ctx);
}

static void t_wait_on_an_idle_connection(ctest_t *t)
{
    tls_stream_transport_t tr = real_transport();
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), port, now() + WAIT_MS), 0);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, now() + 20), ETIMEDOUT); /* poll times out */
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 1), ETIMEDOUT);          /* passed: no poll */
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, true, 0), 0);                   /* writable, no deadline */
    tr.ops->close(tr.ctx);
    (void) close(lfd);
}

static int64_t sys_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms)
{
    (void) ctx;
    (void) fd;
    (void) events;
    g_poll_timeout = timeout_ms;
    g_poll_calls++;
    if (g_poll_ret == -EINTR) {
        return g_poll_calls == 1 ? -EINTR : 1;
    }
    return g_poll_ret;
}

static uint64_t sys_now(void *ctx)
{
    (void) ctx;
    return g_now;
}

static int64_t sys_send(void *ctx, int fd, const void *buf, size_t len)
{
    (void) ctx;
    (void) fd;
    (void) buf;
    (void) len;
    return g_send_ret;
}

static int64_t sys_recv(void *ctx, int fd, void *buf, size_t cap)
{
    (void) ctx;
    (void) fd;
    (void) buf;
    (void) cap;
    return g_recv_ret;
}

/* A transport over the real table with poll, send and recv scripted, connected to a loopback listener. */
static tls_stream_transport_t scripted_transport(ctest_t *t, int *lfd, uint64_t deadline)
{
    tls_stream_transport_t tr;
    uint16_t port = 0;
    g_sys = pnet_sys_libc;
    g_poll_calls = 0;
    (void) pnet_init(&g_pnet, &g_sys, NULL);
    tr = tls_stream_pnet_transport(&g_pnet);
    *lfd = listen_on(AF_INET, &port);
    CHECK(t, *lfd >= 0);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), port, deadline), 0);
    g_sys.poll = sys_poll;
    g_sys.send = sys_send;
    g_sys.now_ms = sys_now;
    g_now = 1000;
    g_sys.recv = sys_recv;
    return tr;
}

static void t_wait_retries_eintr_and_reports_other_errors(ctest_t *t)
{
    int lfd;
    tls_stream_transport_t tr = scripted_transport(t, &lfd, 0);
    g_poll_ret = -EINTR;
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 0), 0);
    CHECK_EQ_I64(t, g_poll_calls, 2);
    g_poll_ret = -EBADF;
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, true, 0), EIO);
    g_poll_ret = 0;
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, true, 0), ETIMEDOUT);
    g_sys.poll = pnet_sys_libc.poll;
    tr.ops->close(tr.ctx);
    (void) close(lfd);
}

static void t_wait_gives_poll_the_time_left(ctest_t *t)
{
    int lfd;
    tls_stream_transport_t tr = scripted_transport(t, &lfd, 0);
    g_poll_ret = 1;
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 0), 0);
    CHECK_EQ_I64(t, g_poll_timeout, -1);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 11000), 0);
    CHECK_EQ_I64(t, g_poll_timeout, 10000);
    g_poll_calls = 0;
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 1000), ETIMEDOUT); /* deadline == now: passed, no poll */
    CHECK_EQ_I64(t, g_poll_calls, 0);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 1001), 0); /* one millisecond left: poll for 1 */
    CHECK_EQ_I64(t, g_poll_timeout, 1);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, 1000u + INT32_MAX - 1u), 0);
    CHECK_EQ_I64(t, g_poll_timeout, INT32_MAX - 1);
    CHECK_EQ_I64(t, tr.ops->wait(tr.ctx, false, UINT64_MAX), 0);
    CHECK_EQ_I64(t, g_poll_timeout, INT32_MAX);
    g_sys.poll = pnet_sys_libc.poll;
    tr.ops->close(tr.ctx);
    (void) close(lfd);
}

static void t_send_and_recv_failures_map_to_errno(ctest_t *t)
{
    int lfd;
    tls_stream_transport_t tr = scripted_transport(t, &lfd, now() + WAIT_MS);
    unsigned char b[4] = {0};
    g_send_ret = -EPIPE;
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, b, sizeof b), -EIO);
    g_recv_ret = -ECONNRESET;
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, b, sizeof b), -EIO);
    g_recv_ret = 2; /* 2 bytes: the count is passed through */
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, b, sizeof b), 2);
    g_recv_ret = -EAGAIN; /* nothing to read until the deadline: nothing consumed, wait() says why */
    g_poll_ret = 0;
    CHECK_EQ_I64(t, tr.ops->recv(tr.ctx, b, sizeof b), -EAGAIN);
    g_send_ret = -EAGAIN; /* full buffer; poll times out: ETIMEDOUT, a prefix may be sent */
    CHECK_EQ_I64(t, tr.ops->send(tr.ctx, b, sizeof b), -ETIMEDOUT);
    g_sys.poll = pnet_sys_libc.poll;
    tr.ops->close(tr.ctx);
    (void) close(lfd);
}

CTEST_SUITE("tls_stream_pnet",
    { "table_is_complete", t_table_is_complete },
    { "null_pnet_reports_errors", t_null_pnet_reports_errors },
    { "connect_argument_errors", t_connect_argument_errors },
    { "connect_with_a_passed_deadline_is_etimedout", t_connect_with_a_passed_deadline_is_etimedout },
    { "connect_refused_is_eio", t_connect_refused_is_eio },
    { "io_on_a_transport_that_is_not_open", t_io_on_a_transport_that_is_not_open },
    { "roundtrip_over_v4", t_roundtrip_over_v4 },
    { "roundtrip_over_v6", t_roundtrip_over_v6 },
    { "wait_on_an_idle_connection", t_wait_on_an_idle_connection },
    { "wait_retries_eintr_and_reports_other_errors", t_wait_retries_eintr_and_reports_other_errors },
    { "wait_gives_poll_the_time_left", t_wait_gives_poll_the_time_left },
    { "send_and_recv_failures_map_to_errno", t_send_and_recv_failures_map_to_errno })
