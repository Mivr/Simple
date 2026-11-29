/* The production transport hands its pnet_t to every operation: one connect, one close against a loopback listener
 * this test creates (127.0.0.1 only), in a binary of its own. A table that lost its state would fail the checks
 * here before any socket I/O. Public headers only. */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/tls_stream/tls_stream.h"

static pnet_t g_pnet;

static int listen_v4(uint16_t *port)
{
    struct sockaddr_in a;
    socklen_t len = sizeof a;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    memset(&a, 0, sizeof a);
    if (fd < 0) {
        return -1;
    }
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd, (struct sockaddr *) &a, sizeof a) != 0 || listen(fd, 4) != 0 ||
        getsockname(fd, (struct sockaddr *) &a, &len) != 0) {
        (void) close(fd);
        return -1;
    }
    *port = ntohs(a.sin_port);
    return fd;
}

static void t_connect_and_close_reach_the_pnet(ctest_t *t)
{
    tls_stream_transport_t tr;
    uint16_t port = 0;
    int lfd = listen_v4(&port);
    CHECK(t, lfd >= 0);
    if (lfd < 0) {
        return;
    }
    CHECK(t, pnet_init_real(&g_pnet));
    tr = tls_stream_pnet_transport(&g_pnet);
    CHECK(t, tr.ctx == &g_pnet);
    CHECK_EQ_I64(t, tr.ops->connect(tr.ctx, core_str_from_cstr("127.0.0.1"), port, 0), 0);
    CHECK(t, pnet_is_open(&g_pnet));
    tr.ops->close(tr.ctx);
    CHECK(t, !pnet_is_open(&g_pnet));
    (void) close(lfd);
}

CTEST_SUITE("tls_stream_pnet_ctx", {"connect_and_close_reach_the_pnet", t_connect_and_close_reach_the_pnet})
