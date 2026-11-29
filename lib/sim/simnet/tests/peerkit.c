#include "lib/sim/simnet/tests/peerkit.h"

/* ---- scripted peers (written in the test; the simnet only sees the ops table) ---- */


static peer_t g_peer;
static simnet_t g_net;
static simclock_t g_clock;
static simrng_t g_rng;
static uint8_t g_c2p[PEERKIT_C2P_CAP], g_p2c[1024];

peer_t *peerkit_peer(void) {
    return &g_peer;
}

simnet_t *peerkit_net(void) {
    return &g_net;
}

simclock_t *peerkit_clock(void) {
    return &g_clock;
}

simrng_t *peerkit_rng(void) {
    return &g_rng;
}

uint8_t *peerkit_c2p(void) {
    return g_c2p;
}

uint8_t *peerkit_p2c(void) {
    return g_p2c;
}

static simnet_accept_t p_accept(void *pp, core_str_t host, uint16_t port, uint64_t now) {
    peer_t *p = (peer_t *)pp;
    p->accepts++;
    p->accept_now = now;
    p->port = port;
    p->hostlen = host.len < sizeof p->host ? host.len : sizeof p->host;
    memcpy(p->host, host.ptr, p->hostlen);
    if (p->refuse) return (simnet_accept_t){false};
    p->elen = 0;
    p->nq = 0;
    p->off = 0;
    p->seq = 0;
    p->cnt = 0;
    p->nxt = now + p->period;
    p->left = p->total;
    p->choff = 0;
    return (simnet_accept_t){true};
}

static void p_on_bytes(void *pp, const uint8_t *b, size_t n, uint64_t now) {
    peer_t *p = (peer_t *)pp;
    size_t i;
    if (n < p->min_chunk) p->min_chunk = n;
    p->got_calls++;
    p->got_now = now;
    for (i = 0; i < n; i++) {
        if (p->gotlen < sizeof p->got) p->got[p->gotlen++] = b[i];
        if (p->mode == M_ECHO && p->elen < sizeof p->eb) {
            p->eb[p->elen++] = b[i];
            p->eat = now;
        }
        if (p->mode == M_RESP && b[i] == '\n' && p->nq < 8) p->due[p->nq++] = now + p->delay;
    }
}

static uint64_t p_next_due(void *pp, uint64_t now) {
    peer_t *p = (peer_t *)pp;
    (void)now;
    if (p->mode == M_ECHO) return p->elen ? p->eat : 0;
    if (p->mode == M_RESP) return p->nq ? p->due[0] : 0;
    if (p->mode == M_RAW) return p->raw_n ? p->raw_due : 0;
    return p->left ? p->nxt : 0;
}

static size_t p_emit(void *pp, uint64_t now, uint8_t *out, size_t cap) {
    peer_t *p = (peer_t *)pp;
    size_t n = 0, i;
    if (cap > p->max_emit_cap) p->max_emit_cap = cap;
    p->last_emit_now = now;
    p->last_emit_cap = cap;
    p->emit_calls++;
    if (cap == 0) p->zero_cap_calls++;
    if (p->ask_limit != 0 && cap > p->ask_limit - p->emitted_total) p->over_ask++;
    if (p->mode == M_RAW) {
        n = p->raw_n < cap ? p->raw_n : cap;
        if (p->raw_step != 0 && n > p->raw_step) n = p->raw_step;
        if (now < p->raw_due) p->early_emits++;
        for (i = 0; i < n; i++) out[i] = (uint8_t)(p->raw_cnt++ & 0xffu);
        p->raw_n -= n;
        p->emitted_total += n;
        return n;
    }
    if (p->mode == M_ECHO) {
        n = p->elen < cap ? p->elen : cap;
        memcpy(out, p->eb, n);
        memmove(p->eb, p->eb + n, p->elen - n);
        p->elen -= n;
    } else if (p->mode == M_RESP) {
        if (p->nq == 0 || p->due[0] > now) return 0;
        for (n = 0; n < cap && p->off < FRAME; n++, p->off++) {
            size_t k = p->off;
            out[n] = k == 0 ? 10u : k == FRAME - 1u ? (uint8_t)('0' + p->seq % 10u) : (uint8_t)('a' + k - 1u);
        }
        if (p->off == FRAME) {
            for (i = 1; i < p->nq; i++) p->due[i - 1u] = p->due[i];
            p->nq--;
            p->off = 0;
            p->seq++;
        }
    } else {
        if (p->left == 0 || p->nxt > now) return 0;
        for (n = 0; n < cap && p->choff < p->chunk; n++, p->choff++) out[n] = (uint8_t)(p->cnt++ & 0xffu);
        if (p->choff == p->chunk) {
            p->choff = 0;
            p->left--;
            p->nxt += p->period;
        }
    }
    p->emitted_total += n;
    return n;
}

static void p_on_close(void *pp) {
    ((peer_t *)pp)->closes++;
}

const simnet_peer_ops_t PEER_OPS = {p_accept, p_on_bytes, p_next_due, p_emit, p_on_close};

/* The first byte of the expected responder frame n (n = 0 for the first reply of a connection). */
void frame_bytes(unsigned seq, uint8_t *f) {
    size_t k;
    f[0] = 10;
    for (k = 1; k < FRAME - 1u; k++) f[k] = (uint8_t)('a' + k - 1u);
    f[FRAME - 1u] = (uint8_t)('0' + seq % 10u);
}

/* Fresh world: clock at `start`, a peer of `mode`, p2c buffer of p2c_cap bytes (power of two <= 1024),
 * rng seeded with `seed` (0: no rng). Returns the stream port. */
ports_stream_t setup(ctest_t *t, int mode, uint64_t start, uint32_t p2c_cap, uint64_t seed) {
    simnet_cfg_t cfg;
    memset(&P, 0, sizeof P);
    P.mode = mode;
    P.min_chunk = (size_t)-1;
    P.delay = 100;
    P.period = 100;
    P.chunk = 8;
    P.total = 5;
    simclock_init(&CK, start);
    memset(&cfg, 0, sizeof cfg);
    cfg.clock = &CK;
    cfg.ops = &PEER_OPS;
    cfg.peer = &P;
    cfg.c2p_buf = C2P;
    cfg.c2p_cap = sizeof g_c2p;
    cfg.p2c_buf = P2C;
    cfg.p2c_cap = p2c_cap;
    if (seed != 0) {
        simrng_seed(&RG, seed);
        cfg.rng = &RG;
    }
    CHECK(t, simnet_init(&N, &cfg));
    return simnet_port(&N);
}

uint64_t clk(void) {
    return CK.mono_ms;
}

core_str_t hostn(void) {
    return core_str_from_cstr("peer.local");
}

ports_stream_err_t conn(ports_stream_t s, uint64_t deadline) {
    return s.ops->connect(s.ctx, hostn(), 4196, deadline);
}

ports_stream_err_t wr(ports_stream_t s, const char *str) {
    return s.ops->write(s.ctx, str, strlen(str));
}

ports_stream_err_t rd(ports_stream_t s, void *buf, size_t cap, size_t *n) {
    return s.ops->read(s.ctx, buf, cap, n);
}

ports_stream_err_t cl(ports_stream_t s) {
    return s.ops->close(s.ctx);
}

void arm(ctest_t *t, uint8_t kind, uint32_t after, uint32_t delay) {
    simnet_fault_t f;
    f.kind = kind;
    f.after_bytes = after;
    f.delay_ms = delay;
    CHECK(t, simnet_arm(&N, &f));
}


/* Reads until `want` bytes arrived or a call fails/EOFs. Returns the first non-OK status, or 100 for EOF
 * before `want`, or 0. *got = bytes stored. Reads at most want - got each time. */
int read_all(ports_stream_t s, uint8_t *buf, size_t want, size_t *got) {
    *got = 0;
    while (*got < want) {
        size_t n = 7777;
        ports_stream_err_t e = rd(s, buf + *got, want - *got, &n);
        if (e != E_OK) return (int)e;
        if (n == 0) return 100;
        *got += n;
    }
    return 0;
}
