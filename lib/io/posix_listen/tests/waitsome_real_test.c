/* posix_listen: plis_wait_some over the real libc table on LOOPBACK only (127.0.0.1). Public header only. */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <time.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"

enum { LONG_MS = 3000, SHORT_MS = 30, TRIES = 3000 };

static int client_to(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    struct sockaddr_in address;
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (const struct sockaddr *)&address, sizeof address) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static plis_rc_t accept_wait(plis_t *p, uint32_t *conn) {
    plis_rc_t rc = PLIS_AGAIN;
    for (int attempt = 0; attempt < TRIES && rc == PLIS_AGAIN; attempt++) {
        rc = plis_accept(p, conn);
        if (rc == PLIS_AGAIN) {
            (void)poll(NULL, 0, 1);
        }
    }
    return rc;
}

static bool accepted_client(ctest_t *t, plis_t *p, int *client, uint32_t *conn) {
    uint16_t port = 0;
    CHECK(t, plis_init_real(p));
    CHECK_EQ_I64(t, plis_listen(p, &port), PLIS_OK);
    *client = client_to(port);
    CHECK(t, *client >= 0);
    return *client >= 0 && accept_wait(p, conn) == PLIS_OK;
}

static void t_wait_some_leaves_out_a_half_closed_socket(ctest_t *t) {
    plis_t p;
    int client = -1;
    uint32_t conn = 99;
    if (!accepted_client(t, &p, &client, &conn)) {
        return;
    }
    CHECK_EQ_I64(t, shutdown(client, SHUT_WR), 0);
    CHECK_EQ_I64(t, plis_wait(&p, LONG_MS), PLIS_OK);
    CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER, SHORT_MS), PLIS_AGAIN);
    CHECK_EQ_I64(t, plis_wait_some(&p, 1u << conn, LONG_MS), PLIS_OK);
    CHECK_EQ_I64(t, plis_wait_some(&p, PLIS_WATCH_LISTENER | (1u << conn), LONG_MS), PLIS_OK);
    close(client);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

static int64_t now_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void t_wait_some_with_nothing_to_watch_sleeps_the_timeout(ctest_t *t) {
    plis_t p;
    uint16_t port = 0;
    CHECK(t, plis_init_real(&p));
    CHECK_EQ_I64(t, plis_listen(&p, &port), PLIS_OK);
    int64_t before = now_ms();
    CHECK_EQ_I64(t, plis_wait_some(&p, 0u, SHORT_MS), PLIS_AGAIN);
    CHECK(t, now_ms() - before >= SHORT_MS - 1);
    CHECK_EQ_I64(t, plis_close(&p), PLIS_OK);
}

CTEST_SUITE("posix_listen_wait_some_real",
    {"wait_some_leaves_out_a_half_closed_socket", t_wait_some_leaves_out_a_half_closed_socket},
    {"wait_some_with_nothing_to_watch_sleeps_the_timeout", t_wait_some_with_nothing_to_watch_sleeps_the_timeout})
