/* lib/io/posix_listen/posix_listen.h: a TCP listener bound to 127.0.0.1 ONLY (the caller names the port, or 0
 * lets the kernel pick it; the bound port is read back), with a fixed table of at most PLIS_MAX_CONN accepted connections held in caller storage. Every
 * call is ONE non-blocking attempt: no deadline, no retry. The only exceptions are plis_wait, plis_wait_some and plis_wait_conn, which may block
 * up to the timeout the caller gives it. Everything the OS does goes through a const seam table, so the whole
 * module is testable with a scripted seam.
 *
 * Level L2.
 * Memory: sizeof(plis_t) <= 128 bytes of caller storage. Never allocates, never uses a thread, uses almost no
 * stack. One thread at a time per plis_t; two plis_t are independent.
 *
 * ---- Address -------------------------------------------------------------------------------------------
 * The listener is bound to 127.0.0.1 (bytes 127,0,0,1) and nothing else; no argument can name another address.
 * The port requested from bind is the one the caller passes to plis_listen (0 = the kernel picks one); the
 * bound port is always read back with getsockname.
 *
 * ---- Seam ----------------------------------------------------------------------------------------------
 * `plis_sys_t` is a const table of eleven functions; every one must be non-NULL. Every one returns >= 0 (as said
 * below) or a NEGATIVE errno value (-EAGAIN, -EINTR, ...). `ctx` is the sys_ctx given to init, unchanged (may be
 * NULL). A file descriptor is an int >= 0 (0 is valid).
 *   socket(ctx)            a NON-BLOCKING, close-on-exec IPv4 TCP socket: the fd, or -errno.
 *   reuse_addr(ctx, fd)    setsockopt(SO_REUSEADDR, 1). 0 or -errno.
 *   bind(ctx, fd, ip, port) bind to the IPv4 address whose four bytes are ip[0..3] (network order) and the port
 *                          (host order; 0 = kernel's choice). 0 or -errno; -EADDRINUSE means the port is taken.
 *                          The module always passes {127,0,0,1} and the port given to plis_listen.
 *   listen(ctx, fd, backlog) listen(2). 0 or -errno. The module always passes PLIS_BACKLOG.
 *   getsockname(ctx, fd, &port) stores the bound port (host order) in *port. 0 or -errno.
 *   accept(ctx, fd)        takes ONE waiting connection of the listening fd and returns its fd, which is
 *                          NON-BLOCKING and close-on-exec; -EAGAIN (-EWOULDBLOCK) when none waits; or -errno.
 *   recv(ctx, fd, buf, cap)  one recv of cap >= 1 bytes: bytes stored (1..cap), 0 = the peer finished sending
 *                          (end of stream), or -errno (-EAGAIN when nothing is available).
 *   send(ctx, fd, buf, len)  one send of len >= 1 bytes with MSG_NOSIGNAL in the real table: the bytes taken
 *                          (1..len; may be short) or -errno (-EAGAIN when the buffer is full).
 *   close(ctx, fd)         closes fd; the result is ignored by the module and a close is never retried.
 *   wait_readable(ctx, fds, n, timeout_ms) blocks until at least one of the n fds (0 <= n <= 1 + PLIS_MAX_CONN,
 *                          0 only from plis_wait_some, which then asks for a plain sleep of the timeout; each >= 0) is readable (POLLIN) or has hung up or failed (POLLHUP, POLLERR), or
 *                          until timeout_ms milliseconds passed (0 = do not block). Returns the number of ready
 *                          fds (>= 1), 0 on timeout, or -errno (-EINTR when a signal interrupted it). It must
 *                          not allocate. The fd for a listening socket is ready when a connection waits.
 *   wait_fd(ctx, fd, want_write, timeout_ms) blocks until the ONE fd (>= 0) is readable (POLLIN) or has hung up or
 *                          failed (POLLHUP, POLLERR) when want_write is false, or is writable (POLLOUT) or has hung
 *                          up or failed when want_write is true, or until timeout_ms milliseconds passed (0 = do
 *                          not block). Returns 1 when ready, 0 on timeout, or -errno (-EINTR when a signal
 *                          interrupted it). It must not allocate.
 * -EWOULDBLOCK is -EAGAIN. The real table `plis_sys_libc` implements these over socket(AF_INET, SOCK_STREAM |
 * SOCK_NONBLOCK | SOCK_CLOEXEC), setsockopt, bind, listen, getsockname, accept4(SOCK_NONBLOCK | SOCK_CLOEXEC),
 * recv, send(MSG_NOSIGNAL), close and poll (wait_readable and wait_fd; a POLLNVAL fd is -EBADF); it ignores ctx.
 *
 * ---- Result codes --------------------------------------------------------------------------------------
 *   PLIS_OK     done.
 *   PLIS_AGAIN  nothing now (not an error; outputs untouched; try again later).
 *   PLIS_NET    the OS call failed (any errno other than the AGAIN ones below); outputs untouched.
 *   PLIS_INUSE  (listen only) the fixed port asked for is already bound: the seam's bind gave -EADDRINUSE.
 *   PLIS_ARG    a NULL pointer the call needs, a zero cap or len, a conn that is not an open slot, or (listen)
 *               a plis_t that is already listening / (accept, wait, wait_conn, close) one that is not listening. No seam
 *               call, no state change.
 * For recv, send and accept, a seam result of -EAGAIN or -EINTR is PLIS_AGAIN; any other negative is PLIS_NET.
 * For plis_wait and plis_wait_conn only -EINTR is PLIS_AGAIN (together with a timeout); every other negative is PLIS_NET.
 *
 * ---- plis_listen(&port) --------------------------------------------------------------------------------
 * `*port` is IN-OUT. On entry it is the port to bind: 0 lets the kernel pick a free one (the behaviour before
 * this parameter was in-out), 1..65535 binds exactly that port on 127.0.0.1. On PLIS_OK it is the bound port
 * (1..65535): the requested one, or the kernel's pick. On any other result it is untouched. A caller that does
 * not initialise *port must set it to 0 first.
 * ARG checks first (p NULL, port NULL, already listening). Then, in this exact order, one seam call each:
 * socket, reuse_addr, bind(ip {127,0,0,1}, *port), listen(PLIS_BACKLOG), getsockname.
 *   - bind result -EADDRINUSE with a fixed port (*port != 0): PLIS_INUSE (another socket holds the port; see
 *     SO_REUSEADDR below). With *port == 0 the kernel chose the port, so no caller-named port is "in use" and
 *     -EADDRINUSE is PLIS_NET like any other failure.
 *   - any other negative result of any step, getsockname storing port 0, or (fixed port) getsockname storing a
 *     port other than the requested one: PLIS_NET. A privileged port (below 1024) the process may not bind
 *     gives -EACCES from bind and is therefore PLIS_NET, not a separate code.
 * On PLIS_INUSE and PLIS_NET alike: the fd, if socket gave one, is closed exactly once (close is not called when
 * socket itself failed), the plis_t is NOT listening with every slot free, no later step is attempted, and *port
 * is untouched; the call may be repeated, with the same or another port. On success: PLIS_OK, listening,
 * *port = the bound port. Nothing is closed. Listening and every connection slot free is the state after a
 * successful listen; the listener holds no connection.
 * Socket options: SO_REUSEADDR is set on every listener (the reuse_addr step), for a server that restarts: it
 * lets a new listener bind a port that a previous listener's connections still hold in TIME_WAIT, so
 * plis_close followed at once by plis_listen on the same port works. On Linux it does NOT let two sockets that
 * both listen share a port: a second listen on a port in use is PLIS_INUSE. SO_REUSEPORT is never set. No
 * other option is set; the socket is non-blocking and close-on-exec (see the seam).
 *
 * ---- plis_accept(&conn) --------------------------------------------------------------------------------
 * ARG checks first (p NULL, conn NULL, not listening). If all PLIS_MAX_CONN slots are in use: PLIS_AGAIN with
 * NO seam call (the waiting connection stays queued in the OS). Otherwise one accept on the listener fd:
 * a fd >= 0 goes in the LOWEST free slot, *conn = that slot index (0..PLIS_MAX_CONN-1, the handle), PLIS_OK;
 * -EAGAIN/-EINTR -> PLIS_AGAIN; any other negative -> PLIS_NET. *conn is untouched unless PLIS_OK. A closed
 * slot is free again, and its index may be handed out again.
 *
 * ---- plis_recv(conn, buf, cap, &n) ---------------------------------------------------------------------
 * ARG: p, buf or n NULL, cap == 0, conn >= PLIS_MAX_CONN or not an open slot. Then ONE recv(fd of conn, buf,
 * cap). >= 1 -> PLIS_OK, *n = that count. 0 -> PLIS_OK with *n = 0 (end of stream; the slot stays open and a
 * later recv asks the seam again). AGAIN/NET as above with *n untouched. recv never closes a connection, not
 * even after PLIS_NET: the caller closes it with plis_close_conn.
 *
 * ---- plis_send(conn, buf, len, &n) ---------------------------------------------------------------------
 * ARG: p, buf or n NULL, len == 0, conn >= PLIS_MAX_CONN or not an open slot. Then ONE send(fd of conn, buf,
 * len). >= 1 -> PLIS_OK, *n = the count taken (a short count is normal and never sent twice). 0 -> PLIS_AGAIN.
 * AGAIN/NET as above with *n untouched. send never closes a connection.
 *
 * ---- plis_wait(timeout_ms) -----------------------------------------------------------------------------
 * Blocks until the listener has a connection to accept or an accepted connection is readable (it has bytes, or
 * the peer finished sending or the connection failed: a following plis_recv then returns them, 0 or PLIS_NET),
 * or until timeout_ms milliseconds passed; 0 returns at once. ARG: p NULL or not listening (no seam call).
 * Otherwise ONE wait_readable call over the fd list: the listener fd first, then the fd of every open
 * connection in ascending slot order (n = 1 + the number of open connections, at most 1 + PLIS_MAX_CONN), with
 * timeout_ms unchanged. The list is built on the stack; nothing is allocated. A result >= 1 -> PLIS_OK
 * (something is ready; which one is not reported: call plis_accept and plis_recv, each one attempt). 0 ->
 * PLIS_AGAIN (timeout). -EINTR -> PLIS_AGAIN. Any other negative -> PLIS_NET. plis_wait changes no state and
 * makes no accept, recv, send or close call. Readiness is a hint: a following call may still say PLIS_AGAIN.
 * With a full connection table a waiting connection stays queued (plis_accept makes no call), so the listener fd
 * keeps the wait returning at once: close a connection first.
 *
 * ---- plis_wait_some(watch, timeout_ms) -----------------------------------------------------------------
 * As plis_wait, but over the fds the caller chooses: the listener fd only when `watch` has PLIS_WATCH_LISTENER,
 * then the fd of each open connection `conn` whose bit (1u << conn) is set in `watch`, in ascending slot order.
 * Bits of slots that are not open, and every other bit, are ignored. The list may be empty: then the one
 * wait_readable call has n = 0 and means "sleep the whole timeout" (the real table passes n through to poll,
 * which waits with no descriptors); n = 0 is made by this call only, plis_wait and plis_wait_conn never pass it.
 * ARG: p NULL or not listening (no seam call). Results, state and seam calls are those of plis_wait: ONE
 * wait_readable call, >= 1 -> PLIS_OK, 0 -> PLIS_AGAIN, -EINTR -> PLIS_AGAIN, any other negative -> PLIS_NET;
 * no state change and no accept, recv, send or close call. A caller that leaves a readable connection out of
 * `watch` is not woken by it, which is the point: a connection it will not read now cannot make the wait spin.
 *
 * ---- plis_wait_conn(conn, want, timeout_ms) ------------------------------------------------------------
 * Blocks until the ONE accepted connection `conn` is readable (PLIS_READABLE: it has bytes, or the peer finished
 * sending, or hung up, or the connection failed: a following plis_recv then returns them, 0 or PLIS_NET) or
 * writable (PLIS_WRITABLE: a following plis_send can take bytes, or fails), as `want` says, or until timeout_ms
 * milliseconds passed; 0 returns at once. The listener fd and the other connections are never part of this wait,
 * so a client queued on the listener does not wake it. ARG: p NULL, p not listening, conn not an open slot, or
 * want neither PLIS_READABLE nor PLIS_WRITABLE (no seam call). Otherwise ONE wait_fd call with the fd of conn,
 * want_write true for PLIS_WRITABLE, and timeout_ms unchanged. A result 1 -> PLIS_OK. 0 -> PLIS_AGAIN
 * (timeout). -EINTR -> PLIS_AGAIN. Any other negative -> PLIS_NET. It changes no state and makes no accept,
 * recv, send or close call. Readiness is a hint: a following call may still say PLIS_AGAIN.
 *
 * ---- plis_close_conn(conn) -----------------------------------------------------------------------------
 * ARG: p NULL, conn >= PLIS_MAX_CONN or not an open slot. Otherwise close(fd of conn) EXACTLY once, the slot is
 * free, PLIS_OK (whatever close returned). The listener is unaffected.
 *
 * ---- plis_close() --------------------------------------------------------------------------------------
 * ARG: p NULL or not listening. Otherwise close is called exactly once for each open connection in ascending
 * slot order, then exactly once for the listener, in that order; the plis_t is then not listening with every
 * slot free (it may listen again); PLIS_OK. close results are ignored.
 *
 * ---- init and accessors --------------------------------------------------------------------------------
 * plis_init makes no seam call. Re-initialising a listening plis_t leaks its descriptors: close it first.
 * plis_is_listening and plis_conn_open read the state only.
 */
#ifndef POSIX_LISTEN_POSIX_LISTEN_H
#define POSIX_LISTEN_POSIX_LISTEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PLIS_MAX_CONN 4u /* accepted connections held at once */
#define PLIS_BACKLOG 4   /* the backlog passed to the seam's listen */

typedef struct plis_sys_t {
    int64_t (*socket)(void *ctx);
    int64_t (*reuse_addr)(void *ctx, int fd);
    int64_t (*bind)(void *ctx, int fd, const uint8_t ip[4], uint16_t port);
    int64_t (*listen)(void *ctx, int fd, int backlog);
    int64_t (*getsockname)(void *ctx, int fd, uint16_t *port);
    int64_t (*accept)(void *ctx, int fd);
    int64_t (*recv)(void *ctx, int fd, void *buf, size_t cap);
    int64_t (*send)(void *ctx, int fd, const void *buf, size_t len);
    int64_t (*close)(void *ctx, int fd);
    int64_t (*wait_readable)(void *ctx, const int *fds, size_t n, uint32_t timeout_ms);
    int64_t (*wait_fd)(void *ctx, int fd, bool want_write, uint32_t timeout_ms);
} plis_sys_t;

/* The real libc table. */
extern const plis_sys_t plis_sys_libc;

typedef enum plis_rc_t { PLIS_OK = 0, PLIS_AGAIN, PLIS_NET, PLIS_ARG, PLIS_INUSE } plis_rc_t;

typedef enum plis_want_t { PLIS_READABLE = 1, PLIS_WRITABLE = 2 } plis_want_t;

/* Caller-provided storage (<= 128 bytes). Treat the fields as opaque; use only the functions. */
typedef struct plis_t {
    const plis_sys_t *sys;
    void *sys_ctx;
    int32_t lfd;                /* the listener fd, -1 when not listening */
    int32_t fd[PLIS_MAX_CONN];  /* accepted fds, -1 = free slot */
} plis_t;

/* Initialise over `sys`/`sys_ctx`: not listening, every slot free. Returns false and leaves *p untouched when
 * `p` or `sys` is NULL or any of the eleven functions is NULL. */
bool plis_init(plis_t *p, const plis_sys_t *sys, void *sys_ctx);

/* plis_init(p, &plis_sys_libc, NULL): false only when `p` is NULL. */
bool plis_init_real(plis_t *p);

/* True iff p is non-NULL and listening. */
bool plis_is_listening(const plis_t *p);

/* True iff p is non-NULL and slot `conn` holds an open connection. */
bool plis_conn_open(const plis_t *p, uint32_t conn);

/* *port in-out: the port to bind (0 = kernel picks) on entry, the bound port on PLIS_OK; see above. */
plis_rc_t plis_listen(plis_t *p, uint16_t *port);
plis_rc_t plis_accept(plis_t *p, uint32_t *conn);
plis_rc_t plis_recv(plis_t *p, uint32_t conn, void *buf, size_t cap, size_t *n);
plis_rc_t plis_send(plis_t *p, uint32_t conn, const void *buf, size_t len, size_t *n);
plis_rc_t plis_close_conn(plis_t *p, uint32_t conn);
plis_rc_t plis_wait(plis_t *p, uint32_t timeout_ms);

enum { PLIS_WATCH_LISTENER = 1u << PLIS_MAX_CONN };

plis_rc_t plis_wait_some(plis_t *p, uint32_t watch, uint32_t timeout_ms);

plis_rc_t plis_wait_conn(plis_t *p, uint32_t conn, plis_want_t want, uint32_t timeout_ms);
plis_rc_t plis_close(plis_t *p);

#endif
