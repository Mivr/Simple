/* simhost blocking waits: the nested scheduler used by cond waits and joins. */
#include "lib/sim/simhost/src/internal.h"

typedef struct earliest_t {
    uint64_t at;
    bool any;
} earliest_t;

static void note(earliest_t *e, uint64_t v) {
    e->at = e->any ? sh_min(e->at, v) : v;
    e->any = true;
}

static bool finished(const sh_t *s, const sh_waiter_t *w, uint64_t now) {
    if (w->join_id != SIMHOST_NO_TASK) {
        return s->slots[w->join_id].finished;
    }
    return w->signalled && now >= w->wake_at;
}

/* The next instant at which anything can happen for this wait: a task wake time, the waiter's own wake-up (when
 * signalled) or its deadline (when not). False when there is none. */
static bool next_event(const sh_t *s, const sh_waiter_t *w, uint64_t *at) {
    earliest_t e = { .any = false };
    uint64_t v;
    if (sh_next_wake(s, &v)) {
        note(&e, v);
    }
    if (w->signalled) {
        note(&e, w->wake_at);
    } else if (w->deadline != 0) {
        note(&e, w->deadline);
    }
    *at = e.at;
    return e.any;
}

sh_wait_t sh_wait(sh_t *s, sh_waiter_t *w) {
    uint64_t now, at;
    for (;;) {
        now = sh_now(s);
        if (finished(s, w, now)) {
            return SH_W_DONE;
        }
        if (sh_step_due(s)) {
            continue;
        }
        if (!w->signalled && w->deadline != 0 && now >= w->deadline) {
            return SH_W_TIMEOUT;
        }
        if (!next_event(s, w, &at)) {
            s->deadlocks++;
            return SH_W_DEADLOCK;
        }
        simclock_advance(s->clock, at - now);
    }
}
