#include <string.h>

#include "lib/sim/simnet/simnet.h"

#define CAP_MAX ((uint32_t)1 << 30)

enum { ST_CLOSED = 0, ST_OPEN, ST_BROKEN };

/* Per-connection state; zeroed at every successful connect. */
typedef struct conn_t {
    uint64_t deadline, produced, rx, tx, hold_until, late_until;
    uint32_t cut_k, cut_d, late_d, sw_k;
    uint8_t cut_kind;
    bool has_late, has_sw;
} conn_t;

typedef struct impl_t {
    simclock_t *clk;
    const simnet_peer_ops_t *ops;
    void *peer;
    uint8_t *p2c;
    uint32_t mask, narmed;
    uint8_t state;
    bool has_rng;
    simnet_fault_t armed[SIMNET_MAX_FAULTS];
    simnet_stats_t st;
    simrng_t rng;
    conn_t c;
} impl_t;

_Static_assert(sizeof(impl_t) <= SIMNET_STATE_BYTES, "simnet state too large");

/* Connect-phase faults taken from the armed list. */
typedef struct plan_t {
    bool refuse, stall, has_delay;
    uint32_t delay_ms;
} plan_t;

/* An initialised simnet has its ops table set; a zeroed one (or NULL) is "not usable". */
static impl_t *get(void *ctx) {
    impl_t *s = ctx;
    return (s != NULL && s->ops != NULL) ? s : NULL;
}

static uint64_t now_ms(const impl_t *s) {
    ports_clock_t c = simclock_port(s->clk);
    return c.ops->now_ms(c.ctx);
}

/* Moves the clock forward to t (never backwards). */
static void advance_to(const impl_t *s, uint64_t t) {
    uint64_t now = now_ms(s);
    if (t > now) {
        simclock_advance(s->clk, t - now);
    }
}

static bool cap_ok(uint32_t cap) {
    return cap != 0 && cap <= CAP_MAX && (cap & (cap - 1u)) == 0;
}

static bool cfg_ok(const simnet_cfg_t *cfg) {
    const simnet_peer_ops_t *o = cfg->ops;
    if (cfg->clock == NULL || o == NULL) {
        return false;
    }
    if (o->accept == NULL || o->on_bytes == NULL || o->next_due == NULL || o->emit == NULL || o->on_close == NULL) {
        return false;
    }
    if (cfg->c2p_buf == NULL || cfg->p2c_buf == NULL) {
        return false;
    }
    return cap_ok(cfg->c2p_cap) && cap_ok(cfg->p2c_cap);
}

bool simnet_init(simnet_t *n, const simnet_cfg_t *cfg) {
    impl_t *s;
    if (n == NULL) {
        return false;
    }
    memset(n, 0, sizeof *n);
    if (cfg == NULL || !cfg_ok(cfg)) {
        return false;
    }
    s = (impl_t *)n;
    s->clk = cfg->clock;
    s->ops = cfg->ops;
    s->peer = cfg->peer;
    s->p2c = cfg->p2c_buf;
    s->mask = cfg->p2c_cap - 1u;
    if (cfg->rng != NULL) {
        s->rng = *cfg->rng;
        s->has_rng = true;
    }
    return true;
}

/* ---- arming ---------------------------------------------------------------------------------------------- */

static bool arm_fault(impl_t *s, const simnet_fault_t *f) {
    if (f == NULL || f->kind == 0 || f->kind > SIMNET_FAULT_LAST || s->narmed >= SIMNET_MAX_FAULTS) {
        return false;
    }
    s->armed[s->narmed] = *f;
    s->narmed++;
    return true;
}

bool simnet_arm(simnet_t *n, const simnet_fault_t *f) {
    impl_t *s = get(n);
    return s != NULL && arm_fault(s, f);
}

bool simnet_arm_random(simnet_t *n, uint32_t max_after_bytes, uint32_t max_delay_ms, simnet_fault_t *out) {
    impl_t *s = get(n);
    simnet_fault_t f;
    bool armed;
    if (s == NULL || !s->has_rng) {
        return false;
    }
    f.kind = (uint8_t)(1u + simrng_below(&s->rng, SIMNET_FAULT_LAST));
    f.after_bytes = (uint32_t)simrng_below(&s->rng, (uint64_t)max_after_bytes + 1u);
    f.delay_ms = (uint32_t)simrng_below(&s->rng, (uint64_t)max_delay_ms + 1u);
    armed = arm_fault(s, &f);
    if (out != NULL) {
        *out = f;
    }
    return armed;
}

static const simnet_stats_t ZERO_STATS;

uint32_t simnet_armed(const simnet_t *n) {
    return n == NULL ? 0 : ((const impl_t *)n)->narmed;
}

simnet_stats_t simnet_stats(const simnet_t *n) {
    return n == NULL ? ZERO_STATS : ((const impl_t *)n)->st;
}

/* ---- connect --------------------------------------------------------------------------------------------- */

static void take_connect_fault(plan_t *p, const simnet_fault_t *f) {
    if (f->kind == SIMNET_FAULT_REFUSE) {
        p->refuse = true;
    } else if (f->kind == SIMNET_FAULT_CONNECT_STALL) {
        p->stall = true;
    } else if (f->kind == SIMNET_FAULT_CONNECT_DELAY && !p->has_delay) {
        p->has_delay = true;
        p->delay_ms = f->delay_ms;
    }
}

static void take_data_fault(conn_t *c, const simnet_fault_t *f) {
    switch (f->kind) {
    case SIMNET_FAULT_STALL_AFTER:
    case SIMNET_FAULT_PARTIAL_FRAME:
    case SIMNET_FAULT_RESET:
    case SIMNET_FAULT_EOF_AFTER:
        if (c->cut_kind == 0) {
            c->cut_kind = f->kind;
            c->cut_k = f->after_bytes;
            c->cut_d = f->delay_ms;
        }
        break;
    case SIMNET_FAULT_LATE_REPLY:
        if (!c->has_late) {
            c->has_late = true;
            c->late_d = f->delay_ms;
        }
        break;
    case SIMNET_FAULT_SHORT_WRITE:
        if (!c->has_sw) {
            c->has_sw = true;
            c->sw_k = f->after_bytes;
        }
        break;
    default:
        break;
    }
}

/* Rule 4: consumes the armed list; data faults land in a fresh conn_t. */
static plan_t consume_faults(impl_t *s) {
    plan_t p;
    uint32_t i;
    memset(&p, 0, sizeof p);
    memset(&s->c, 0, sizeof s->c);
    for (i = 0; i < s->narmed; i++) {
        take_connect_fault(&p, &s->armed[i]);
        take_data_fault(&s->c, &s->armed[i]);
    }
    s->narmed = 0;
    return p;
}

/* Rule 4 outcome for the connect phase; OK means "continue with accept". */
static ports_stream_err_t connect_phase(const impl_t *s, const plan_t *p, uint64_t deadline) {
    uint64_t now = now_ms(s);
    if (p->refuse) {
        return PORTS_STREAM_E_NET;
    }
    if (p->stall) {
        if (deadline == 0) {
            return PORTS_STREAM_E_NET;
        }
        advance_to(s, deadline);
        return PORTS_STREAM_E_TIMEOUT;
    }
    if (p->has_delay) {
        if (deadline != 0 && now + p->delay_ms >= deadline) {
            advance_to(s, deadline);
            return PORTS_STREAM_E_TIMEOUT;
        }
        advance_to(s, now + p->delay_ms);
    }
    return PORTS_STREAM_OK;
}

/* PARTIAL_FRAME: once rx reaches the cut point the later bytes are withheld for the fault's delay. */
static void start_hold(impl_t *s) {
    if (s->c.cut_kind == SIMNET_FAULT_PARTIAL_FRAME && s->c.rx == s->c.cut_k) {
        s->c.hold_until = now_ms(s) + s->c.cut_d;
    }
}

static ports_stream_err_t st_connect(void *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms) {
    impl_t *s = get(ctx);
    plan_t plan;
    ports_stream_err_t e;
    if (s == NULL || host.ptr == NULL || host.len == 0 || port == 0) {
        return PORTS_STREAM_E_ARG;
    }
    s->st.connect_calls++;
    if (s->state != ST_CLOSED) {
        return PORTS_STREAM_E_NET;
    }
    if (deadline_ms != 0 && now_ms(s) >= deadline_ms) {
        return PORTS_STREAM_E_TIMEOUT;
    }
    plan = consume_faults(s);
    e = connect_phase(s, &plan, deadline_ms);
    if (e != PORTS_STREAM_OK) {
        return e;
    }
    if (!s->ops->accept(s->peer, host, port, now_ms(s)).accepted) {
        return PORTS_STREAM_E_NET;
    }
    s->state = ST_OPEN;
    s->c.deadline = deadline_ms;
    start_hold(s);
    s->st.connects++;
    return PORTS_STREAM_OK;
}

/* ---- write ----------------------------------------------------------------------------------------------- */

/* The RESET check: breaks the connection when exactly k bytes were returned. */
static bool reset_hit(impl_t *s) {
    if (s->c.cut_kind != SIMNET_FAULT_RESET || s->c.rx != s->c.cut_k) {
        return false;
    }
    s->state = ST_BROKEN;
    s->st.resets++;
    return true;
}

static void deliver(impl_t *s, const uint8_t *p, size_t len) {
    if (len == 0) {
        return;
    }
    s->ops->on_bytes(s->peer, p, len, now_ms(s));
    s->c.tx += len;
    s->st.bytes_to_peer += len;
}

static ports_stream_err_t st_write(void *ctx, const void *buf, size_t len) {
    impl_t *s = get(ctx);
    if (s == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (len == 0) {
        return PORTS_STREAM_OK;
    }
    if (buf == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (s->state == ST_CLOSED) {
        return PORTS_STREAM_E_CLOSED;
    }
    if (s->state == ST_BROKEN || reset_hit(s)) {
        return PORTS_STREAM_E_NET;
    }
    if (s->c.has_sw && s->c.tx + len > s->c.sw_k) {
        deliver(s, buf, (size_t)(s->c.sw_k - s->c.tx));
        s->state = ST_BROKEN;
        s->st.resets++;
        return PORTS_STREAM_E_NET;
    }
    deliver(s, buf, len);
    return PORTS_STREAM_OK;
}

/* ---- read ------------------------------------------------------------------------------------------------ */

static bool limits_peer(const conn_t *c) {
    return c->cut_kind == SIMNET_FAULT_STALL_AFTER || c->cut_kind == SIMNET_FAULT_EOF_AFTER;
}

/* Collects the peer's emissions into p2c at the current clock reading. */
static void pull(impl_t *s) {
    uint64_t now = now_ms(s);
    uint64_t size = (uint64_t)s->mask + 1u;
    for (;;) {
        uint64_t due = s->ops->next_due(s->peer, now);
        uint64_t idx = s->c.produced & s->mask;
        uint64_t room = size - (s->c.produced - s->c.rx);
        size_t got;
        if (due == 0 || due > now) {
            return;
        }
        if (room > size - idx) {
            room = size - idx;
        }
        if (limits_peer(&s->c) && room > s->c.cut_k - s->c.produced) {
            room = s->c.cut_k - s->c.produced;
        }
        if (room == 0) {
            return;
        }
        got = s->ops->emit(s->peer, now, s->p2c + idx, (size_t)room);
        if (got == 0) {
            return;
        }
        if (s->c.has_late && s->c.produced == 0) {
            s->c.late_until = now + s->c.late_d;
        }
        s->c.produced += got;
    }
}

/* The most bytes the faults in effect let a read return now (UINT64_MAX: no limit). */
static uint64_t allowance(const impl_t *s, uint64_t now) {
    const conn_t *c = &s->c;
    if (now < c->late_until) {
        return 0;
    }
    if (c->cut_kind == 0) {
        return UINT64_MAX;
    }
    if (c->cut_kind == SIMNET_FAULT_PARTIAL_FRAME && c->rx >= c->cut_k) {
        return now < c->hold_until ? 0 : UINT64_MAX;
    }
    return c->cut_k - c->rx;
}

/* Copies up to cap bytes, at most the buffered ones and at most lim, out of p2c; returns the count. */
static size_t take(impl_t *s, uint8_t *out, size_t cap, uint64_t lim) {
    uint64_t avail = s->c.produced - s->c.rx;
    size_t m;
    for (m = 0; m < cap && m < avail && m < lim; m++) {
        out[m] = s->p2c[(s->c.rx + m) & s->mask];
    }
    s->c.rx += m;
    s->st.bytes_to_client += m;
    start_hold(s);
    return m;
}

/* The earlier of the event time t (0: none yet) and the candidate c, if c lies after now. */
static uint64_t earliest(uint64_t t, uint64_t c, uint64_t now) {
    return (c > now && (t == 0 || c < t)) ? c : t;
}

/* Step 4: the earliest future event, or 0 when there is none. */
static uint64_t next_event(const impl_t *s, uint64_t now) {
    uint64_t due = s->ops->next_due(s->peer, now);
    uint64_t t = 0;
    if (!(limits_peer(&s->c) && s->c.produced >= s->c.cut_k)) {
        t = earliest(t, due, now);
    }
    t = earliest(t, s->c.hold_until, now);
    return earliest(t, s->c.late_until, now);
}

/* Step 4: OK means the clock moved to the event and the read restarts. */
static ports_stream_err_t block(impl_t *s) {
    uint64_t now = now_ms(s);
    uint64_t t = next_event(s, now);
    if (s->c.deadline != 0 && (t == 0 || t >= s->c.deadline)) {
        advance_to(s, s->c.deadline);
        return PORTS_STREAM_E_TIMEOUT;
    }
    if (t == 0) {
        s->state = ST_BROKEN;
        return PORTS_STREAM_E_NET;
    }
    advance_to(s, t);
    return PORTS_STREAM_OK;
}

static ports_stream_err_t st_read(void *ctx, void *buf, size_t cap, size_t *n) {
    impl_t *s = get(ctx);
    if (s == NULL || buf == NULL || cap == 0 || n == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (s->state == ST_CLOSED) {
        return PORTS_STREAM_E_CLOSED;
    }
    if (s->state == ST_BROKEN || reset_hit(s)) {
        return PORTS_STREAM_E_NET;
    }
    for (;;) {
        uint64_t lim;
        ports_stream_err_t e;
        if (s->c.cut_kind == SIMNET_FAULT_EOF_AFTER && s->c.rx == s->c.cut_k) {
            *n = 0;
            return PORTS_STREAM_OK;
        }
        pull(s);
        lim = allowance(s, now_ms(s));
        if (s->c.produced > s->c.rx && lim > 0) {
            *n = take(s, buf, cap, lim);
            return PORTS_STREAM_OK;
        }
        e = block(s);
        if (e != PORTS_STREAM_OK) {
            return e;
        }
    }
}

static ports_stream_err_t st_close(void *ctx) {
    impl_t *s = get(ctx);
    if (s == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (s->state == ST_CLOSED) {
        return PORTS_STREAM_E_CLOSED;
    }
    s->ops->on_close(s->peer);
    s->state = ST_CLOSED;
    s->st.closes++;
    return PORTS_STREAM_OK;
}

static const ports_stream_ops_t OPS = {st_connect, st_write, st_read, st_close};

ports_stream_t simnet_port(simnet_t *n) {
    ports_stream_t p;
    p.ops = &OPS;
    p.ctx = n;
    return p;
}
