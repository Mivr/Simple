/* posix_listen: a fixed bind port over the real libc table, on LOOPBACK only (127.0.0.1), against clients the
 * test creates in its own process. Public header only. */
#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"

#define WAIT_MS 3000
#define TRIES 3000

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

static bool client_read(int fd, unsigned char *b, size_t n) {
    size_t got = 0;
    struct pollfd pf = {fd, POLLIN, 0};
    while (got < n && poll(&pf, 1, WAIT_MS) > 0) {
        ssize_t r = read(fd, b + got, n - got);
        if (r <= 0) {
            return false;
        }
        got += (size_t)r;
    }
    return got == n;
}

static plis_rc_t accept_wait(plis_t *p, uint32_t *conn) {
    plis_rc_t rc = PLIS_AGAIN;
    for (int i = 0; i < TRIES && rc == PLIS_AGAIN; i++) {
        rc = plis_accept(p, conn);
        if (rc == PLIS_AGAIN) {
            (void)poll(NULL, 0, 1);
        }
    }
    return rc;
}

static plis_rc_t recv_wait(plis_t *p, uint32_t conn, void *buf, size_t cap, size_t *n) {
    plis_rc_t rc = PLIS_AGAIN;
    for (int i = 0; i < TRIES && rc == PLIS_AGAIN; i++) {
        rc = plis_recv(p, conn, buf, cap, n);
        if (rc == PLIS_AGAIN) {
            (void)poll(NULL, 0, 1);
        }
    }
    return rc;
}

/* A free port number: a listener on a kernel-picked port, closed again. 0 on failure. */
static uint16_t free_port(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    CHECK(t, plis_init_real(&p));
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
    return port;
}

static void t_port_in_use_with_real_sockets(ctest_t *t) {
    plis_t a;
    plis_t b;
    uint16_t pa = 0;
    CHECK(t, plis_init_real(&a) && plis_init_real(&b));
    CHECK_EQ_I64(t, plis_listen(&a, &pa), PLIS_OK);
    CHECK(t, pa != 0);
    uint16_t pb = pa;
    CHECK_EQ_I64(t, plis_listen(&b, &pb), PLIS_INUSE); /* SO_REUSEADDR does not share a listening port */
    CHECK_EQ_U64(t, pb, pa);
    CHECK(t, !plis_is_listening(&b));
    CHECK(t, plis_is_listening(&a)); /* the first listener is unharmed */
    int cl = client_to(pa);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&a, &c), PLIS_OK);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&a), PLIS_OK);
    pb = pa; /* the failed object is reusable once the port is free */
    CHECK_EQ_I64(t, plis_listen(&b, &pb), PLIS_OK);
    CHECK_EQ_U64(t, pb, pa);
    CHECK_EQ_I64(t, plis_close(&b), PLIS_OK);
}

static void t_fixed_port_with_real_sockets(ctest_t *t) {
    uint16_t want = free_port(t);
    CHECK(t, want != 0);
    plis_t p;
    CHECK(t, plis_init_real(&p));
    uint16_t port = want;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, want);
    int cl = client_to(want);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    CHECK_EQ_I64(t, write(cl, "ping", 4), 4);
    unsigned char b[8];
    size_t n = 0;
    CHECK_EQ_I64(t, recv_wait(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_MEM(t, b, 4, "ping", 4);
    size_t sent = 0;
    CHECK_EQ_I64(t, plis_send(&p, c, "pong", 4, &sent), PLIS_OK);
    CHECK_EQ_U64(t, sent, 4);
    CHECK(t, client_read(cl, b, 4));
    CHECK_EQ_MEM(t, b, 4, "pong", 4);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_relisten_on_the_same_port_after_a_served_connection(ctest_t *t) {
    uint16_t want = free_port(t);
    CHECK(t, want != 0);
    plis_t p;
    CHECK(t, plis_init_real(&p));
    uint16_t port = want;
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    int cl = client_to(want);
    CHECK(t, cl >= 0);
    uint32_t c = 77;
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    CHECK_EQ_I64(t, write(cl, "x", 1), 1);
    unsigned char b[2];
    size_t n = 0;
    CHECK_EQ_I64(t, recv_wait(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK); /* the server closes first: its side goes to TIME_WAIT */
    CHECK_EQ_I64(t, read(cl, b, 1), 0);
    close(cl);
    port = want; /* SO_REUSEADDR: the restarted server binds the same port at once */
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    CHECK_EQ_U64(t, port, want);
    int c2 = client_to(want);
    CHECK(t, c2 >= 0);
    CHECK_EQ_I64(t, accept_wait(&p, &c), PLIS_OK);
    close(c2);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

CTEST_SUITE("posix_listen_fixed",
    {"port_in_use_with_real_sockets", t_port_in_use_with_real_sockets},
    {"fixed_port_with_real_sockets", t_fixed_port_with_real_sockets},
    {"relisten_on_the_same_port_after_a_served_connection", t_relisten_on_the_same_port_after_a_served_connection})
