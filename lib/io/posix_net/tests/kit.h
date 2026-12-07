/* Test scaffolding for posix_net: a scripted seam with virtual time. Test code, not product. One global kit
 * per test process (every ctest case runs in its own forked child). Virtual time advances ONLY through the
 * scripted poll results (a poll that times out advances the clock by its timeout) and the scripted connect
 * advance. kit.c is a source of every c_test that uses it. */
#ifndef POSIX_NET_TESTS_KIT_H
#define POSIX_NET_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_net/posix_net.h"

enum { K_RESOLVE = 1, K_SOCKET, K_CONNECT, K_SOERR, K_POLL, K_SEND, K_RECV, K_CLOSE, K_NOW };

typedef struct kev_t {
    int kind;
    int64_t a; /* RESOLVE: cap; SOCKET: family; CONNECT/SOERR/SEND/RECV/CLOSE: fd; POLL: fd */
    int64_t b; /* CONNECT: port; POLL: events; SEND: len; RECV: cap */
    int64_t c; /* POLL: timeout_ms */
} kev_t;

#define K_EV_MAX 512
#define K_SCRIPT_MAX 16
#define K_CAP_MAX 8192
#define K_T0 1000u
#define K_FD 7
#define K_TOKEN_PORT 4433u

/* A script: entry i answers call i; the last entry answers every later call. */
typedef struct kscript_t {
    int64_t v[K_SCRIPT_MAX];
    size_t n;
    size_t calls;
} kscript_t;

typedef struct kit_t {
    kev_t ev[K_EV_MAX];
    size_t nev;
    uint64_t t;
    int bad_ctx;
    /* resolver */
    int64_t resolve_rc;
    pnet_addr_t addrs[PNET_ADDR_MAX];
    size_t naddrs;
    char host[PNET_HOST_MAX + 2u];
    size_t resolve_calls;
    /* scripts */
    kscript_t sock, conn, soerr, poll, send, recv;
    uint64_t poll_adv[K_SCRIPT_MAX]; /* clock advance of a poll that returns > 0 or an error */
    uint64_t conn_adv;               /* clock advance of every connect call */
    int64_t close_rc;
    /* data */
    pnet_addr_t conn_addr[8];
    uint16_t conn_port[8];
    size_t nconn;
    unsigned char sent[K_CAP_MAX]; /* every byte accepted by send, in order */
    size_t nsent;
    unsigned char next_byte; /* recv fills buf with next_byte, next_byte+1, ... */
} kit_t;

/* The kit state is private to kit.c; the tests reach it through these accessors, under the names K and k_token. */
kit_t *kit_state(void);
int *kit_token_ptr(void);
#define K (*kit_state())
#define k_token (*kit_token_ptr())
extern const pnet_sys_t k_sys;

void posix_net_kit_reset(void);                                      /* defaults: one v4 address, every call succeeds */
void kit_set(kscript_t *s, const int64_t *v, size_t n);
pnet_addr_t kit_v4(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
pnet_addr_t kit_v6_last(uint8_t last);                     /* 2001:db8::<last> */
size_t posix_net_kit_count(int kind);
size_t kit_nth(int kind, size_t i);                        /* index in K.ev of the i-th event of that kind */
int kit_matches(const int *kinds, size_t n);               /* 1 iff the event kinds are exactly these */
core_str_t kit_str(const char *c);

#define KIT_SET(script, ...)                                          \
    do {                                                              \
        static const int64_t kv_[] = {__VA_ARGS__};                   \
        kit_set(&K.script, kv_, sizeof kv_ / sizeof kv_[0]);          \
    } while (0)

#define KIT_SEQ(t, ...)                                               \
    do {                                                              \
        static const int ks_[] = {__VA_ARGS__};                       \
        CHECK((t), kit_matches(ks_, sizeof ks_ / sizeof ks_[0]));     \
    } while (0)

#define KIT_NOSEQ(t) CHECK_EQ_U64((t), K.nev, 0)

#endif
