/* osal: the ports_osal_t port functions over the osal_sys_t seam. Never calls pthread itself. */
#include <errno.h>
#include <string.h>
#include <sys/mman.h>

#include "lib/io/osal/osal.h"

#define STARTED_AT OSAL_TID_SIZE /* byte of ports_thread_t after the thread id: 1 once started */
#define ALIGN_MASK ((uintptr_t)15u)

_Static_assert(OSAL_TID_SIZE < PORTS_THREAD_SIZE, "thread handle holds the id and a started mark");
_Static_assert(sizeof(osal_sys_t) % sizeof(uintptr_t) == 0, "osal_sys_t is a table of pointers");
_Static_assert(sizeof(void (*)(void)) == sizeof(uintptr_t), "function pointers are address-sized");

typedef struct tid_slot_t {
    _Alignas(16) unsigned char b[OSAL_TID_SIZE];
} tid_slot_t;

typedef struct thread_rec_t {
    void (*fn)(void *);
    void *arg;
} thread_rec_t;

_Static_assert(sizeof(thread_rec_t) <= OSAL_STACK_RESERVE, "the record fits the reserved area");

/* Map G: the default mapping of a nonzero seam result. */
static ports_os_err_t map_g(int e) {
    switch (e) {
    case EAGAIN:
    case ENOMEM:
        return PORTS_OS_E_RESOURCE;
    case EPERM:
    case EACCES:
        return PORTS_OS_E_PERM;
    case ENOSYS:
    case ENOTSUP:
#if EOPNOTSUPP != ENOTSUP /* the same value on Linux: a case label may not repeat */
    case EOPNOTSUPP:
#endif
        return PORTS_OS_E_UNSUPPORTED;
    case ETIMEDOUT:
        return PORTS_OS_E_TIMEOUT;
    case EINVAL:
    case EBUSY:
        return PORTS_OS_E_ARG;
    default:
        return PORTS_OS_E_FAIL;
    }
}

static ports_os_err_t map_status(int e) { return e == 0 ? PORTS_OS_OK : map_g(e); }

/* The seam behind a port ctx: NULL is the real libc table. */
static const osal_sys_t *sys_of(void *ctx, void **sys_ctx) {
    if (ctx == NULL) {
        *sys_ctx = NULL;
        return &osal_sys_libc;
    }
    const osal_t *o = ctx;
    *sys_ctx = o->sys_ctx;
    return o->sys;
}

/* ---- threads ---------------------------------------------------------------------------------------------- */

static void *thread_entry(void *rec) {
    const thread_rec_t *r = rec;
    r->fn(r->arg);
    return NULL;
}

/* attr_init, attr_setstack, thread_create, attr_destroy over an already validated stack [lo, hi). */
static ports_os_err_t create_on(const osal_sys_t *s, void *sc, tid_slot_t *slot, uintptr_t lo, uintptr_t hi) {
    osal_attr_t attr;
    int rc = s->attr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    ports_os_err_t st = PORTS_OS_OK;
    rc = s->attr_setstack(sc, &attr, (void *)lo, (size_t)(hi - lo - OSAL_STACK_RESERVE));
    if (rc != 0) {
        st = PORTS_OS_E_STACK;
    } else {
        rc = s->thread_create(sc, slot, &attr, thread_entry, (void *)(hi - OSAL_STACK_RESERVE));
        if (rc != 0) {
            st = rc == EINVAL ? PORTS_OS_E_STACK : map_g(rc);
        }
    }
    (void)s->attr_destroy(sc, &attr);
    return st;
}

static ports_os_err_t op_thread_start(void *ctx, ports_thread_t *t, void *stack, size_t stack_size,
                                      ports_thread_fn_t fn, void *arg) {
    if (t == NULL || fn == NULL) {
        return PORTS_OS_E_ARG;
    }
    if (stack == NULL) {
        return PORTS_OS_E_STACK;
    }
    uintptr_t lo = ((uintptr_t)stack + ALIGN_MASK) & ~ALIGN_MASK;
    uintptr_t hi = ((uintptr_t)stack + stack_size) & ~ALIGN_MASK;
    if (hi < lo + OSAL_STACK_MIN + OSAL_STACK_RESERVE) {
        return PORTS_OS_E_STACK;
    }
    thread_rec_t rec = {fn, arg};
    memcpy((void *)(hi - OSAL_STACK_RESERVE), &rec, sizeof rec);
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    tid_slot_t slot;
    ports_os_err_t st = create_on(s, sc, &slot, lo, hi);
    if (st != PORTS_OS_OK) {
        return st;
    }
    memcpy(t->opaque_, slot.b, OSAL_TID_SIZE);
    t->opaque_[STARTED_AT] = 1;
    return PORTS_OS_OK;
}

static ports_os_err_t op_thread_join(void *ctx, ports_thread_t *t) {
    if (t == NULL || t->opaque_[STARTED_AT] == 0) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    tid_slot_t slot;
    memcpy(slot.b, t->opaque_, OSAL_TID_SIZE);
    int rc = s->thread_join(sc, &slot);
    if (rc == ESRCH || rc == EDEADLK) {
        return PORTS_OS_E_ARG;
    }
    if (rc != 0) {
        return map_g(rc);
    }
    memset(t->opaque_, 0, sizeof t->opaque_);
    return PORTS_OS_OK;
}

/* ---- mutexes ---------------------------------------------------------------------------------------------- */

/* mutexattr_init, setprotocol (failure ignored), mutex_init with the attr, mutexattr_destroy. */
static ports_os_err_t mutex_init_pi(const osal_sys_t *s, void *sc, ports_mutex_t *m, bool *got_pi) {
    osal_attr_t attr;
    int rc = s->mutexattr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    *got_pi = s->mutexattr_setprotocol_inherit(sc, &attr) == 0;
    rc = s->mutex_init(sc, m, &attr);
    (void)s->mutexattr_destroy(sc, &attr);
    return map_status(rc);
}

static ports_os_err_t op_mutex_init(void *ctx, ports_mutex_t *m, bool want_prio_inherit, bool *inherited) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    ports_mutex_t saved = *m;
    bool got_pi = false;
    ports_os_err_t st;
    if (want_prio_inherit) {
        st = mutex_init_pi(s, sc, m, &got_pi);
    } else {
        st = map_status(s->mutex_init(sc, m, NULL));
    }
    if (st != PORTS_OS_OK) {
        *m = saved;
        return st;
    }
    if (inherited != NULL) {
        *inherited = got_pi;
    }
    return PORTS_OS_OK;
}

static ports_os_err_t op_mutex_lock(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->mutex_lock(sc, m));
}

static ports_os_err_t op_mutex_unlock(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc = s->mutex_unlock(sc, m);
    return rc == EPERM ? PORTS_OS_E_ARG : map_status(rc);
}

static ports_os_err_t op_mutex_destroy(void *ctx, ports_mutex_t *m) {
    if (m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->mutex_destroy(sc, m));
}

/* ---- conditions ------------------------------------------------------------------------------------------- */

static ports_os_err_t op_cond_init(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    osal_attr_t attr;
    int rc = s->condattr_init(sc, &attr);
    if (rc != 0) {
        return map_g(rc);
    }
    ports_cond_t saved = *c;
    rc = s->condattr_setclock_monotonic(sc, &attr);
    if (rc == 0) {
        rc = s->cond_init(sc, c, &attr);
    }
    (void)s->condattr_destroy(sc, &attr);
    if (rc != 0) {
        *c = saved;
    }
    return map_status(rc);
}

static ports_os_err_t op_cond_wait_until(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline_ms) {
    if (c == NULL || m == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc;
    if (deadline_ms == PORTS_NO_DEADLINE) {
        rc = s->cond_wait(sc, c, m);
    } else {
        rc = s->cond_timedwait(sc, c, m, (int64_t)(deadline_ms / 1000u), (int64_t)(deadline_ms % 1000u) * 1000000);
    }
    return rc == EINTR ? PORTS_OS_OK : map_status(rc);
}

static ports_os_err_t op_cond_signal(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_signal(sc, c));
}

static ports_os_err_t op_cond_broadcast(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_broadcast(sc, c));
}

static ports_os_err_t op_cond_destroy(void *ctx, ports_cond_t *c) {
    if (c == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    return map_status(s->cond_destroy(sc, c));
}

/* ---- priority --------------------------------------------------------------------------------------------- */

static ports_os_err_t apply_fifo(const osal_sys_t *s, void *sc, int32_t value) {
    if (value < 1 || value > 99) {
        return PORTS_OS_E_ARG;
    }
    int cur;
    int rc = s->rt_prio_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    if (cur > value) {
        return PORTS_OS_E_PERM;
    }
    return map_status(s->rt_prio_set_fifo(sc, (int)value));
}

static ports_os_err_t apply_nice(const osal_sys_t *s, void *sc, int32_t value) {
    if (value < -20 || value > 19) {
        return PORTS_OS_E_ARG;
    }
    osal_nice cur;
    int rc = s->nice_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    if (value > cur.value) {
        return PORTS_OS_E_PERM;
    }
    if (value == cur.value) {
        return PORTS_OS_OK;
    }
    return map_status(s->nice_set(sc, (int)value));
}

static ports_os_err_t op_thread_prio_apply(void *ctx, const ports_os_prio_ask_t *ask) {
    if (ask == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    switch (ask->kind) {
    case PORTS_OS_PRIO_FIFO:
        return apply_fifo(s, sc, ask->value);
    case PORTS_OS_PRIO_NICE:
        return apply_nice(s, sc, ask->value);
    case PORTS_OS_PRIO_QOS_UI:
        return PORTS_OS_E_UNSUPPORTED;
    default:
        return PORTS_OS_E_ARG;
    }
}

static ports_os_err_t op_thread_nice(void *ctx, int32_t *nice) {
    if (nice == NULL) {
        return PORTS_OS_E_ARG;
    }
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    osal_nice cur;
    int rc = s->nice_get(sc, &cur);
    if (rc != 0) {
        return map_g(rc);
    }
    *nice = cur.value;
    return PORTS_OS_OK;
}

/* ---- memory lock ------------------------------------------------------------------------------------------ */

static ports_os_err_t map_mlock(int e) {
    switch (e) {
    case ENOSYS:
    case ENOTSUP:
#if EOPNOTSUPP != ENOTSUP
    case EOPNOTSUPP:
#endif
        return PORTS_OS_E_UNSUPPORTED;
    case EPERM:
    case EACCES:
    case ENOMEM:
    case EAGAIN:
        return PORTS_OS_E_PERM;
    default:
        return PORTS_OS_E_FAIL;
    }
}

static ports_os_err_t op_mem_lock(void *ctx) {
    void *sc;
    const osal_sys_t *s = sys_of(ctx, &sc);
    int rc = s->mlockall(sc, MCL_CURRENT | MCL_FUTURE);
    if (rc != 0) {
        return map_mlock(rc);
    }
    s->stack_prefault(sc, OSAL_PREFAULT_BYTES);
    return PORTS_OS_OK;
}

/* ---- the tables ------------------------------------------------------------------------------------------- */

static const ports_osal_ops_t k_ops = {
    op_thread_start, op_thread_join,  op_thread_prio_apply, op_thread_nice, op_mutex_init,
    op_mutex_lock,   op_mutex_unlock, op_mutex_destroy,     op_cond_init,   op_cond_wait_until,
    op_cond_signal,  op_cond_broadcast, op_cond_destroy,    op_mem_lock,
};

static const ports_osal_t k_real = {&k_ops, NULL};

const ports_osal_t *osal_port(void) { return &k_real; }

/* True iff no pointer-sized word of the table is all zero bytes (a NULL entry). */
static bool table_complete(const osal_sys_t *sys) {
    const unsigned char *p = (const unsigned char *)sys;
    for (size_t i = 0; i < sizeof *sys; i += sizeof(uintptr_t)) {
        uintptr_t w;
        memcpy(&w, p + i, sizeof w);
        if (w == 0) {
            return false;
        }
    }
    return true;
}

ports_osal_t osal_port_over(osal_t *o, const osal_sys_t *sys, void *sys_ctx) {
    ports_osal_t none = {NULL, NULL};
    if (o == NULL || sys == NULL || !table_complete(sys)) {
        return none;
    }
    o->sys = sys;
    o->sys_ctx = sys_ctx;
    ports_osal_t p = {&k_ops, o};
    return p;
}
