/* posix_clock: monotonic and wall ports over a clock_gettime seam. */
#include "lib/io/posix_clock/posix_clock.h"

#define MS_PER_SEC INT64_C(1000)
#define NS_PER_MS INT64_C(1000000)
#define MAX_NSEC INT64_C(999999999)

/* One seam call; true iff it returned a valid reading. Counts a fault otherwise. */
static bool read_clock(posix_clock_t *c, int clock_id, int64_t *sec, int64_t *nsec) {
    int64_t s;
    int64_t n;
    int64_t rc = c->sys->gettime(c->sys_ctx, clock_id, &s, &n);
    if (rc != 0 || s < 0 || n < 0 || n > MAX_NSEC) {
        c->faults++;
        return false;
    }
    *sec = s;
    *nsec = n;
    return true;
}

/* sec * 1000 + nsec / 1000000, saturating at UINT64_MAX. Inputs are valid readings. */
static uint64_t to_ms(int64_t sec, int64_t nsec) {
    uint64_t frac = (uint64_t)(nsec / NS_PER_MS);
    uint64_t s = (uint64_t)sec;
    if (s > UINT64_MAX / 1000u) {
        return UINT64_MAX;
    }
    s *= 1000u;
    uint64_t total = s + frac;
    return total < s ? UINT64_MAX : total;
}

static uint64_t mono_now(void *ctx) {
    posix_clock_t *c = ctx;
    if (c == NULL) {
        return 1;
    }
    int64_t sec;
    int64_t nsec;
    if (read_clock(c, POSIX_CLOCK_MONOTONIC, &sec, &nsec)) {
        uint64_t ms = to_ms(sec, nsec);
        if (ms > c->last_ms) {
            c->last_ms = ms;
        }
    }
    return c->last_ms;
}

static ports_wall_err_t wall_now(void *ctx, ports_wall_time_t *out) {
    posix_clock_t *c = ctx;
    if (out == NULL) {
        return PORTS_WALL_E_ARG;
    }
    if (c == NULL) {
        return PORTS_WALL_E_UNSYNCED;
    }
    int64_t sec;
    int64_t nsec;
    if (!read_clock(c, POSIX_CLOCK_REALTIME, &sec, &nsec)) {
        return PORTS_WALL_E_UNSYNCED;
    }
    /* Whole seconds of the offset (truncated) and a ms part in -999..999, then one floor normalisation. */
    int64_t q = c->wall_offset_ms / MS_PER_SEC;
    int64_t t = nsec / NS_PER_MS + c->wall_offset_ms % MS_PER_SEC; /* -999..1998 */
    if (t < 0) {
        t += MS_PER_SEC;
        q -= 1;
    } else if (t >= MS_PER_SEC) {
        t -= MS_PER_SEC;
        q += 1;
    }
    if (q > INT64_MAX - sec) { /* sec >= 0, so the bound cannot overflow */
        c->faults++;
        return PORTS_WALL_E_UNSYNCED;
    }
    out->sec = sec + q;
    out->ms = (uint16_t)t;
    return PORTS_WALL_OK;
}

static const ports_clock_ops_t k_clock_ops = {mono_now};
static const ports_wall_ops_t k_wall_ops = {wall_now};

bool posix_clock_init(posix_clock_t *c, const posix_clock_sys_t *sys, void *sys_ctx) {
    if (c == NULL || sys == NULL || sys->gettime == NULL) {
        return false;
    }
    c->sys = sys;
    c->sys_ctx = sys_ctx;
    c->last_ms = 1;
    c->faults = 0;
    c->wall_offset_ms = 0;
    return true;
}

bool posix_clock_init_real(posix_clock_t *c) {
    return posix_clock_init(c, &posix_clock_sys_libc, NULL);
}

void posix_clock_set_wall_offset(posix_clock_t *c, int64_t offset_ms) {
    if (c != NULL) {
        c->wall_offset_ms = offset_ms;
    }
}

ports_clock_t posix_clock_port(posix_clock_t *c) {
    ports_clock_t p = {&k_clock_ops, c};
    return p;
}

ports_wall_t posix_wall_port(posix_clock_t *c) {
    ports_wall_t p = {&k_wall_ops, c};
    return p;
}

uint64_t posix_clock_faults(const posix_clock_t *c) {
    return c == NULL ? 0 : c->faults;
}
