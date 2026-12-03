/* The real libc seam over POSIX sockets (see posix_listen.h). Loopback 127.0.0.1 only. Ignores ctx. */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "lib/io/posix_listen/posix_listen.h"

static int64_t neg_errno(void) { return -(int64_t)errno; }

static int64_t s_socket(void *ctx) {
    (void)ctx;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd < 0 ? neg_errno() : (int64_t)fd;
}

static int64_t s_reuse(void *ctx, int fd) {
    (void)ctx;
    int one = 1;
    return setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, (socklen_t)sizeof one) == 0 ? 0 : neg_errno();
}

static int64_t s_bind(void *ctx, int fd, const uint8_t ip[4], uint16_t port) {
    (void)ctx;
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = (in_port_t)(((unsigned)port >> 8) | ((unsigned)(port & 0xffu) << 8));
    memcpy(&sa.sin_addr, ip, 4u);
    return bind(fd, (const struct sockaddr *)(const void *)&sa, sizeof sa) == 0 ? 0 : neg_errno();
}

static int64_t s_listen(void *ctx, int fd, int backlog) {
    (void)ctx;
    return listen(fd, backlog) == 0 ? 0 : neg_errno();
}

static int64_t s_getsockname(void *ctx, int fd, uint16_t *port) {
    (void)ctx;
    struct sockaddr_in sa;
    socklen_t len = (socklen_t)sizeof sa;
    if (getsockname(fd, (struct sockaddr *)(void *)&sa, &len) != 0) {
        return neg_errno();
    }
    *port = (uint16_t)(((unsigned)sa.sin_port >> 8) | ((unsigned)(sa.sin_port & 0xffu) << 8));
    return 0;
}

static int64_t s_accept(void *ctx, int fd) {
    (void)ctx;
    int c = accept4(fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    return c < 0 ? neg_errno() : (int64_t)c;
}

static int64_t s_recv(void *ctx, int fd, void *buf, size_t cap) {
    (void)ctx;
    ssize_t n = recv(fd, buf, cap, 0);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_send(void *ctx, int fd, const void *buf, size_t len) {
    (void)ctx;
    ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_close(void *ctx, int fd) {
    (void)ctx;
    return close(fd) == 0 ? 0 : neg_errno();
}

static int64_t s_wait(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf[1u + PLIS_MAX_CONN];
    if ((fds == NULL && n != 0u) || n > 1u + PLIS_MAX_CONN) {
        return -(int64_t)EINVAL;
    }
    for (size_t i = 0; i < n; i++) {
        pf[i] = (struct pollfd){fds[i], POLLIN, 0};
    }
    int ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int r = poll(pf, (nfds_t)n, ms);
    if (r < 0) {
        return neg_errno();
    }
    for (size_t i = 0; i < n; i++) {
        if ((pf[i].revents & POLLNVAL) != 0) {
            return -(int64_t)EBADF;
        }
    }
    return (int64_t)r;
}

static int64_t s_wait_fd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf = {fd, want_write ? POLLOUT : POLLIN, 0};
    int ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int r = poll(&pf, 1, ms);
    if (r < 0) {
        return neg_errno();
    }
    if ((pf.revents & POLLNVAL) != 0) {
        return -(int64_t)EBADF;
    }
    return (int64_t)r;
}

const plis_sys_t plis_sys_libc = {s_socket, s_reuse, s_bind, s_listen, s_getsockname, s_accept, s_recv, s_send, s_close,
                                s_wait, s_wait_fd};
