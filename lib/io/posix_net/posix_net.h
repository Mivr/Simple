/* lib/io/posix_net/posix_net.h: TCP client connections with ONE absolute deadline per call: a non-blocking
 * connect to a resolved host (an IP literal or a name, through a resolver seam), poll-based send and recv, a
 * non-blocking drain, close; also exposed as a ports_stream_t. Everything the OS does goes through a const seam
 * table, so the whole module is testable with a scripted seam.
 *
 * Level L2. Reuse: //lib/io/tls_stream (TLS transport).
 * Memory: sizeof(pnet_t) <= 64 bytes of caller storage. Stack: a call uses at most about 400 bytes (the NUL-
 * terminated host copy, PNET_ADDR_MAX addresses, a PNET_DRAIN_CHUNK scratch). Never allocates, never uses a
 * thread. One thread at a time per pnet_t (as the stream port says); two pnet_t are independent.
 *
 * ---- Seam ----------------------------------------------------------------------------------------------
 * `pnet_sys_t` is a const table of nine functions; every one must be non-NULL. All but now_ms return >= 0 (as
 * said below) or a NEGATIVE errno value (-EAGAIN, -EINTR, ...). `ctx` is the sys_ctx given to init, unchanged
 * (may be NULL). A file descriptor is an int >= 0.
 *   resolve(ctx, host, out, cap, &n)  host is a NUL-terminated copy of the caller's host (an IP literal such
 *                      as "127.0.0.1" or "::1", or a name). 0 = ok with *n in 1..cap addresses stored in
 *                      out[0..*n) in the resolver's order, or -errno. cap is PNET_ADDR_MAX. A real name may
 *                      block outside the deadline (the real table calls getaddrinfo); an IP literal never does.
 *   socket(ctx, family) a NON-BLOCKING, close-on-exec TCP socket of PNET_V4 or PNET_V6: the fd, or -errno.
 *   connect(ctx, fd, addr, port)  one connect attempt of the non-blocking fd to addr:port. 0 = connected now;
 *                      -EINPROGRESS (or -EINTR) = the connect continues in the background; any other negative
 *                      = failed.
 *   so_error(ctx, fd)  getsockopt(SO_ERROR): the pending error as a POSITIVE errno value, 0 = no error
 *                      (connected), or -errno when the getsockopt call itself failed.
 *   poll(ctx, fd, events, timeout_ms)  wait for PNET_POLL_IN or PNET_POLL_OUT (events is exactly one of
 *                      them). timeout_ms is -1 (wait forever) or 1..2147483647. Returns > 0 = ready (this
 *                      includes error and hang-up: the next send/recv/so_error reports it), 0 = timed out,
 *                      -errno (-EINTR included).
 *   send(ctx, fd, buf, len)  one send of len >= 1 bytes with MSG_NOSIGNAL in the real table: the bytes
 *                      accepted (0..len; may be short) or -errno (-EAGAIN when the buffer is full).
 *   recv(ctx, fd, buf, cap)  one recv of cap >= 1 bytes: bytes stored (1..cap), 0 = the peer closed its
 *                      side (end of stream), or -errno (-EAGAIN when nothing is available).
 *   close(ctx, fd)     closes fd; the result is ignored by the module and a close is never retried.
 *   now_ms(ctx)        monotonic milliseconds, never 0 in the real table (the clock the deadlines are on).
 * -EWOULDBLOCK is -EAGAIN. The real table `pnet_sys_libc` implements these over getaddrinfo (AF_UNSPEC,
 * SOCK_STREAM, v4 and v6 results only, in getaddrinfo's order, at most PNET_ADDR_MAX; a lookup failure is a
 * negative errno), socket(SOCK_NONBLOCK|SOCK_CLOEXEC), connect, getsockopt, poll, send(MSG_NOSIGNAL), recv,
 * close and clock_gettime(CLOCK_MONOTONIC); it ignores ctx.
 *
 * ---- Deadlines -----------------------------------------------------------------------------------------
 * A deadline is ABSOLUTE milliseconds on the seam's now_ms clock; PORTS_NO_DEADLINE (0) = none. WAIT is the
 * one internal step every blocking call uses, in this exact order:
 *   1. deadline != 0: t = now_ms() (one call); t >= deadline -> TIMEOUT with NO poll. Otherwise
 *      timeout_ms = min(deadline - t, 2147483647). deadline == 0: no now_ms call, timeout_ms = -1.
 *   2. poll(fd, events, timeout_ms). > 0 -> ready. 0 -> TIMEOUT (now_ms is not read again). -EINTR -> start
 *      WAIT over from step 1. Any other negative -> E_NET.
 * pnet_wait (below) is exactly this WAIT step on the open connection's descriptor, made public; connect, send and
 * recv use the same step. Only a passed or expiring deadline gives TIMEOUT; an OS error (including an ETIMEDOUT reported by SO_ERROR)
 * is E_NET. A deadline that has already passed therefore means exactly ONE attempt of the operation and no
 * poll.
 *
 * ---- Result codes ---------------------------------------------------------------------------------------
 *   PNET_OK           done.
 *   PNET_E_ARG        a NULL pnet_t or a NULL/zero argument the call needs. No seam call, no state change.
 *   PNET_E_CLOSED     the pnet_t is not open (never connected, failed to connect, or closed). No seam call.
 *   PNET_E_OPEN       connect on a pnet_t that is already open. No seam call; the open connection is unchanged.
 *   PNET_E_TIMEOUT    the deadline passed (see above).
 *   PNET_E_NET        resolve, connect, poll, send or recv failed (any errno), or resolve returned no address.
 *   PNET_PEER_CLOSED  recv/drain: the peer closed its side (recv returned 0). Not an error of the transport: it is
 *                     reported distinctly so that callers can tell it from a timeout or a reset.
 *
 * ---- pnet_connect(host, port, deadline_ms) ----------------------------------------------------------------
 * Checks, in this order, with NO seam call and no state change: pnet NULL, host.ptr NULL, host.len == 0,
 * host.len > PNET_HOST_MAX (255), a NUL byte among the host bytes, or port == 0 -> E_ARG; already open ->
 * E_OPEN. Then:
 *   a. deadline != 0: t = now_ms() (exactly one call); t >= deadline -> E_TIMEOUT (nothing else is called).
 *   b. resolve(NUL-terminated host copy, out, PNET_ADDR_MAX, &n), once. Negative or n == 0 -> E_NET.
 *   c. For each address in order (the same procedure each), until one connects:
 *      socket(family). Negative -> this address failed (there is no fd, so close is NOT called).
 *      connect(fd, addr, port). 0 -> connected. -EINPROGRESS or -EINTR -> WAIT for PNET_POLL_OUT on fd, then
 *      so_error(fd): 0 -> connected; a value > 0 or a negative -> this address failed. Any other negative from
 *      connect -> this address failed. A failed address closes its fd exactly once, then the next address is
 *      tried. A WAIT that returns TIMEOUT closes the fd once and ends the whole call with E_TIMEOUT (no
 *      further address is tried). A WAIT that returns E_NET counts as this address failing.
 *   d. After the last address failed: E_NET.
 * Connected: the pnet_t is open with that fd and PNET_OK. On any non-OK result the pnet_t is not open and every
 * fd created by this call has been closed exactly once. Seam sequence of a connect that is in progress and then
 * succeeds, with a deadline: now_ms, resolve, socket, connect, now_ms, poll, so_error. With PORTS_NO_DEADLINE:
 * resolve, socket, connect, poll(timeout -1), so_error.
 *
 * ---- pnet_send(buf, len, deadline_ms) --------------------------------------------------------------------
 * Sends all len bytes or fails. Checks: pnet NULL, or buf NULL with len > 0 -> E_ARG; len == 0 -> PNET_OK
 * (buf may be NULL; no seam call; even when not open); not open -> E_CLOSED. Then repeat: send(rest). > 0 and it
 * completes the data -> PNET_OK (no now_ms, no poll). -EINTR -> send again at once (no WAIT, no now_ms, whatever
 * the deadline). A short send (0..len-1 accepted, 0 included) or -EAGAIN -> WAIT for PNET_POLL_OUT, then send
 * the rest (an accepted short count is never sent twice). TIMEOUT from WAIT -> E_TIMEOUT. Any other negative
 * from send -> E_NET. After E_TIMEOUT or E_NET an unspecified prefix has been sent and the connection stays open
 * but unusable: the caller closes. A send never closes the descriptor. A peer that has gone away gives E_NET
 * (EPIPE/ECONNRESET), never a signal.
 *
 * ---- pnet_recv(buf, cap, &n, deadline_ms) ----------------------------------------------------------------
 * Checks: pnet NULL, buf NULL, cap == 0 or n NULL -> E_ARG; not open -> E_CLOSED. Then repeat: recv(cap).
 * > 0 -> PNET_OK with *n = bytes stored (1..cap; whatever recv returned, no waiting for more). 0 ->
 * PNET_PEER_CLOSED with *n = 0 (the connection stays open; a later recv asks the seam again). -EINTR -> recv
 * again at once. -EAGAIN -> WAIT for PNET_POLL_IN, then recv again. TIMEOUT from WAIT -> E_TIMEOUT. Any other
 * negative -> E_NET. On E_TIMEOUT and E_NET *n is untouched; after E_TIMEOUT nothing was consumed and the
 * connection is still usable. recv never closes the descriptor. A passed deadline is exactly one recv attempt.
 *
 * ---- pnet_wait(events, deadline_ms) -----------------------------------------------------------------------
 * Waits until the open connection is readable (events == PNET_POLL_IN) or writable (events == PNET_POLL_OUT),
 * with the WAIT step above on the connection's descriptor and nothing else: no send, recv or close, no state
 * change (the connection stays open and usable whatever the result). Checks, in this order, with NO seam call:
 * pnet NULL, or events not exactly PNET_POLL_IN or exactly PNET_POLL_OUT (0, both bits, any other bit) ->
 * E_ARG; not open -> E_CLOSED. Then WAIT:
 *   deadline_ms == PORTS_NO_DEADLINE (0): no now_ms call, poll(fd, events, -1) waits as long as it takes.
 *   otherwise: t = now_ms() (one call per attempt); t >= deadline_ms -> E_TIMEOUT with NO poll (a deadline
 *   already passed or equal to now means no poll at all); else poll(fd, events, min(deadline_ms - t,
 *   2147483647)), the time left clamped to the largest poll timeout.
 *   poll > 0 -> PNET_OK (readiness includes error and hang-up: the next send/recv reports them, so PNET_OK
 *   does not mean the operation will succeed). poll == 0 -> E_TIMEOUT (now_ms is not read again). -EINTR ->
 *   start over from the now_ms read, so the timeout is recomputed from the time left. Any other negative ->
 *   E_NET.
 *
 * ---- pnet_drain(max, &removed) ---------------------------------------------------------------------------
 * Non-blocking: discards up to `max` bytes the peer already sent. Never calls poll or now_ms. Checks: pnet
 * NULL -> E_ARG; not open -> E_CLOSED (removed untouched); `removed` may be NULL. Then *removed = 0 and repeat
 * while *removed < max: recv(min(PNET_DRAIN_CHUNK, max - *removed)) (so it never reads past max). > 0 ->
 * add it to *removed and go on (even after a short read: it stops only on would-block or max). -EINTR -> again.
 * -EAGAIN -> stop with PNET_OK. 0 -> stop with PNET_PEER_CLOSED. Any other negative -> stop with E_NET.
 * *removed is the number of bytes discarded so far, also for PEER_CLOSED and E_NET. max == 0 -> PNET_OK,
 * *removed = 0, no seam call. Reaching max -> PNET_OK without a further recv.
 *
 * ---- pnet_close() ----------------------------------------------------------------------------------------
 * Open -> close(fd) EXACTLY once (its result ignored, never retried), not open afterwards, PNET_OK. Not open ->
 * E_CLOSED, no seam call. pnet NULL -> E_ARG. After close (and after any failed connect) the pnet_t can connect
 * again.
 *
 * ---- init and accessors ----------------------------------------------------------------------------------
 * pnet_init makes no seam call. Re-initialising a pnet_t that is open leaks its descriptor: close first.
 * pnet_is_open and pnet_fd read the state only.
 *
 * ---- Stream port -----------------------------------------------------------------------------------------
 * pnet_stream_port(p) is a ports_stream_t over p (one shared const ops table, ctx == p). Its connect(host, port,
 * deadline) is pnet_connect and, on success, remembers the deadline for every later read and write on this
 * connection (the stream port bounds them by it); close() forgets it, so a new connection starts with
 * PORTS_NO_DEADLINE until its connect says otherwise. Result mapping (all other behaviour as the pnet_ calls):
 *   connect: OK->OK, E_ARG->E_ARG, E_OPEN->E_NET (already open), E_TIMEOUT->E_TIMEOUT, E_NET->E_NET.
 *   write(buf, len): pnet_send with the remembered deadline; OK, E_ARG->E_ARG, E_CLOSED->E_CLOSED,
 *     E_TIMEOUT->E_TIMEOUT, E_NET->E_NET (len == 0 is OK even when not open).
 *   read(buf, cap, &n): pnet_recv with the remembered deadline; OK->OK with *n; PEER_CLOSED->PORTS_STREAM_OK with
 *     *n = 0 (end of stream; further reads return the same); E_ARG->E_ARG, E_CLOSED->E_CLOSED,
 *     E_TIMEOUT->E_TIMEOUT, E_NET->E_NET.
 *   close: OK->OK, E_CLOSED->E_CLOSED, E_ARG->E_ARG.
 * The port never returns PORTS_STREAM_E_TLS. pnet_stream_port(NULL) is a port whose four functions all return
 * PORTS_STREAM_E_ARG and call nothing.
 */
#ifndef POSIX_NET_POSIX_NET_H
#define POSIX_NET_POSIX_NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

#define PNET_HOST_MAX 255u    /* longest host accepted, bytes (the copy adds a NUL) */
#define PNET_ADDR_MAX 4u      /* addresses a resolve may return */
#define PNET_DRAIN_CHUNK 64u  /* largest single recv of pnet_drain */
#define PNET_POLL_IN 1u
#define PNET_POLL_OUT 2u
#define PNET_V4 4u
#define PNET_V6 6u

typedef struct pnet_addr_t {
    uint8_t family; /* PNET_V4 or PNET_V6 */
    uint8_t ip[16]; /* network byte order; a v4 address uses ip[0..3] */
} pnet_addr_t;

typedef struct pnet_sys_t {
    int64_t (*resolve)(void *ctx, const char *host, pnet_addr_t *out, size_t cap, size_t *n);
    int64_t (*socket)(void *ctx, uint8_t family);
    int64_t (*connect)(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port);
    int64_t (*so_error)(void *ctx, int fd);
    int64_t (*poll)(void *ctx, int fd, uint32_t events, int64_t timeout_ms);
    int64_t (*send)(void *ctx, int fd, const void *buf, size_t len);
    int64_t (*recv)(void *ctx, int fd, void *buf, size_t cap);
    int64_t (*close)(void *ctx, int fd);
    uint64_t (*now_ms)(void *ctx);
} pnet_sys_t;

/* The real libc table. */
extern const pnet_sys_t pnet_sys_libc;

typedef enum pnet_rc_t {
    PNET_OK = 0,
    PNET_E_ARG,
    PNET_E_CLOSED,
    PNET_E_OPEN,
    PNET_E_TIMEOUT,
    PNET_E_NET,
    PNET_PEER_CLOSED
} pnet_rc_t;

/* Caller-provided storage (<= 64 bytes). Treat the fields as opaque; use only the functions. */
typedef struct pnet_t {
    const pnet_sys_t *sys;
    void *sys_ctx;
    uint64_t deadline_ms; /* the stream port's remembered deadline */
    int32_t fd;           /* -1 when not open */
} pnet_t;

/* Initialise over `sys`/`sys_ctx`: not open. Returns false and leaves *p untouched when `p` or `sys` is NULL or
 * any of the nine functions is NULL. */
bool pnet_init(pnet_t *p, const pnet_sys_t *sys, void *sys_ctx);

/* pnet_init(p, &pnet_sys_libc, NULL): false only when `p` is NULL. */
bool pnet_init_real(pnet_t *p);

/* True iff p is non-NULL and open. */
bool pnet_is_open(const pnet_t *p);

/* The descriptor of an open connection (for an event loop to poll), or -1 when not open or p is NULL. */
int pnet_fd(const pnet_t *p);

pnet_rc_t pnet_connect(pnet_t *p, core_str_t host, uint16_t port, uint64_t deadline_ms);
pnet_rc_t pnet_send(pnet_t *p, const void *buf, size_t len, uint64_t deadline_ms);
pnet_rc_t pnet_recv(pnet_t *p, void *buf, size_t cap, size_t *n, uint64_t deadline_ms);
/* Wait for PNET_POLL_IN or PNET_POLL_OUT on the open connection before the absolute deadline (see above). */
pnet_rc_t pnet_wait(pnet_t *p, unsigned events, uint64_t deadline_ms);
pnet_rc_t pnet_drain(pnet_t *p, size_t max, size_t *removed);
pnet_rc_t pnet_close(pnet_t *p);

/* The stream port view of `p` (valid while `p` lives). */
ports_stream_t pnet_stream_port(pnet_t *p);

#endif
