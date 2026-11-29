/* posix_net: the real libc table over LOOPBACK only (127.0.0.1 and ::1), against listeners the test creates in
 * its own process. Nothing here connects to any other address. Public header only. */
#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"

#define WAIT_MS 3000
#define BIG (1u << 20)

static pnet_t P;
static unsigned char g_big[BIG];
static unsigned char g_rx[4096];

static uint64_t now(void) { return pnet_sys_libc.now_ms(NULL); }

/* A listening loopback socket on an ephemeral port; -1 on failure. */
static int listen_on(int family, uint16_t *port) {
    int fd = socket(family, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return -1;
    }
    struct sockaddr_storage ss;
    socklen_t len;
    memset(&ss, 0, sizeof ss);
    if (family == AF_INET) {
        struct sockaddr_in *a = (struct sockaddr_in *)&ss;
        a->sin_family = AF_INET;
        a->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        len = sizeof *a;
    } else {
        struct sockaddr_in6 *a = (struct sockaddr_in6 *)&ss;
        a->sin6_family = AF_INET6;
        a->sin6_addr = in6addr_loopback;
        len = sizeof *a;
    }
    if (bind(fd, (struct sockaddr *)&ss, len) != 0 || listen(fd, 4) != 0 ||
        getsockname(fd, (struct sockaddr *)&ss, &len) != 0) {
        close(fd);
        return -1;
    }
    *port = ntohs(family == AF_INET ? ((struct sockaddr_in *)&ss)->sin_port : ((struct sockaddr_in6 *)&ss)->sin6_port);
    return fd;
}

static bool readable(int fd, int ms) {
    struct pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, ms) > 0;
}

static int accept_one(int lfd) { return readable(lfd, WAIT_MS) ? accept(lfd, NULL, NULL) : -1; }

static bool read_exact(int fd, unsigned char *b, size_t n) {
    size_t got = 0;
    while (got < n && readable(fd, WAIT_MS)) {
        ssize_t r = read(fd, b + got, n - got);
        if (r <= 0) {
            return false;
        }
        got += (size_t)r;
    }
    return got == n;
}

/* Connect P to host:port on a fresh listener's socket; returns the accepted fd or -1. */
static int connect_pair(ctest_t *t, int lfd, const char *host, uint16_t port) {
    CHECK(t, pnet_init_real(&P));
    pnet_rc_t rc = pnet_connect(&P, core_str_from_cstr(host), port, now() + WAIT_MS);
    CHECK_EQ_I64(t, rc, PNET_OK);
    if (rc != PNET_OK) {
        return -1;
    }
    int sfd = accept_one(lfd);
    CHECK(t, sfd >= 0);
    return sfd;
}

static void t_real_table_primitives(ctest_t *t) {
    const pnet_sys_t *s = &pnet_sys_libc;
    CHECK(t, s->resolve && s->socket && s->connect && s->so_error && s->poll && s->send && s->recv && s->close &&
                 s->now_ms);
    uint64_t a = s->now_ms(NULL);
    uint64_t b = s->now_ms(NULL);
    CHECK(t, a >= 1 && b >= a);
    pnet_addr_t out[PNET_ADDR_MAX];
    size_t n = 0;
    CHECK_EQ_I64(t, s->resolve(NULL, "127.0.0.1", out, PNET_ADDR_MAX, &n), 0);
    CHECK(t, n >= 1);
    CHECK_EQ_U64(t, out[0].family, PNET_V4);
    CHECK_EQ_U64(t, out[0].ip[0], 127);
    CHECK_EQ_U64(t, out[0].ip[3], 1);
    CHECK_EQ_I64(t, s->resolve(NULL, "::1", out, PNET_ADDR_MAX, &n), 0);
    CHECK_EQ_U64(t, out[0].family, PNET_V6);
    CHECK_EQ_U64(t, out[0].ip[15], 1);
    CHECK_EQ_U64(t, out[0].ip[0], 0);
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int64_t fd = s->socket(NULL, PNET_V4);
    CHECK(t, fd >= 0);
    CHECK(t, (fcntl((int)fd, F_GETFL) & O_NONBLOCK) != 0);
    CHECK(t, (fcntl((int)fd, F_GETFD) & FD_CLOEXEC) != 0);
    CHECK_EQ_I64(t, s->so_error(NULL, (int)fd), 0);
    CHECK_EQ_I64(t, s->poll(NULL, lfd, PNET_POLL_IN, 1), 0); /* nothing pending: timed out */
    int64_t c = s->connect(NULL, (int)fd, &(pnet_addr_t){PNET_V4, {127, 0, 0, 1}}, port);
    CHECK(t, c == 0 || c == -EINPROGRESS);
    CHECK(t, s->poll(NULL, (int)fd, PNET_POLL_OUT, WAIT_MS) > 0);
    CHECK_EQ_I64(t, s->so_error(NULL, (int)fd), 0);
    CHECK(t, s->poll(NULL, lfd, PNET_POLL_IN, WAIT_MS) > 0); /* the listener sees it */
    CHECK_EQ_I64(t, s->recv(NULL, (int)fd, g_rx, 8), -EAGAIN); /* connected, nothing to read */
    CHECK_EQ_I64(t, s->send(NULL, (int)fd, "ab", 2), 2);
    CHECK_EQ_I64(t, s->close(NULL, (int)fd), 0);
    CHECK(t, s->close(NULL, (int)fd) < 0); /* already closed */
    CHECK(t, s->close(NULL, -1) < 0);
    CHECK(t, s->send(NULL, -1, "a", 1) < 0);
    CHECK(t, s->recv(NULL, -1, g_rx, 1) < 0);
    CHECK(t, s->so_error(NULL, -1) < 0);

    close(lfd);
}

static void t_real_connect_send_recv_round_trip_v4(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    CHECK(t, pnet_is_open(&P));
    CHECK(t, pnet_fd(&P) >= 0);
    CHECK_EQ_I64(t, pnet_send(&P, "ping", 4, now() + WAIT_MS), PNET_OK);
    CHECK(t, read_exact(sfd, g_rx, 4));
    CHECK_EQ_MEM(t, g_rx, 4, "ping", 4);
    CHECK_EQ_I64(t, write(sfd, "pong!", 5), 5);
    size_t n = 0;
    size_t got = 0;
    while (got < 5) {
        pnet_rc_t rc = pnet_recv(&P, g_rx + got, 5 - got, &n, now() + WAIT_MS);
        CHECK_EQ_I64(t, rc, PNET_OK);
        if (rc != PNET_OK) {
            break;
        }
        got += n;
    }
    CHECK_EQ_MEM(t, g_rx, got, "pong!", 5);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    CHECK(t, !pnet_is_open(&P));

    CHECK(t, readable(sfd, WAIT_MS));
    CHECK_EQ_I64(t, read(sfd, g_rx, 1), 0);
    close(sfd);
    close(lfd);
}

static void t_real_connect_send_recv_round_trip_v6(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET6, &port);
    if (lfd < 0) { /* no IPv6 loopback in this sandbox: the literal still resolves to ::1 */
        pnet_addr_t out[PNET_ADDR_MAX];
        size_t n = 0;
        CHECK_EQ_I64(t, pnet_sys_libc.resolve(NULL, "::1", out, PNET_ADDR_MAX, &n), 0);
        CHECK_EQ_U64(t, out[0].family, PNET_V6);
        return;
    }
    int sfd = connect_pair(t, lfd, "::1", port);
    if (sfd < 0) {
        return;
    }
    CHECK_EQ_I64(t, pnet_send(&P, "v6", 2, now() + WAIT_MS), PNET_OK);
    CHECK(t, read_exact(sfd, g_rx, 2));
    CHECK_EQ_MEM(t, g_rx, 2, "v6", 2);
    CHECK_EQ_I64(t, write(sfd, "ok", 2), 2);
    size_t n = 0;
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 2, &n, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    close(sfd);
    close(lfd);
}

static void t_real_connect_refused_and_passed_deadline(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    close(lfd); /* nobody listens on this loopback port now */
    CHECK(t, pnet_init_real(&P));
    CHECK_EQ_I64(t, pnet_connect(&P, core_str_from_cstr("127.0.0.1"), port, now() + WAIT_MS), PNET_E_NET);
    CHECK(t, !pnet_is_open(&P));
    CHECK_EQ_I64(t, pnet_connect(&P, core_str_from_cstr("127.0.0.1"), port, PORTS_NO_DEADLINE), PNET_E_NET);
    CHECK_EQ_I64(t, pnet_connect(&P, core_str_from_cstr("127.0.0.1"), port, 1), PNET_E_TIMEOUT);
    CHECK_EQ_I64(t, pnet_connect(&P, core_str_from_cstr("127.0.0.1"), 0, 0), PNET_E_ARG);
}

static void t_real_peer_close_is_distinct(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    close(sfd);
    size_t n = 99;
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, now() + WAIT_MS), PNET_PEER_CLOSED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, now() + WAIT_MS), PNET_PEER_CLOSED);
    CHECK(t, pnet_is_open(&P));
    size_t r = 99;
    CHECK_EQ_I64(t, pnet_drain(&P, 8, &r), PNET_PEER_CLOSED);
    CHECK_EQ_U64(t, r, 0);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    close(lfd);
}

static void t_real_recv_timeout_leaves_the_connection_usable(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    size_t n = 99;
    uint64_t dl = now() + 40u;
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, dl), PNET_E_TIMEOUT);
    CHECK(t, now() >= dl);
    CHECK_EQ_U64(t, n, 99);
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, 1), PNET_E_TIMEOUT); /* passed deadline: one attempt */
    CHECK_EQ_I64(t, write(sfd, "late", 4), 4);
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_MEM(t, g_rx, n, "late", 4);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    close(sfd);
    close(lfd);
}

static void t_real_drain_discards_what_is_there(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    size_t r = 99;
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_OK); /* nothing yet: would block */
    CHECK_EQ_U64(t, r, 0);
    CHECK_EQ_I64(t, write(sfd, "0123456789", 10), 10);
    struct pollfd pf = {pnet_fd(&P), POLLIN, 0};
    CHECK(t, poll(&pf, 1, WAIT_MS) > 0);
    CHECK_EQ_I64(t, pnet_drain(&P, 4, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 4);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 6);
    CHECK_EQ_I64(t, pnet_drain(&P, 100, &r), PNET_OK);
    CHECK_EQ_U64(t, r, 0);
    CHECK_EQ_I64(t, write(sfd, "AB", 2), 2);
    CHECK(t, poll(&pf, 1, WAIT_MS) > 0);
    size_t n = 0;
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, 8, &n, now() + WAIT_MS), PNET_OK); /* only what was not drained */
    CHECK_EQ_MEM(t, g_rx, n, "AB", 2);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    close(sfd);
    close(lfd);
}

static void fill_big(void) {
    for (size_t i = 0; i < BIG; i++) {
        g_big[i] = (unsigned char)((i * 7u + 3u) & 0xffu);
    }
}

/* Child: accept, wait a little so the sender fills its buffers, then read BIG bytes and verify the pattern. */
static void big_reader(int lfd) {
    alarm(20);
    int sfd = accept_one(lfd);
    size_t got = 0;
    int bad = sfd < 0;
    (void)poll(NULL, 0, 50);
    while (!bad && got < BIG && readable(sfd, WAIT_MS)) {
        ssize_t r = read(sfd, g_rx, sizeof g_rx);
        if (r <= 0) {
            break;
        }
        for (size_t i = 0; i < (size_t)r; i++) {
            bad |= g_rx[i] != (unsigned char)(((got + i) * 7u + 3u) & 0xffu);
        }
        got += (size_t)r;
    }
    _exit(bad || got != BIG ? 1 : 0);
}

static void t_real_large_send_survives_a_full_buffer(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int small = 4096;
    (void)setsockopt(lfd, SOL_SOCKET, SO_RCVBUF, &small, sizeof small);
    fill_big();
    pid_t pid = fork();
    CHECK(t, pid >= 0);
    if (pid == 0) {
        big_reader(lfd);
    }
    if (pid < 0) {
        return;
    }
    CHECK(t, pnet_init_real(&P));
    CHECK_EQ_I64(t, pnet_connect(&P, core_str_from_cstr("127.0.0.1"), port, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_I64(t, pnet_send(&P, g_big, BIG, now() + 15000u), PNET_OK);
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    int st = 0;
    CHECK_EQ_I64(t, waitpid(pid, &st, 0), pid);
    CHECK(t, WIFEXITED(st) && WEXITSTATUS(st) == 0); /* the reader saw every byte, in order */
    close(lfd);
}

static void t_real_send_to_a_closed_peer_is_net_and_no_signal(ctest_t *t) {
    (void)signal(SIGPIPE, SIG_DFL); /* a SIGPIPE would kill this test: MSG_NOSIGNAL must prevent it */
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    close(sfd);
    pnet_rc_t rc = PNET_OK;
    for (int i = 0; i < 200 && rc == PNET_OK; i++) {
        rc = pnet_send(&P, "x", 1, now() + WAIT_MS);
    }
    CHECK_EQ_I64(t, rc, PNET_E_NET);
    CHECK(t, pnet_is_open(&P)); /* the caller closes */
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    close(lfd);
}

static void t_real_stream_port_round_trip(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    CHECK(t, pnet_init_real(&P));
    ports_stream_t s = pnet_stream_port(&P);
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, core_str_from_cstr("127.0.0.1"), port, now() + WAIT_MS), PORTS_STREAM_OK);
    int sfd = accept_one(lfd);
    CHECK(t, sfd >= 0);
    if (sfd < 0) {
        return;
    }
    CHECK_EQ_I64(t, s.ops->write(s.ctx, "hello", 5), PORTS_STREAM_OK);
    CHECK(t, read_exact(sfd, g_rx, 5));
    CHECK_EQ_MEM(t, g_rx, 5, "hello", 5);
    CHECK_EQ_I64(t, write(sfd, "abc", 3), 3);
    size_t n = 0;
    CHECK_EQ_I64(t, s.ops->read(s.ctx, g_rx, sizeof g_rx, &n), PORTS_STREAM_OK);
    CHECK_EQ_MEM(t, g_rx, n, "abc", 3);
    close(sfd);
    CHECK_EQ_I64(t, s.ops->read(s.ctx, g_rx, sizeof g_rx, &n), PORTS_STREAM_OK); /* EOF */
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, s.ops->close(s.ctx), PORTS_STREAM_OK);
    CHECK_EQ_I64(t, s.ops->close(s.ctx), PORTS_STREAM_E_CLOSED);
    close(lfd);
}

static void t_real_object_reconnects_after_close(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    for (int i = 0; i < 3; i++) {
        int sfd = connect_pair(t, lfd, "127.0.0.1", port);
        if (sfd < 0) {
            return;
        }
        CHECK_EQ_I64(t, pnet_send(&P, "z", 1, now() + WAIT_MS), PNET_OK);
        CHECK(t, read_exact(sfd, g_rx, 1));
        CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
        close(sfd);
    }
    close(lfd);
}

static void t_real_wait_reports_readiness_and_timeout(ctest_t *t) {
    uint16_t port = 0;
    int lfd = listen_on(AF_INET, &port);
    CHECK(t, lfd >= 0);
    int sfd = connect_pair(t, lfd, "127.0.0.1", port);
    if (sfd < 0) {
        return;
    }
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_OUT, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, now() + 60u), PNET_E_TIMEOUT); /* nothing sent yet */
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, 1u), PNET_E_TIMEOUT);          /* passed deadline */
    CHECK_EQ_I64(t, pnet_wait(&P, 3u, now() + WAIT_MS), PNET_E_ARG);
    CHECK_EQ_I64(t, write(sfd, "q", 1), 1);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, PORTS_NO_DEADLINE), PNET_OK);
    size_t n = 0;
    CHECK_EQ_I64(t, pnet_recv(&P, g_rx, sizeof g_rx, &n, now() + WAIT_MS), PNET_OK);
    CHECK_EQ_U64(t, n, 1);
    close(sfd);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, now() + WAIT_MS), PNET_OK); /* hang-up is readiness */
    CHECK_EQ_I64(t, pnet_close(&P), PNET_OK);
    CHECK_EQ_I64(t, pnet_wait(&P, PNET_POLL_IN, now() + WAIT_MS), PNET_E_CLOSED);
    close(lfd);
}

CTEST_SUITE("posix_net_real",
    {"real_table_primitives", t_real_table_primitives},
    {"real_connect_send_recv_round_trip_v4", t_real_connect_send_recv_round_trip_v4},
    {"real_connect_send_recv_round_trip_v6", t_real_connect_send_recv_round_trip_v6},
    {"real_connect_refused_and_passed_deadline", t_real_connect_refused_and_passed_deadline},
    {"real_peer_close_is_distinct", t_real_peer_close_is_distinct},
    {"real_recv_timeout_leaves_the_connection_usable", t_real_recv_timeout_leaves_the_connection_usable},
    {"real_drain_discards_what_is_there", t_real_drain_discards_what_is_there},
    {"real_large_send_survives_a_full_buffer", t_real_large_send_survives_a_full_buffer},
    {"real_send_to_a_closed_peer_is_net_and_no_signal", t_real_send_to_a_closed_peer_is_net_and_no_signal},
    {"real_stream_port_round_trip", t_real_stream_port_round_trip},
    {"real_object_reconnects_after_close", t_real_object_reconnects_after_close},
    {"real_wait_reports_readiness_and_timeout", t_real_wait_reports_readiness_and_timeout})
