/* posix_listen: the real libc table and plis_t over LOOPBACK only (127.0.0.1), against clients the test creates
 * in its own process with plain socket calls. Nothing here binds or connects to any other address. Public
 * header only. */
#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"

#define WAIT_MS 3000
#define TRIES 3000

/* A blocking client connected to 127.0.0.1:port; -1 on failure. */
static int client_to(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (const struct sockaddr *)&sa, sizeof sa) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool readable(int fd) {
    struct pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, WAIT_MS) > 0;
}

static void pause_1ms(void) { (void)poll(NULL, 0, 1); }

/* Reads exactly n bytes from a client socket; false on EOS, error or timeout. */
static bool client_read(int fd, unsigned char *b, size_t n) {
    size_t got = 0;
    while (got < n && readable(fd)) {
        ssize_t r = read(fd, b + got, n - got);
        if (r <= 0) {
            return false;
        }
        got += (size_t)r;
    }
    return got == n;
}

/* One plis_recv per try until it is not AGAIN (bounded); returns the last status. */
static plis_rc_t recv_wait(plis_t *p, uint32_t conn, void *buf, size_t cap, size_t *n) {
    plis_rc_t rc = PLIS_AGAIN;
    for (int i = 0; i < TRIES && rc == PLIS_AGAIN; i++) {
        rc = plis_recv(p, conn, buf, cap, n);
        if (rc == PLIS_AGAIN) {
            pause_1ms();
        }
    }
    return rc;
}

static plis_rc_t accept_wait(plis_t *p, uint32_t *conn) {
    plis_rc_t rc = PLIS_AGAIN;
    for (int i = 0; i < TRIES && rc == PLIS_AGAIN; i++) {
        rc = plis_accept(p, conn);
        if (rc == PLIS_AGAIN) {
            pause_1ms();
        }
    }
    return rc;
}

/* A real listener in *p on port *port; true on success. */
static bool listen_real(ctest_t *t, plis_t *p, uint16_t *port) {
    CHECK(t, plis_init_real(p));
    plis_rc_t rc = plis_listen(p, port);
    CHECK_EQ_I64(t, rc, PLIS_OK);
    CHECK(t, rc != PLIS_OK || *port != 0);
    return rc == PLIS_OK && *port != 0;
}

static void t_real_table_primitives(ctest_t *t) {
    const plis_sys_t *s = &plis_sys_libc;
    int64_t fd = s->socket(NULL);
    CHECK(t, fd >= 0);
    if (fd < 0) {
        return;
    }
    CHECK(t, (fcntl((int)fd, F_GETFL) & O_NONBLOCK) != 0);
    CHECK(t, (fcntl((int)fd, F_GETFD) & FD_CLOEXEC) != 0);
    CHECK_EQ_I64(t, s->reuse_addr(NULL, (int)fd), 0);
    int reuse = 0;
    socklen_t rlen = sizeof reuse;
    CHECK_EQ_I64(t, getsockopt((int)fd, SOL_SOCKET, SO_REUSEADDR, &reuse, &rlen), 0);
    CHECK(t, reuse != 0);
    static const uint8_t lo[4] = {127, 0, 0, 1};
    CHECK_EQ_I64(t, s->bind(NULL, (int)fd, lo, 0), 0);
    CHECK_EQ_I64(t, s->listen(NULL, (int)fd, PLIS_BACKLOG), 0);
    uint16_t port = 0;
    CHECK_EQ_I64(t, s->getsockname(NULL, (int)fd, &port), 0);
    CHECK(t, port != 0);
    struct sockaddr_in sa;
    socklen_t len = sizeof sa;
    CHECK_EQ_I64(t, getsockname((int)fd, (struct sockaddr *)&sa, &len), 0);
    CHECK_EQ_U64(t, ntohl(sa.sin_addr.s_addr), INADDR_LOOPBACK); /* 127.0.0.1 exactly */
    CHECK_EQ_U64(t, ntohs(sa.sin_port), port);
    CHECK_EQ_I64(t, s->accept(NULL, (int)fd), -EAGAIN); /* nothing waits */
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    int64_t a = s->accept(NULL, (int)fd);
    CHECK(t, a >= 0);
    if (a >= 0) {
        CHECK(t, (fcntl((int)a, F_GETFL) & O_NONBLOCK) != 0);
        CHECK(t, (fcntl((int)a, F_GETFD) & FD_CLOEXEC) != 0);
        unsigned char b[8];
        CHECK_EQ_I64(t, s->recv(NULL, (int)a, b, sizeof b), -EAGAIN);
        CHECK_EQ_I64(t, s->send(NULL, (int)a, "hi", 2), 2);
        CHECK(t, client_read(cl, b, 2));
        CHECK_EQ_MEM(t, b, 2, "hi", 2);
        close(cl);
        cl = -1;
        int64_t r = -EAGAIN;
        for (int i = 0; i < TRIES && r == -EAGAIN; i++) {
            r = s->recv(NULL, (int)a, b, sizeof b);
            pause_1ms();
        }
        CHECK_EQ_I64(t, r, 0); /* end of stream */
        CHECK_EQ_I64(t, s->close(NULL, (int)a), 0);
        CHECK(t, s->close(NULL, (int)a) < 0);
    }
    if (cl >= 0) {
        close(cl);
    }
    CHECK_EQ_I64(t, s->close(NULL, (int)fd), 0);
    CHECK(t, s->close(NULL, -1) < 0);
    CHECK(t, s->send(NULL, -1, "a", 1) < 0);
    CHECK(t, s->recv(NULL, -1, &port, 1) < 0);
    CHECK(t, s->accept(NULL, -1) < 0);
}

static void t_real_bind_honours_the_port(ctest_t *t) {
    const plis_sys_t *s = &plis_sys_libc;
    static const uint8_t lo[4] = {127, 0, 0, 1};
    int64_t f1 = s->socket(NULL);
    CHECK(t, f1 >= 0);
    uint16_t port = 0;
    CHECK_EQ_I64(t, s->bind(NULL, (int)f1, lo, 0), 0);
    CHECK_EQ_I64(t, s->getsockname(NULL, (int)f1, &port), 0);
    CHECK_EQ_I64(t, s->close(NULL, (int)f1), 0);
    int64_t f2 = s->socket(NULL); /* the same port, asked for by number (host order) */
    CHECK(t, f2 >= 0);
    CHECK_EQ_I64(t, s->bind(NULL, (int)f2, lo, port), 0);
    uint16_t again = 0;
    CHECK_EQ_I64(t, s->getsockname(NULL, (int)f2, &again), 0);
    CHECK_EQ_U64(t, again, port);
    int64_t f3 = s->socket(NULL); /* control: a second bind to a taken port fails */
    CHECK(t, f3 >= 0);
    CHECK(t, s->listen(NULL, (int)f2, PLIS_BACKLOG) == 0);
    CHECK(t, s->bind(NULL, (int)f3, lo, port) < 0);
    CHECK_EQ_I64(t, s->close(NULL, (int)f3), 0);
    CHECK_EQ_I64(t, s->close(NULL, (int)f2), 0);
}

static void t_real_listen_announces_a_loopback_port(ctest_t *t) {
    plis_t a;
    plis_t b;
    uint16_t pa = 0;
    uint16_t pb = 0;
    if (!listen_real(t, &a, &pa) || !listen_real(t, &b, &pb)) {
        return;
    }
    CHECK(t, plis_is_listening(&a) && plis_is_listening(&b));
    CHECK(t, pa != pb); /* two listeners, two kernel-picked ports */
    uint32_t c = 77;
    CHECK_EQ_I64(t, plis_accept(&a, &c), PLIS_AGAIN); /* returns at once: the listener does not block */
    CHECK_EQ_U64(t, c, 77);
    int cl = client_to(pa); /* the announced port really is the listener's */
    CHECK(t, cl >= 0);
    CHECK_EQ_I64(t, plis_accept(&b, &c), PLIS_AGAIN); /* and not the other one's */
    CHECK_EQ_I64(t, plis_accept(&a, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&a), PLIS_OK);
    CHECK_EQ_I64(t, plis_close(&b), PLIS_OK);
}

static void t_real_accept_again_then_ok(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    uint32_t c = 77;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_AGAIN);
    CHECK_EQ_U64(t, c, 77);
    CHECK(t, !plis_conn_open(&p, 0));
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    CHECK(t, plis_conn_open(&p, 0));
    unsigned char b[4];
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, 0, b, sizeof b, &n), PLIS_AGAIN); /* connected, nothing sent yet */
    CHECK_EQ_U64(t, n, 99);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_request_reply_round_trip(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    CHECK_EQ_I64(t, write(cl, "tree\n", 5), 5);
    unsigned char b[16];
    size_t got = 0;
    size_t n = 0;
    while (got < 5) {
        plis_rc_t rc = recv_wait(&p, c, b + got, sizeof b - got, &n);
        CHECK_EQ_I64(t, rc, PLIS_OK);
        if (rc != PLIS_OK || n == 0) {
            break;
        }
        got += n;
    }
    CHECK_EQ_MEM(t, b, got, "tree\n", 5);
    size_t sent = 0;
    CHECK_EQ_I64(t, plis_send(&p, c, "reply", 5, &sent), PLIS_OK);
    CHECK(t, sent >= 1 && sent <= 5);
    CHECK(t, client_read(cl, b, sent));
    CHECK_EQ_MEM(t, b, sent, "reply", sent);
    CHECK_EQ_I64(t, plis_close_conn(&p, c), PLIS_OK);
    CHECK(t, !plis_conn_open(&p, c));
    CHECK(t, readable(cl)); /* the client sees the server finish */
    CHECK_EQ_I64(t, read(cl, b, 1), 0);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_peer_close_is_end_of_stream(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    close(cl);
    unsigned char b[4];
    size_t n = 99;
    CHECK_EQ_I64(t, recv_wait(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 0);
    n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, c, b, sizeof b, &n), PLIS_OK); /* the end of stream stays */
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, plis_conn_open(&p, c));
    CHECK_EQ_I64(t, plis_close_conn(&p, c), PLIS_OK);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_send_to_a_gone_peer_is_net_without_a_signal(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    size_t n = 0;
    CHECK_EQ_I64(t, plis_send(&p, c, "x", 1, &n), PLIS_OK); /* control: a live peer takes it */
    CHECK_EQ_U64(t, n, 1);
    close(cl);
    plis_rc_t rc = PLIS_OK;
    for (int i = 0; i < TRIES && rc == PLIS_OK; i++) { /* the first sends may be taken; the reset comes back */
        rc = plis_send(&p, c, "x", 1, &n);
        pause_1ms();
    }
    CHECK_EQ_I64(t, rc, PLIS_NET); /* reaching this line at all means no SIGPIPE killed the test */
    for (int i = 0; i < 3; i++) { /* a broken pipe (EPIPE) would raise SIGPIPE without MSG_NOSIGNAL */
        n = 99;
        CHECK_EQ_I64(t, plis_send(&p, c, "x", 1, &n), PLIS_NET);
        CHECK_EQ_U64(t, n, 99);
    }
    CHECK(t, plis_conn_open(&p, c));
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_four_connections_then_a_full_table(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl[PLIS_MAX_CONN + 1u];
    uint32_t c = 77;
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        cl[i] = client_to(port);
        CHECK(t, cl[i] >= 0);
        CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
        CHECK_EQ_U64(t, c, i);
    }
    cl[PLIS_MAX_CONN] = client_to(port); /* the fifth waits in the OS backlog */
    CHECK(t, cl[PLIS_MAX_CONN] >= 0);
    c = 77;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_AGAIN); /* full: the fifth stays queued */
    CHECK_EQ_U64(t, c, 77);
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) { /* each handle is its own connection */
        unsigned char one = (unsigned char)('a' + i);
        unsigned char b[4];
        size_t n = 0;
        CHECK_EQ_I64(t, write(cl[i], &one, 1), 1);
        CHECK_EQ_I64(t, recv_wait(&p, i, b, sizeof b, &n), PLIS_OK);
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, b[0], one);
    }
    CHECK_EQ_I64(t, plis_close_conn(&p, 2), PLIS_OK);
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK); /* the queued fifth takes the freed slot */
    CHECK_EQ_U64(t, c, 2);
    for (uint32_t i = 0; i <= PLIS_MAX_CONN; i++) {
        close(cl[i]);
    }
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_close_closes_everything_and_relistens(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl[2];
    uint32_t c = 77;
    for (int i = 0; i < 2; i++) {
        cl[i] = client_to(port);
        CHECK(t, cl[i] >= 0);
        CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    }
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    CHECK(t, !plis_is_listening(&p));
    CHECK(t, !plis_conn_open(&p, 0) && !plis_conn_open(&p, 1));
    unsigned char b[1];
    for (int i = 0; i < 2; i++) { /* each accepted peer sees the end of the stream */
        CHECK(t, readable(cl[i]));
        CHECK_EQ_I64(t, read(cl[i], b, 1), 0);
        close(cl[i]);
    }
    CHECK_EQ_I64(t, client_to(port), -1); /* nobody listens on the old port now */
    uint16_t port2 = 0;
    CHECK_EQ_I64(t, plis_listen(&p, &port2), PLIS_OK);
    CHECK(t, port2 != 0);
    int c2 = client_to(port2);
    CHECK(t, c2 >= 0);
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    close(c2);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_wait_times_out_without_a_client(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    CHECK(t, plis_wait(&p, 0) != PLIS_OK);
    CHECK(t, plis_wait(&p, 50) != PLIS_OK);
    CHECK_EQ_I64(t, plis_wait(&p, 50), PLIS_AGAIN);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    CHECK_EQ_I64(t, plis_wait(&p, 1), PLIS_ARG);
}

static void t_real_wait_sees_a_connection_then_bytes_then_the_close(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int cl = client_to(port);
    CHECK(t, cl >= 0);
    CHECK_EQ_I64(t, plis_wait(&p, WAIT_MS), PLIS_OK);
    uint32_t c = 77;
    CHECK_EQ_I64(t, plis_accept(&p, &c), PLIS_OK);
    CHECK_EQ_U64(t, c, 0);
    CHECK_EQ_I64(t, plis_wait(&p, 20), PLIS_AGAIN); /* nothing new: no connection waits, no bytes */
    CHECK_EQ_I64(t, write(cl, "hello", 5), 5);
    CHECK_EQ_I64(t, plis_wait(&p, WAIT_MS), PLIS_OK);
    unsigned char b[16];
    size_t n = 0;
    CHECK_EQ_I64(t, plis_recv(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, b, 5, "hello", 5);
    CHECK_EQ_I64(t, plis_wait(&p, 20), PLIS_AGAIN);
    close(cl);
    CHECK_EQ_I64(t, plis_wait(&p, WAIT_MS), PLIS_OK);
    n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 0); /* end of stream */
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

CTEST_SUITE("posix_listen_real",
    {"real_table_primitives", t_real_table_primitives},
    {"real_bind_honours_the_port", t_real_bind_honours_the_port},
    {"real_listen_announces_a_loopback_port", t_real_listen_announces_a_loopback_port},
    {"real_accept_again_then_ok", t_real_accept_again_then_ok},
    {"real_request_reply_round_trip", t_real_request_reply_round_trip},
    {"real_peer_close_is_end_of_stream", t_real_peer_close_is_end_of_stream},
    {"real_send_to_a_gone_peer_is_net_without_a_signal", t_real_send_to_a_gone_peer_is_net_without_a_signal},
    {"real_four_connections_then_a_full_table", t_real_four_connections_then_a_full_table},
    {"real_close_closes_everything_and_relistens", t_real_close_closes_everything_and_relistens},
    {"real_wait_times_out_without_a_client", t_real_wait_times_out_without_a_client},
    {"real_wait_sees_a_connection_then_bytes_then_the_close", t_real_wait_sees_a_connection_then_bytes_then_the_close})
