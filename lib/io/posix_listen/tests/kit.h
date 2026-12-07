/* Test scaffolding for posix_listen: a scripted seam with an event log. Test code, not product. One global kit
 * per test process (every ctest case runs in its own forked child). kit.c is a source of every c_test that
 * uses it. */
#ifndef POSIX_LISTEN_TESTS_KIT_H
#define POSIX_LISTEN_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_listen/posix_listen.h"

enum { K_SOCKET = 1, K_REUSE, K_BIND, K_LISTEN, K_GSN, K_ACCEPT, K_RECV, K_SEND, K_CLOSE, K_WAIT, K_WAITFD };

typedef struct kev_t {
    int kind;
    int64_t a; /* every kind except SOCKET: the fd (WAIT: the number of fds) */
    int64_t b; /* BIND: port; LISTEN: backlog; RECV: cap; SEND: len; WAIT, WAITFD: timeout_ms */
} kev_t;

#define K_EV_MAX 128
#define K_SCRIPT_MAX 16
#define K_CAP_MAX 512
#define K_LFD 9      /* the default fd socket returns */
#define K_WAIT_FDS 8 /* fds of the last WAIT call kept in kit_t */
#define K_PORT 40123 /* the default port getsockname stores */

/* A script: entry i answers call i; the last entry answers every later call. */
typedef struct kscript_t {
    int64_t v[K_SCRIPT_MAX];
    size_t n;
    size_t calls;
} kscript_t;

typedef struct kit_t {
    kev_t ev[K_EV_MAX];
    size_t nev;
    int bad_ctx;
    kscript_t sock, reuse, bind, listen, gsn, accept, recv, send, close, wait, waitfd;
    int wait_fds[K_WAIT_FDS]; /* the fd list of the last wait_readable call */
    size_t wait_n;
    int waitfd_write; /* want_write of the last wait_fd call */
    uint8_t bind_ip[4];
    int bind_calls;
    unsigned char sent[K_CAP_MAX]; /* every byte taken by send, in order */
    size_t nsent;
    unsigned char next_byte; /* recv fills buf with next_byte, next_byte+1, ... */
} kit_t;

/* The kit state is private to kit.c; the tests reach it through these accessors, under the names K and k_token. */
kit_t *posix_listen_kit_state(void);
int *posix_listen_kit_token_ptr(void);
#define K (*posix_listen_kit_state())
#define k_token (*posix_listen_kit_token_ptr())
extern const plis_sys_t posix_listen_k_sys;

void posix_listen_kit_reset(void); /* defaults: every call succeeds; socket gives K_LFD, getsockname K_PORT, accept 20, 21, ..., wait_readable 1 */
void posix_listen_kit_set(kscript_t *s, const int64_t *v, size_t n);
size_t posix_listen_kit_count(int kind);
size_t posix_listen_kit_nth(int kind, size_t i); /* index in K.ev of the i-th event of that kind, or K_EV_MAX */
int posix_listen_kit_matches(const int *kinds, size_t n); /* 1 iff the event kinds are exactly these */
/* Closes recorded, in order: the fds of the K_CLOSE events. Returns how many were stored (<= cap). */
size_t kit_closed(int64_t *out, size_t cap);

#define KIT_SET(script, ...)                                          \
    do {                                                              \
        static const int64_t kv_[] = {__VA_ARGS__};                   \
        posix_listen_kit_set(&K.script, kv_, sizeof kv_ / sizeof kv_[0]);          \
    } while (0)

#define KIT_SEQ(t, ...)                                               \
    do {                                                              \
        static const int ks_[] = {__VA_ARGS__};                       \
        CHECK((t), posix_listen_kit_matches(ks_, sizeof ks_ / sizeof ks_[0]));     \
    } while (0)

#define KIT_NOSEQ(t) CHECK_EQ_U64((t), K.nev, 0)

#endif
