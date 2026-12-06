/* simhost cooperative mutexes and conditions. */
#include "lib/sim/simhost/src/internal.h"

typedef struct mx_t {
    const void *mark;
    uint16_t owner;
    bool locked;
} mx_t;

typedef struct cv_t {
    const void *mark;
    sh_waiter_t *head; /* parked waiters, oldest first; the nodes live on the waiting calls' stacks */
} cv_t;

_Static_assert(sizeof(mx_t) <= sizeof(ports_mutex_t) && _Alignof(mx_t) <= _Alignof(ports_mutex_t), "mutex overlay");
_Static_assert(sizeof(cv_t) <= sizeof(ports_cond_t) && _Alignof(cv_t) <= _Alignof(ports_cond_t), "cond overlay");

static mx_t *mx_of(ports_mutex_t *m) {
    mx_t *x = (mx_t *)m;
    return m != NULL && x->mark == sh_tag(SH_MUTEX) ? x : NULL;
}

static cv_t *cv_of(ports_cond_t *c) {
    cv_t *x = (cv_t *)c;
    return c != NULL && x->mark == sh_tag(SH_COND) ? x : NULL;
}

ports_os_err_t sh_mutex_init(void *ctx, ports_mutex_t *m, bool pi, bool *inherited) {
    mx_t *x = (mx_t *)m;
    (void)ctx;
    (void)pi;
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    x->mark = sh_tag(SH_MUTEX);
    x->owner = SIMHOST_NO_TASK;
    x->locked = false;
    if (inherited != NULL) {
        *inherited = false;
    }
    return PORTS_OS_OK;
}

ports_os_err_t sh_mutex_lock(void *ctx, ports_mutex_t *m) {
    const sh_t *s = ctx;
    mx_t *x = mx_of(m);
    if (x == NULL || x->locked) {
        return PORTS_OS_E_ARG;
    }
    x->locked = true;
    x->owner = s->current;
    return PORTS_OS_OK;
}

ports_os_err_t sh_mutex_unlock(void *ctx, ports_mutex_t *m) {
    const sh_t *s = ctx;
    mx_t *x = mx_of(m);
    if (x == NULL || !x->locked || x->owner != s->current) {
        return PORTS_OS_E_ARG;
    }
    x->locked = false;
    return PORTS_OS_OK;
}

ports_os_err_t sh_mutex_destroy(void *ctx, ports_mutex_t *m) {
    mx_t *x = mx_of(m);
    (void)ctx;
    if (x == NULL || x->locked) {
        return PORTS_OS_E_ARG;
    }
    x->mark = NULL;
    return PORTS_OS_OK;
}

ports_os_err_t sh_cond_init(void *ctx, ports_cond_t *c) {
    cv_t *x = (cv_t *)c;
    (void)ctx;
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    x->mark = sh_tag(SH_COND);
    x->head = NULL;
    return PORTS_OS_OK;
}

ports_os_err_t sh_cond_destroy(void *ctx, ports_cond_t *c) {
    cv_t *x = cv_of(c);
    (void)ctx;
    if (x == NULL || x->head != NULL) {
        return PORTS_OS_E_ARG;
    }
    x->mark = NULL;
    return PORTS_OS_OK;
}

static void unpark(cv_t *cv, sh_waiter_t *w) {
    sh_waiter_t **pp = &cv->head;
    while (*pp != w) {
        pp = &(*pp)->next;
    }
    *pp = w->next;
}

static ports_os_err_t result_of(sh_wait_t r) {
    switch (r) {
    case SH_W_DONE: return PORTS_OS_OK;
    case SH_W_TIMEOUT: return PORTS_OS_E_TIMEOUT;
    default: return PORTS_OS_E_FAIL;
    }
}

ports_os_err_t sh_cond_wait(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline) {
    sh_t *s = ctx;
    mx_t *x = mx_of(m);
    cv_t *cv = cv_of(c);
    sh_waiter_t w = { .deadline = deadline, .join_id = SIMHOST_NO_TASK };
    sh_wait_t r;
    if (x == NULL || cv == NULL || !x->locked || x->owner != s->current) {
        return PORTS_OS_E_ARG;
    }
    if (deadline != 0 && sh_now(s) >= deadline) {
        return PORTS_OS_E_TIMEOUT;
    }
    x->locked = false;
    w.next = cv->head; /* parked waiters are kept newest first */
    cv->head = &w;
    r = sh_wait(s, &w);
    unpark(cv, &w);
    if (x->locked) {
        return PORTS_OS_E_FAIL;
    }
    x->locked = true;
    x->owner = s->current;
    return result_of(r);
}

/* The unsignalled waiter that started waiting first (the last one in the newest-first list), or NULL. */
static sh_waiter_t *oldest(const cv_t *cv) {
    sh_waiter_t *found = NULL;
    sh_waiter_t *w;
    for (w = cv->head; w != NULL; w = w->next) {
        if (!w->signalled) {
            found = w;
        }
    }
    return found;
}

/* Marks the oldest unsignalled waiter (every one, oldest first, when `all`) as woken, each after its own seeded
 * latency. */
static void wake_waiters(sh_t *s, cv_t *cv, bool all) {
    sh_waiter_t *w = oldest(cv);
    uint64_t now = sh_now(s);
    while (w != NULL) {
        w->signalled = true;
        w->wake_at = now + s->lat_lo + simrng_below(&s->rng, (uint64_t)s->lat_hi - s->lat_lo + 1u);
        w = all ? oldest(cv) : NULL;
    }
}

ports_os_err_t sh_cond_signal(void *ctx, ports_cond_t *c) {
    cv_t *cv = cv_of(c);
    if (cv == NULL) {
        return PORTS_OS_E_ARG;
    }
    wake_waiters(ctx, cv, false);
    return PORTS_OS_OK;
}

ports_os_err_t sh_cond_broadcast(void *ctx, ports_cond_t *c) {
    cv_t *cv = cv_of(c);
    if (cv == NULL) {
        return PORTS_OS_E_ARG;
    }
    wake_waiters(ctx, cv, true);
    return PORTS_OS_OK;
}
