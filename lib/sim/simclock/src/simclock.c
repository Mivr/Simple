#include "lib/sim/simclock/simclock.h"

void simclock_init(simclock_t *c, uint64_t start_ms) {
    if (c == NULL) {
        return;
    }
    c->mono_ms = start_ms == 0 ? 1 : start_ms;
    c->wall_synced = false;
}

/* wall += add_sec seconds and add_ms milliseconds (add_ms < 2000), saturating at (INT64_MAX, 999). */
static void wall_add(simclock_t *c, uint64_t add_sec, uint32_t add_ms) {
    uint32_t total_ms = (uint32_t)c->wall_ms + add_ms;
    uint64_t room = (uint64_t)INT64_MAX - (uint64_t)c->wall_sec;
    uint64_t carry = add_sec + total_ms / 1000u;
    if (carry > room) {
        c->wall_sec = INT64_MAX;
        c->wall_ms = 999;
        return;
    }
    c->wall_sec = (int64_t)((uint64_t)c->wall_sec + carry);
    c->wall_ms = (uint16_t)(total_ms % 1000u);
}

void simclock_advance(simclock_t *c, uint64_t ms) {
    if (c == NULL) {
        return;
    }
    uint64_t sum = c->mono_ms + ms;
    c->mono_ms = sum < c->mono_ms ? UINT64_MAX : sum;
    if (c->wall_synced) {
        wall_add(c, ms / 1000u, (uint32_t)(ms % 1000u));
    }
}

void simclock_wall_set(simclock_t *c, int64_t utc_sec, uint16_t ms) {
    if (c == NULL) {
        return;
    }
    c->wall_sec = utc_sec;
    c->wall_ms = 0;
    c->wall_synced = true;
    wall_add(c, ms / 1000u, ms % 1000u);
}

static uint64_t port_now_ms(void *ctx) {
    const simclock_t *c = ctx;
    return c == NULL ? 1 : c->mono_ms;
}

static ports_wall_err_t port_now_utc(void *ctx, ports_wall_time_t *out) {
    const simclock_t *c = ctx;
    if (out == NULL) {
        return PORTS_WALL_E_ARG;
    }
    if (c == NULL || !c->wall_synced) {
        return PORTS_WALL_E_UNSYNCED;
    }
    out->sec = c->wall_sec;
    out->ms = c->wall_ms;
    return PORTS_WALL_OK;
}

static const ports_clock_ops_t k_clock_ops = {port_now_ms};
static const ports_wall_ops_t k_wall_ops = {port_now_utc};

ports_clock_t simclock_port(simclock_t *c) {
    ports_clock_t p = {&k_clock_ops, c};
    return p;
}

ports_wall_t simclock_wall_port(simclock_t *c) {
    ports_wall_t p = {&k_wall_ops, c};
    return p;
}

ports_wall_err_t simclock_wall_now(simclock_t *clock, ports_wall_time_t *now) {
    return port_now_utc(clock, now);
}
