/* posix_listen: plis_wait_conn over the real libc table on LOOPBACK only (127.0.0.1), against clients the test
 * creates in its own process with plain socket calls. Public header only. */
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

static bool listen_real(ctest_t *t, plis_t *p, uint16_t *port) {
    CHECK(t, plis_init_real(p));
    plis_rc_t rc = plis_listen(p, port);
    CHECK_EQ_I64(t, rc, PLIS_OK);
    return rc == PLIS_OK && *port != 0;
}

static bool accepted_client(ctest_t *t, plis_t *p, uint16_t port, int *cl, uint32_t *conn) {
    *cl = client_to(port);
    CHECK(t, *cl >= 0);
    *conn = 99;
    return *cl >= 0 && accept_wait(p, conn) == PLIS_OK;
}

static void t_real_readable_times_out_while_a_second_client_waits_on_the_listener(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    if (!listen_real(t, &p, &port)) {
        return;
    }
    int first = -1;
    uint32_t c = 0;
    if (!accepted_client(t, &p, port, &first, &c)) {
        return;
    }
    int second = client_to(port);
    CHECK(t, second >= 0);
    CHECK_EQ_I64(t, plis_wait(&p, WAIT_MS), PLIS_OK); /* the queued client makes the listener ready */
    for (int i = 0; i < 3; i++) {
        CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_READABLE, 30), PLIS_AGAIN);
    }
    uint32_t c2 = 99;
    CHECK_EQ_I64(t, plis_accept(&p, &c2), PLIS_OK); /* the second client was never lost */
    CHECK_EQ_U64(t, c2, 1);
    close(first);
    close(second);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_readable_after_the_client_sends(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    int cl = -1;
    uint32_t c = 0;
    if (!listen_real(t, &p, &port) || !accepted_client(t, &p, port, &cl, &c)) {
        return;
    }
    CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_READABLE, 20), PLIS_AGAIN);
    CHECK_EQ_I64(t, write(cl, "hello", 5), 5);
    CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_READABLE, WAIT_MS), PLIS_OK);
    unsigned char b[16];
    size_t n = 0;
    CHECK_EQ_I64(t, plis_recv(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_MEM(t, b, 5, "hello", 5);
    CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_READABLE, 20), PLIS_AGAIN);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_writable_on_a_fresh_connection(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    int cl = -1;
    uint32_t c = 0;
    if (!listen_real(t, &p, &port) || !accepted_client(t, &p, port, &cl, &c)) {
        return;
    }
    CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_WRITABLE, WAIT_MS), PLIS_OK);
    size_t n = 0;
    CHECK_EQ_I64(t, plis_send(&p, c, "x", 1, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 1);
    close(cl);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_readable_after_the_client_closes_and_recv_says_end_of_stream(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    int cl = -1;
    uint32_t c = 0;
    if (!listen_real(t, &p, &port) || !accepted_client(t, &p, port, &cl, &c)) {
        return;
    }
    close(cl);
    CHECK_EQ_I64(t, plis_wait_conn(&p, c, PLIS_READABLE, WAIT_MS), PLIS_OK);
    unsigned char b[16];
    size_t n = 99;
    CHECK_EQ_I64(t, plis_recv(&p, c, b, sizeof b, &n), PLIS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static void t_real_wait_conn_on_a_bad_fd_is_net(ctest_t *t) {
    const plis_sys_t *s = &plis_sys_libc;
    CHECK_EQ_I64(t, s->wait_fd(NULL, 1000000, false, 0), -EBADF);
    CHECK_EQ_I64(t, s->wait_fd(NULL, 1000000, true, 0), -EBADF);
}

CTEST_SUITE("posix_listen_waitconn_real",
    {"readable_times_out_with_a_second_client_on_the_listener",
     t_real_readable_times_out_while_a_second_client_waits_on_the_listener},
    {"readable_after_the_client_sends", t_real_readable_after_the_client_sends},
    {"writable_on_a_fresh_connection", t_real_writable_on_a_fresh_connection},
    {"readable_after_the_client_closes_then_end_of_stream",
     t_real_readable_after_the_client_closes_and_recv_says_end_of_stream},
    {"wait_fd_on_a_bad_fd_is_ebadf", t_real_wait_conn_on_a_bad_fd_is_net})
