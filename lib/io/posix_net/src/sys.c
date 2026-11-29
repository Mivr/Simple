/* The real libc seam over POSIX sockets (see posix_net.h). Ignores ctx. */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "lib/io/posix_net/posix_net.h"

static int64_t neg_errno(void) { return errno != 0 ? -(int64_t)errno : -(int64_t)EIO; }

static int64_t gai_errno(int gai) {
    if (gai == EAI_SYSTEM) {
        return neg_errno();
    }
    return gai == EAI_AGAIN ? -(int64_t)EHOSTUNREACH : -(int64_t)ENOENT;
}

/* Store one getaddrinfo result in *out; false when it is neither a v4 nor a v6 address. */
static bool store_addr(const struct addrinfo *ai, pnet_addr_t *out) {
    memset(out, 0, sizeof *out);
    if (ai->ai_family == AF_INET) {
        out->family = PNET_V4;
        memcpy(out->ip, &((const struct sockaddr_in *)(const void *)ai->ai_addr)->sin_addr, 4u);
        return true;
    }
    if (ai->ai_family == AF_INET6) {
        out->family = PNET_V6;
        memcpy(out->ip, &((const struct sockaddr_in6 *)(const void *)ai->ai_addr)->sin6_addr, 16u);
        return true;
    }
    return false;
}

static int64_t s_resolve(void *ctx, const char *host, pnet_addr_t *out, size_t cap, size_t *n) {
    (void)ctx;
    struct addrinfo hints;
    struct addrinfo *list = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    int rc = getaddrinfo(host, NULL, &hints, &list);
    if (rc != 0) {
        return gai_errno(rc);
    }
    size_t count = 0;
    for (const struct addrinfo *ai = list; ai != NULL && count < cap; ai = ai->ai_next) {
        if (store_addr(ai, &out[count])) {
            count++;
        }
    }
    freeaddrinfo(list);
    if (count == 0u) {
        return -(int64_t)ENOENT;
    }
    *n = count;
    return 0;
}

static int64_t s_socket(void *ctx, uint8_t family) {
    (void)ctx;
    int fd = socket(family == PNET_V6 ? AF_INET6 : AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd < 0 ? neg_errno() : (int64_t)fd;
}

static int64_t s_connect(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port) {
    (void)ctx;
    int rc;
    if (addr->family == PNET_V6) {
        struct sockaddr_in6 sa;
        memset(&sa, 0, sizeof sa);
        sa.sin6_family = AF_INET6;
        sa.sin6_port = (in_port_t)(((unsigned)port >> 8) | ((unsigned)(port & 0xffu) << 8));
        memcpy(&sa.sin6_addr, addr->ip, 16u);
        rc = connect(fd, (const struct sockaddr *)(const void *)&sa, sizeof sa);
    } else {
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof sa);
        sa.sin_family = AF_INET;
        sa.sin_port = (in_port_t)(((unsigned)port >> 8) | ((unsigned)(port & 0xffu) << 8));
        memcpy(&sa.sin_addr, addr->ip, 4u);
        rc = connect(fd, (const struct sockaddr *)(const void *)&sa, sizeof sa);
    }
    return rc == 0 ? 0 : neg_errno();
}

static int64_t s_so_error(void *ctx, int fd) {
    (void)ctx;
    int err = 0;
    socklen_t len = (socklen_t)sizeof err;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0) {
        return neg_errno();
    }
    return err;
}

static int64_t s_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms) {
    (void)ctx;
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = (short)(events == PNET_POLL_OUT ? POLLOUT : POLLIN);
    pfd.revents = 0;
    int rc = poll(&pfd, 1, (int)timeout_ms);
    return rc < 0 ? neg_errno() : (int64_t)rc;
}

static int64_t s_send(void *ctx, int fd, const void *buf, size_t len) {
    (void)ctx;
    ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_recv(void *ctx, int fd, void *buf, size_t cap) {
    (void)ctx;
    ssize_t n = recv(fd, buf, cap, 0);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_close(void *ctx, int fd) {
    (void)ctx;
    return close(fd) == 0 ? 0 : neg_errno();
}

static uint64_t s_now(void *ctx) {
    (void)ctx;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 1u;
    }
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u + 1u;
}

const pnet_sys_t pnet_sys_libc = {s_resolve, s_socket, s_connect, s_so_error, s_poll, s_send, s_recv, s_close, s_now};
