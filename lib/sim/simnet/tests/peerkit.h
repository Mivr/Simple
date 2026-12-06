/* Shared scripted peers and helpers for the simnet tests (echo, request/response, chatty). Test-only. */
#ifndef SIMNET_PEERKIT_H
#define SIMNET_PEERKIT_H

#include <stdint.h>
#include <string.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simnet/simnet.h"
#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

enum { M_ECHO = 0, M_RESP = 1, M_CHAT = 2, M_RAW = 3 };
#define FRAME 11u /* responder frame: [10]['a'..'i'][digit] */

#define E_OK PORTS_STREAM_OK
#define E_NET PORTS_STREAM_E_NET
#define E_TMO PORTS_STREAM_E_TIMEOUT
#define E_CLS PORTS_STREAM_E_CLOSED
#define E_ARG PORTS_STREAM_E_ARG

typedef struct peer_t {
    int mode, refuse, accepts, closes;
    uint64_t accept_now;
    char host[32];
    size_t hostlen;
    uint16_t port;
    uint8_t got[1024];
    size_t gotlen, got_calls, min_chunk;
    uint64_t got_now;
    size_t max_emit_cap, emitted_total;
    uint64_t last_emit_now;
    uint8_t eb[1024];
    size_t elen;
    uint64_t eat;
    uint64_t delay, due[8];
    size_t nq, off;
    unsigned seq;
    uint64_t period, nxt;
    size_t chunk, total, left, choff;
    unsigned cnt;
    /* M_RAW: next_due returns raw_due while raw_n > 0; emit does NOT check the time; raw_step limits bytes per call */
    uint64_t raw_due;
    size_t raw_n, raw_step, emit_calls, early_emits, last_emit_cap, zero_cap_calls, ask_limit, over_ask;
    unsigned raw_cnt;
} peer_t;

/* The fixture objects are private to peerkit.c; the tests reach them through these accessors, under the old names. */
peer_t *peerkit_peer(void);
simnet_t *peerkit_net(void);
simclock_t *peerkit_clock(void);
simrng_t *peerkit_rng(void);
uint8_t *peerkit_c2p(void);
uint8_t *peerkit_p2c(void);
#define P (*peerkit_peer())
#define N (*peerkit_net())
#define CK (*peerkit_clock())
#define RG (*peerkit_rng())
#define C2P (peerkit_c2p())
#define P2C (peerkit_p2c())
#define PEERKIT_C2P_CAP 64u
extern const simnet_peer_ops_t PEER_OPS;

void frame_bytes(unsigned seq, uint8_t *f);
ports_stream_t setup(ctest_t *t, int mode, uint64_t start, uint32_t p2c_cap, uint64_t seed);
uint64_t clk(void);
core_str_t hostn(void);
ports_stream_err_t conn(ports_stream_t s, uint64_t deadline);
ports_stream_err_t wr(ports_stream_t s, const char *str);
ports_stream_err_t rd(ports_stream_t s, void *buf, size_t cap, size_t *n);
ports_stream_err_t cl(ports_stream_t s);
void arm(ctest_t *t, uint8_t kind, uint32_t after, uint32_t delay);
int read_all(ports_stream_t s, uint8_t *buf, size_t want, size_t *got);

#endif
