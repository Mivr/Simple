/* osal: the port table over a scripted fake pthread seam. Public header only. Every claim is one the header makes. */
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/osal/osal.h"

enum {
    OP_ATTR_INIT, OP_ATTR_DESTROY, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_THREAD_JOIN,
    OP_MATTR_INIT, OP_MATTR_DESTROY, OP_MATTR_PI, OP_MUTEX_INIT, OP_MUTEX_LOCK, OP_MUTEX_UNLOCK, OP_MUTEX_DESTROY,
    OP_CATTR_INIT, OP_CATTR_DESTROY, OP_CATTR_CLOCK, OP_COND_INIT, OP_COND_WAIT, OP_COND_TIMEDWAIT, OP_COND_SIGNAL,
    OP_COND_BROADCAST, OP_COND_DESTROY, OP_RT_GET, OP_RT_SET, OP_NICE_GET, OP_NICE_SET, OP_MLOCKALL, OP_PREFAULT,
    OP_COUNT
};

typedef struct call_t {
    int op;
    uintptr_t p0, p1;
    int64_t a, b;
} call_t;

typedef struct fake_t {
    call_t log[16];
    size_t n;
    int err[OP_COUNT]; /* positive errno returned by that op, 0 = success */
    int run_entry;     /* thread_create calls entry(arg) inline */
    void *(*entry)(void *);
    void *entry_arg;
    void *entry_ret;
    unsigned char join_seen[OSAL_TID_SIZE];
    uint64_t next_tid;
    int rt_cur, nice_cur;
    int rt_set, nice_set;
    int mlock_flags;
    size_t prefault_bytes;
} fake_t;

static fake_t F;
static osal_t O;
static ports_osal_t P;

static int rec(int op, const void *p0, const void *p1, int64_t a, int64_t b) {
    if (F.n < sizeof F.log / sizeof F.log[0]) {
        call_t c = {op, (uintptr_t)p0, (uintptr_t)p1, a, b};
        F.log[F.n] = c;
    }
    F.n++;
    return F.err[op];
}

static int f_attr_init(void *x, void *at) { (void)x; return rec(OP_ATTR_INIT, at, NULL, 0, 0); }
static int f_attr_destroy(void *x, void *at) { (void)x; return rec(OP_ATTR_DESTROY, at, NULL, 0, 0); }
static int f_setstack(void *x, void *at, void *addr, size_t sz) {
    (void)x;
    return rec(OP_ATTR_SETSTACK, at, addr, (int64_t)sz, 0);
}
static int f_create(void *x, void *slot, const void *at, void *(*entry)(void *), void *arg) {
    (void)x;
    int rc = rec(OP_THREAD_CREATE, slot, at, (int64_t)(uintptr_t)arg, 0);
    F.entry = entry;
    F.entry_arg = arg;
    if (rc != 0) {
        memset(slot, 0xEE, OSAL_TID_SIZE);
        return rc;
    }
    F.next_tid++;
    memset(slot, 0, OSAL_TID_SIZE);
    for (unsigned i = 0; i < 8; i++) {
        ((unsigned char *)slot)[i] = (unsigned char)(F.next_tid >> (8u * i));
        ((unsigned char *)slot)[8 + i] = (unsigned char)(0xA0u + F.next_tid + i);
    }
    if (F.run_entry) {
        F.entry_ret = entry(arg);
    }
    return 0;
}
static int f_join(void *x, void *slot) {
    (void)x;
    memcpy(F.join_seen, slot, OSAL_TID_SIZE);
    return rec(OP_THREAD_JOIN, slot, NULL, 0, 0);
}
static int f_mattr_init(void *x, void *at) { (void)x; return rec(OP_MATTR_INIT, at, NULL, 0, 0); }
static int f_mattr_destroy(void *x, void *at) { (void)x; return rec(OP_MATTR_DESTROY, at, NULL, 0, 0); }
static int f_mattr_pi(void *x, void *at) { (void)x; return rec(OP_MATTR_PI, at, NULL, 0, 0); }
static int f_mutex_init(void *x, void *m, const void *at) {
    (void)x;
    memset(m, 0xEE, PORTS_MUTEX_SIZE);
    return rec(OP_MUTEX_INIT, m, at, 0, 0);
}
static int f_mutex_lock(void *x, void *m) { (void)x; return rec(OP_MUTEX_LOCK, m, NULL, 0, 0); }
static int f_mutex_unlock(void *x, void *m) { (void)x; return rec(OP_MUTEX_UNLOCK, m, NULL, 0, 0); }
static int f_mutex_destroy(void *x, void *m) { (void)x; return rec(OP_MUTEX_DESTROY, m, NULL, 0, 0); }
static int f_cattr_init(void *x, void *at) { (void)x; return rec(OP_CATTR_INIT, at, NULL, 0, 0); }
static int f_cattr_destroy(void *x, void *at) { (void)x; return rec(OP_CATTR_DESTROY, at, NULL, 0, 0); }
static int f_cattr_clock(void *x, void *at) { (void)x; return rec(OP_CATTR_CLOCK, at, NULL, 0, 0); }
static int f_cond_init(void *x, void *c, const void *at) {
    (void)x;
    memset(c, 0xEE, PORTS_COND_SIZE);
    return rec(OP_COND_INIT, c, at, 0, 0);
}
static int f_cond_wait(void *x, void *c, void *m) { (void)x; return rec(OP_COND_WAIT, c, m, 0, 0); }
static int f_cond_timed(void *x, void *c, void *m, int64_t s, int64_t n) {
    (void)x;
    return rec(OP_COND_TIMEDWAIT, c, m, s, n);
}
static int f_cond_signal(void *x, void *c) { (void)x; return rec(OP_COND_SIGNAL, c, NULL, 0, 0); }
static int f_cond_bcast(void *x, void *c) { (void)x; return rec(OP_COND_BROADCAST, c, NULL, 0, 0); }
static int f_cond_destroy(void *x, void *c) { (void)x; return rec(OP_COND_DESTROY, c, NULL, 0, 0); }
static int f_rt_get(void *x, int *p) {
    (void)x;
    int rc = rec(OP_RT_GET, NULL, NULL, 0, 0);
    *p = rc != 0 ? 0x7f : F.rt_cur; /* garbage on error: the adapter must not forward it */
    return rc;
}
static int f_rt_set(void *x, int p) {
    (void)x;
    F.rt_set = p;
    return rec(OP_RT_SET, NULL, NULL, p, 0);
}
static int f_nice_get(void *x, osal_nice *p) {
    (void)x;
    int rc = rec(OP_NICE_GET, NULL, NULL, 0, 0);
    p->value = rc != 0 ? 0x7f : F.nice_cur;
    return rc;
}
static int f_nice_set(void *x, int p) {
    (void)x;
    F.nice_set = p;
    return rec(OP_NICE_SET, NULL, NULL, p, 0);
}
static int f_mlockall(void *x, int flags) {
    (void)x;
    F.mlock_flags = flags;
    return rec(OP_MLOCKALL, NULL, NULL, flags, 0);
}
static void f_prefault(void *x, size_t bytes) {
    (void)x;
    F.prefault_bytes = bytes;
    (void)rec(OP_PREFAULT, NULL, NULL, (int64_t)bytes, 0);
}

static const osal_sys_t k_sys = {
    f_attr_init, f_attr_destroy, f_setstack, f_create, f_join,
    f_mattr_init, f_mattr_destroy, f_mattr_pi, f_mutex_init, f_mutex_lock, f_mutex_unlock, f_mutex_destroy,
    f_cattr_init, f_cattr_destroy, f_cattr_clock, f_cond_init, f_cond_wait, f_cond_timed, f_cond_signal,
    f_cond_bcast, f_cond_destroy, f_rt_get, f_rt_set, f_nice_get, f_nice_set, f_mlockall, f_prefault,
};

#define N(a) (sizeof(a) / sizeof((a)[0]))

static void setup(ctest_t *t) {
    memset(&F, 0, sizeof F);
    memset(&O, 0, sizeof O);
    P = osal_port_over(&O, &k_sys, &F);
    CHECK(t, P.ops != NULL);
}

static void clear_log(void) { F.n = 0; }

static bool seq_is(const int *ops, size_t n) {
    if (F.n != n || n > sizeof F.log / sizeof F.log[0]) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (F.log[i].op != ops[i]) {
            return false;
        }
    }
    return true;
}

#define SEQ(t, ...)                                                                                                \
    do {                                                                                                           \
        const int e_[] = {__VA_ARGS__};                                                                            \
        CHECK_EQ_U64(t, F.n, N(e_));                                                                               \
        CHECK(t, seq_is(e_, N(e_)));                                                                               \
    } while (0)

typedef struct emap_t {
    int e;
    ports_os_err_t r;
} emap_t;

/* Map G of the header. */
static const emap_t G[] = {
    {EAGAIN, PORTS_OS_E_RESOURCE}, {ENOMEM, PORTS_OS_E_RESOURCE}, {EPERM, PORTS_OS_E_PERM},
    {EACCES, PORTS_OS_E_PERM},     {ENOSYS, PORTS_OS_E_UNSUPPORTED}, {ENOTSUP, PORTS_OS_E_UNSUPPORTED},
    {EINVAL, PORTS_OS_E_ARG},      {EBUSY, PORTS_OS_E_ARG},       {EIO, PORTS_OS_E_FAIL},
    {EINTR, PORTS_OS_E_FAIL},      {EDEADLK, PORTS_OS_E_FAIL},
};

#define CALL(fn, ...) P.ops->fn(P.ctx, __VA_ARGS__)

static void noop_fn(void *arg) { (void)arg; }

static int g_fn_calls;
static void *g_fn_arg;
static void count_fn(void *arg) {
    g_fn_calls++;
    g_fn_arg = arg;
}

_Alignas(64) static unsigned char g_stk[40000];

static void fill_thread(ports_thread_t *th) { memset(th, 0x5A, sizeof *th); }
static bool thread_untouched(const ports_thread_t *th) {
    for (size_t i = 0; i < sizeof *th; i++) {
        if (th->opaque_[i] != 0x5A) {
            return false;
        }
    }
    return true;
}
static bool bytes_are(const void *p, size_t n, unsigned char v) {
    const unsigned char *b = p;
    for (size_t i = 0; i < n; i++) {
        if (b[i] != v) {
            return false;
        }
    }
    return true;
}

/* ---- the tables -------------------------------------------------------------------------------------------- */

static void t_port_over_validates_and_shares_ops(ctest_t *t) {
    osal_t o;
    ports_osal_t p;
    osal_sys_t bad;
    memset(&F, 0, sizeof F);
    memset(&o, 0x5A, sizeof o);
    p = osal_port_over(NULL, &k_sys, &F);
    CHECK(t, p.ops == NULL);
    CHECK(t, p.ctx == NULL);
    p = osal_port_over(&o, NULL, &F);
    CHECK(t, p.ops == NULL);
    CHECK(t, p.ctx == NULL);
    CHECK(t, bytes_are(&o, sizeof o, 0x5A));
    bad = k_sys;
    bad.attr_init = NULL;
    p = osal_port_over(&o, &bad, &F);
    CHECK(t, p.ops == NULL);
    bad = k_sys;
    bad.stack_prefault = NULL;
    p = osal_port_over(&o, &bad, &F);
    CHECK(t, p.ops == NULL);
    bad = k_sys;
    bad.cond_timedwait = NULL;
    p = osal_port_over(&o, &bad, &F);
    CHECK(t, p.ops == NULL);
    CHECK(t, bytes_are(&o, sizeof o, 0x5A));
    p = osal_port_over(&o, &k_sys, &F);
    CHECK(t, p.ops != NULL);
    CHECK(t, p.ctx == (void *)&o);
    CHECK(t, p.ops == osal_port()->ops);
    CHECK_EQ_U64(t, F.n, 0);
    CHECK(t, p.ops->thread_start && p.ops->thread_join && p.ops->thread_prio_apply && p.ops->thread_nice);
    CHECK(t, p.ops->mutex_init && p.ops->mutex_lock && p.ops->mutex_unlock && p.ops->mutex_destroy);
    CHECK(t, p.ops->cond_init && p.ops->cond_wait_until && p.ops->cond_signal && p.ops->cond_broadcast);
    CHECK(t, p.ops->cond_destroy && p.ops->mem_lock);
}

static void t_port_over_accepts_a_complete_table_followed_by_a_zero_word(ctest_t *t) {
    static struct {
        osal_sys_t t;
        uintptr_t zero; /* the word right after the table is NULL: it is not an entry */
    } s;
    static osal_t o;
    s.t = k_sys;
    s.zero = 0;
    memset(&F, 0, sizeof F);
    ports_osal_t p = osal_port_over(&o, &s.t, &F);
    CHECK(t, p.ops != NULL);
    CHECK(t, p.ctx == (void *)&o);
    CHECK(t, p.ops == osal_port()->ops);
    CHECK_EQ_I64(t, p.ops != NULL ? p.ops->mutex_lock(p.ctx, &(ports_mutex_t){{0}}) : PORTS_OS_E_FAIL, PORTS_OS_OK);
    CHECK_EQ_U64(t, F.n, 1);
}

static void t_real_table_is_complete_and_stable(ctest_t *t) {
    const ports_osal_t *r = osal_port();
    CHECK(t, r != NULL);
    if (r == NULL) {
        return;
    }
    CHECK(t, r == osal_port());
    CHECK(t, r->ctx == NULL);
    CHECK(t, r->ops != NULL);
    if (r->ops == NULL) {
        return;
    }
    CHECK(t, r->ops->thread_start && r->ops->thread_join && r->ops->thread_prio_apply && r->ops->thread_nice);
    CHECK(t, r->ops->mutex_init && r->ops->mutex_lock && r->ops->mutex_unlock && r->ops->mutex_destroy);
    CHECK(t, r->ops->cond_init && r->ops->cond_wait_until && r->ops->cond_signal && r->ops->cond_broadcast);
    CHECK(t, r->ops->cond_destroy && r->ops->mem_lock);
    const osal_sys_t *s = &osal_sys_libc;
    CHECK(t, s->attr_init && s->attr_destroy && s->attr_setstack && s->thread_create && s->thread_join);
    CHECK(t, s->mutexattr_init && s->mutexattr_destroy && s->mutexattr_setprotocol_inherit && s->mutex_init);
    CHECK(t, s->mutex_lock && s->mutex_unlock && s->mutex_destroy);
    CHECK(t, s->condattr_init && s->condattr_destroy && s->condattr_setclock_monotonic && s->cond_init);
    CHECK(t, s->cond_wait && s->cond_timedwait && s->cond_signal && s->cond_broadcast && s->cond_destroy);
    CHECK(t, s->rt_prio_get && s->rt_prio_set_fifo && s->nice_get && s->nice_set && s->mlockall);
    CHECK(t, s->stack_prefault);
    CHECK(t, osal_port_over(&O, &osal_sys_libc, NULL).ops == r->ops);
    osal_nice nice = {99}; /* the real seam reads the calling thread's nice value */
    CHECK_EQ_I64(t, s->nice_get(NULL, &nice), 0);
    CHECK(t, nice.value >= -20 && nice.value <= 19);
}

/* ---- threads ----------------------------------------------------------------------------------------------- */

static void t_thread_start_seam_calls_and_stack_geometry(ctest_t *t) {
    ports_thread_t th;
    setup(t);
    fill_thread(&th);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
    SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
    CHECK(t, F.log[0].p0 != 0);
    CHECK(t, F.log[1].p0 == F.log[0].p0 && F.log[2].p1 == F.log[0].p0 && F.log[3].p0 == F.log[0].p0);
    CHECK(t, F.log[1].p1 == (uintptr_t)g_stk);
    CHECK_EQ_I64(t, F.log[1].a, 20000 - (int64_t)OSAL_STACK_RESERVE);
    CHECK(t, F.entry_arg == (void *)(g_stk + 20000 - OSAL_STACK_RESERVE));
    CHECK(t, F.log[2].a == (int64_t)(uintptr_t)F.entry_arg);
    CHECK(t, F.entry != NULL);
    CHECK(t, !thread_untouched(&th)); /* a started handle was written */
    CHECK_EQ_I64(t, g_fn_calls, 0);

    /* start 3 bytes in, 20001 bytes long: lo = start rounded up to 16, hi = end rounded down to 16 */
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 3, 20001, noop_fn, NULL), PORTS_OS_OK);
    SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
    CHECK(t, F.log[1].p1 == (uintptr_t)(g_stk + 16));
    CHECK_EQ_I64(t, F.log[1].a, 20000 - 16 - (int64_t)OSAL_STACK_RESERVE);
    CHECK(t, F.entry_arg == (void *)(g_stk + 20000 - OSAL_STACK_RESERVE));

    /* already aligned start, end 15 bytes past a multiple of 16 */
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 32, 20015, noop_fn, NULL), PORTS_OS_OK);
    CHECK(t, F.log[1].p1 == (uintptr_t)(g_stk + 32));
    CHECK_EQ_I64(t, F.log[1].a, 20000 - (int64_t)OSAL_STACK_RESERVE); /* 32 + 20015 = 20047 -> 20032 */
    CHECK(t, F.entry_arg == (void *)(g_stk + 20032 - OSAL_STACK_RESERVE));
}

static void t_thread_start_entry_runs_fn_with_arg_once(ctest_t *t) {
    ports_thread_t th;
    int token = 0;
    setup(t);
    F.run_entry = 1;
    g_fn_calls = 0;
    g_fn_arg = NULL;
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, count_fn, &token), PORTS_OS_OK);
    CHECK_EQ_I64(t, g_fn_calls, 1);
    CHECK(t, g_fn_arg == (void *)&token);
    CHECK(t, F.entry_ret == NULL);
    /* a NULL arg is passed through */
    setup(t);
    F.run_entry = 1;
    g_fn_calls = 0;
    g_fn_arg = &token;
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, count_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, g_fn_calls, 1);
    CHECK(t, g_fn_arg == NULL);
}

static void t_thread_start_checks_arguments_and_stack_size(ctest_t *t) {
    ports_thread_t th;
    const size_t min = OSAL_STACK_MIN + OSAL_STACK_RESERVE;
    setup(t);
    fill_thread(&th);
    CHECK_EQ_I64(t, CALL(thread_start, NULL, g_stk, 20000, noop_fn, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, NULL, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(thread_start, &th, NULL, 20000, NULL, NULL), PORTS_OS_E_ARG); /* E_ARG before E_STACK */
    CHECK_EQ_I64(t, CALL(thread_start, &th, NULL, 20000, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 0, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 5, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 1, 5, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, min - 1, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, OSAL_STACK_MIN, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 1, min + 14, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_U64(t, F.n, 0);
    CHECK(t, thread_untouched(&th));
    /* the boundary: exactly MIN + RESERVE usable bytes is accepted, MIN being the stack the seam gets */
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, min, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, F.log[1].a, OSAL_STACK_MIN);
    /* misaligned by one: 16 - 1 = 15 bytes are lost at the front, none at the back */
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 1, min + 15, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, F.log[1].a, OSAL_STACK_MIN);
    CHECK(t, F.log[1].p1 == (uintptr_t)(g_stk + 16));
    /* a 16-byte-aligned start whose end is 15 bytes short of the next multiple of 16 loses them at the back */
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, min + 15, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, F.log[1].a, OSAL_STACK_MIN);
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk + 2, min + 13, noop_fn, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_U64(t, F.n, 0);
}

static void t_thread_start_error_at_each_seam_call(ctest_t *t) {
    ports_thread_t th;
    for (size_t i = 0; i < N(G); i++) {
        /* attr_init: mapped by G, nothing else is called (no destroy) */
        setup(t);
        fill_thread(&th);
        F.err[OP_ATTR_INIT] = G[i].e;
        CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), G[i].r);
        SEQ(t, OP_ATTR_INIT);
        CHECK(t, thread_untouched(&th));
        /* attr_setstack: any error is E_STACK, then attr_destroy */
        setup(t);
        fill_thread(&th);
        F.err[OP_ATTR_SETSTACK] = G[i].e;
        CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_E_STACK);
        SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_ATTR_DESTROY);
        CHECK(t, thread_untouched(&th));
        /* thread_create: EINVAL is E_STACK, the rest G; then attr_destroy; *t untouched although the seam wrote */
        setup(t);
        fill_thread(&th);
        F.err[OP_THREAD_CREATE] = G[i].e;
        CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL),
                     G[i].e == EINVAL ? PORTS_OS_E_STACK : G[i].r);
        SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
        CHECK(t, thread_untouched(&th));
    }
    /* attr_destroy errors are ignored */
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        fill_thread(&th);
        F.err[OP_ATTR_DESTROY] = G[i].e;
        CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
        SEQ(t, OP_ATTR_INIT, OP_ATTR_SETSTACK, OP_THREAD_CREATE, OP_ATTR_DESTROY);
        CHECK(t, !thread_untouched(&th));
        CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_OK);
    }
    setup(t);
    F.err[OP_ATTR_SETSTACK] = EINVAL;
    F.err[OP_ATTR_DESTROY] = EIO;
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_E_STACK);
    setup(t);
    F.err[OP_THREAD_CREATE] = EAGAIN;
    F.err[OP_ATTR_DESTROY] = EIO;
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_E_RESOURCE);
}

static void t_thread_join_makes_one_seam_call_with_the_created_id(ctest_t *t) {
    ports_thread_t a, b;
    unsigned char id_a[OSAL_TID_SIZE], id_b[OSAL_TID_SIZE];
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &a, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, CALL(thread_start, &b, g_stk + 20000, 20000, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_U64(t, F.next_tid, 2);
    for (unsigned i = 0; i < 8; i++) { /* what the fake stored for ids 1 and 2 */
        id_a[i] = (unsigned char)((uint64_t)1 >> (8u * i));
        id_a[8 + i] = (unsigned char)(0xA0u + 1u + i);
        id_b[i] = (unsigned char)((uint64_t)2 >> (8u * i));
        id_b[8 + i] = (unsigned char)(0xA0u + 2u + i);
    }
    clear_log();
    CHECK_EQ_I64(t, CALL(thread_join, &b), PORTS_OS_OK);
    SEQ(t, OP_THREAD_JOIN);
    CHECK_EQ_MEM(t, F.join_seen, OSAL_TID_SIZE, id_b, OSAL_TID_SIZE);
    clear_log();
    CHECK_EQ_I64(t, CALL(thread_join, &a), PORTS_OS_OK);
    SEQ(t, OP_THREAD_JOIN);
    CHECK_EQ_MEM(t, F.join_seen, OSAL_TID_SIZE, id_a, OSAL_TID_SIZE);
}

static void t_thread_join_twice_unstarted_and_null_are_arg(ctest_t *t) {
    ports_thread_t th, zero;
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_OK);
    clear_log();
    CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
    memset(&zero, 0, sizeof zero);
    CHECK_EQ_I64(t, CALL(thread_join, &zero), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(thread_join, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
    /* a handle can be started again after its join */
    CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
    CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_E_ARG);
}

static void t_thread_join_error_mapping_and_handle_stays_started(ctest_t *t) {
    ports_thread_t th;
    static const emap_t extra[] = {{ESRCH, PORTS_OS_E_ARG}, {EDEADLK, PORTS_OS_E_ARG}};
    for (size_t i = 0; i < N(G) + N(extra); i++) {
        emap_t m = i < N(G) ? G[i] : extra[i - N(G)];
        if (i < N(G) && G[i].e == EDEADLK) {
            m = extra[1];
        }
        setup(t);
        CHECK_EQ_I64(t, CALL(thread_start, &th, g_stk, 20000, noop_fn, NULL), PORTS_OS_OK);
        clear_log();
        F.err[OP_THREAD_JOIN] = m.e;
        CHECK_EQ_I64(t, CALL(thread_join, &th), m.r);
        SEQ(t, OP_THREAD_JOIN);
        clear_log();
        F.err[OP_THREAD_JOIN] = 0;
        CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_OK); /* still joinable: the seam is called again */
        SEQ(t, OP_THREAD_JOIN);
        CHECK_EQ_I64(t, CALL(thread_join, &th), PORTS_OS_E_ARG);
    }
}

/* ---- mutexes ----------------------------------------------------------------------------------------------- */

static void t_mutex_init_without_inheritance_is_one_seam_call(ctest_t *t) {
    ports_mutex_t m;
    bool inh = true;
    setup(t);
    F.err[OP_MATTR_INIT] = EIO; /* must never be called */
    F.err[OP_MATTR_PI] = EIO;
    F.err[OP_MATTR_DESTROY] = EIO;
    memset(&m, 0x5A, sizeof m);
    CHECK_EQ_I64(t, CALL(mutex_init, &m, false, &inh), PORTS_OS_OK);
    SEQ(t, OP_MUTEX_INIT);
    CHECK(t, F.log[0].p0 == (uintptr_t)&m);
    CHECK(t, F.log[0].p1 == 0);
    CHECK(t, !inh);
    clear_log();
    CHECK_EQ_I64(t, CALL(mutex_init, &m, false, NULL), PORTS_OS_OK);
    SEQ(t, OP_MUTEX_INIT);
}

static void t_mutex_init_with_inheritance_sequence(ctest_t *t) {
    ports_mutex_t m;
    bool inh = false;
    setup(t);
    CHECK_EQ_I64(t, CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
    SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
    CHECK(t, inh);
    CHECK(t, F.log[0].p0 != 0);
    CHECK(t, F.log[1].p0 == F.log[0].p0);
    CHECK(t, F.log[2].p0 == (uintptr_t)&m);
    CHECK(t, F.log[2].p1 == F.log[0].p0);
    CHECK(t, F.log[3].p0 == F.log[0].p0);
    clear_log();
    CHECK_EQ_I64(t, CALL(mutex_init, &m, true, NULL), PORTS_OS_OK);
    SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
}

static void t_mutex_init_falls_back_silently_and_reports_it(ctest_t *t) {
    static const int errs[] = {EPERM, ENOSYS, ENOTSUP, EINVAL, EIO, ENOMEM};
    for (size_t i = 0; i < N(errs); i++) {
        ports_mutex_t m;
        bool inh = true;
        setup(t);
        F.err[OP_MATTR_PI] = errs[i];
        CHECK_EQ_I64(t, CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
        SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
        CHECK(t, !inh);
        CHECK(t, F.log[2].p1 == F.log[0].p0);
        CHECK(t, F.log[3].p0 == F.log[0].p0);
        clear_log();
        CHECK_EQ_I64(t, CALL(mutex_init, &m, true, NULL), PORTS_OS_OK);
    }
}

static void t_mutex_init_null_mutex_is_arg(ctest_t *t) {
    bool inh = true;
    setup(t);
    CHECK_EQ_I64(t, CALL(mutex_init, NULL, false, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(mutex_init, NULL, true, &inh), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(mutex_init, NULL, true, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
    CHECK(t, inh);
}

static void t_mutex_init_error_at_each_seam_call(ctest_t *t) {
    for (int want = 0; want < 2; want++) {
        for (int sentinel = 0; sentinel < 2; sentinel++) {
            for (size_t i = 0; i < N(G); i++) {
                ports_mutex_t m;
                bool inh = sentinel != 0;
                setup(t);
                memset(&m, 0x5A, sizeof m);
                F.err[OP_MUTEX_INIT] = G[i].e;
                CHECK_EQ_I64(t, CALL(mutex_init, &m, want != 0, &inh), G[i].r);
                if (want) {
                    SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
                } else {
                    SEQ(t, OP_MUTEX_INIT);
                }
                CHECK(t, bytes_are(&m, sizeof m, 0x5A)); /* the seam scribbled; the caller's object is restored */
                CHECK(t, inh == (sentinel != 0));
            }
        }
    }
    for (size_t i = 0; i < N(G); i++) {
        ports_mutex_t m;
        bool inh = true;
        setup(t);
        memset(&m, 0x5A, sizeof m);
        F.err[OP_MATTR_INIT] = G[i].e;
        CHECK_EQ_I64(t, CALL(mutex_init, &m, true, &inh), G[i].r);
        SEQ(t, OP_MATTR_INIT);
        CHECK(t, bytes_are(&m, sizeof m, 0x5A));
        CHECK(t, inh);
        /* a failing mutexattr_destroy is ignored */
        setup(t);
        inh = false;
        F.err[OP_MATTR_DESTROY] = G[i].e;
        CHECK_EQ_I64(t, CALL(mutex_init, &m, true, &inh), PORTS_OS_OK);
        SEQ(t, OP_MATTR_INIT, OP_MATTR_PI, OP_MUTEX_INIT, OP_MATTR_DESTROY);
        CHECK(t, inh);
    }
}

static void t_mutex_lock_unlock_destroy_map_errors(ctest_t *t) {
    ports_mutex_t m;
    setup(t);
    CHECK_EQ_I64(t, CALL(mutex_lock, &m), PORTS_OS_OK);
    SEQ(t, OP_MUTEX_LOCK);
    CHECK(t, F.log[0].p0 == (uintptr_t)&m);
    clear_log();
    CHECK_EQ_I64(t, CALL(mutex_unlock, &m), PORTS_OS_OK);
    SEQ(t, OP_MUTEX_UNLOCK);
    CHECK(t, F.log[0].p0 == (uintptr_t)&m);
    clear_log();
    CHECK_EQ_I64(t, CALL(mutex_destroy, &m), PORTS_OS_OK);
    SEQ(t, OP_MUTEX_DESTROY);
    CHECK(t, F.log[0].p0 == (uintptr_t)&m);
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        F.err[OP_MUTEX_LOCK] = G[i].e;
        CHECK_EQ_I64(t, CALL(mutex_lock, &m), G[i].r);
        SEQ(t, OP_MUTEX_LOCK);
        setup(t);
        F.err[OP_MUTEX_UNLOCK] = G[i].e;
        CHECK_EQ_I64(t, CALL(mutex_unlock, &m), G[i].e == EPERM ? PORTS_OS_E_ARG : G[i].r);
        SEQ(t, OP_MUTEX_UNLOCK);
        setup(t);
        F.err[OP_MUTEX_DESTROY] = G[i].e;
        CHECK_EQ_I64(t, CALL(mutex_destroy, &m), G[i].r);
        SEQ(t, OP_MUTEX_DESTROY);
    }
    setup(t);
    CHECK_EQ_I64(t, CALL(mutex_lock, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(mutex_unlock, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(mutex_destroy, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

/* ---- conditions -------------------------------------------------------------------------------------------- */

static void t_cond_init_sequence(ctest_t *t) {
    ports_cond_t c;
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_init, &c), PORTS_OS_OK);
    SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
    CHECK(t, F.log[0].p0 != 0);
    CHECK(t, F.log[1].p0 == F.log[0].p0);
    CHECK(t, F.log[2].p0 == (uintptr_t)&c);
    CHECK(t, F.log[2].p1 == F.log[0].p0);
    CHECK(t, F.log[3].p0 == F.log[0].p0);
}

static void t_cond_init_error_at_each_seam_call(ctest_t *t) {
    ports_cond_t c;
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        memset(&c, 0x5A, sizeof c);
        F.err[OP_CATTR_INIT] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_init, &c), G[i].r);
        SEQ(t, OP_CATTR_INIT);
        CHECK(t, bytes_are(&c, sizeof c, 0x5A));
        setup(t);
        F.err[OP_CATTR_CLOCK] = G[i].e; /* no fallback to another clock */
        CHECK_EQ_I64(t, CALL(cond_init, &c), G[i].r);
        SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_CATTR_DESTROY);
        CHECK(t, bytes_are(&c, sizeof c, 0x5A));
        setup(t);
        F.err[OP_COND_INIT] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_init, &c), G[i].r);
        SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
        CHECK(t, bytes_are(&c, sizeof c, 0x5A)); /* the seam scribbled; the caller's object is restored */
        setup(t);
        F.err[OP_CATTR_DESTROY] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_init, &c), PORTS_OS_OK);
        SEQ(t, OP_CATTR_INIT, OP_CATTR_CLOCK, OP_COND_INIT, OP_CATTR_DESTROY);
    }
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_init, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

static void t_cond_signal_broadcast_destroy(ctest_t *t) {
    ports_cond_t c;
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_signal, &c), PORTS_OS_OK);
    SEQ(t, OP_COND_SIGNAL);
    CHECK(t, F.log[0].p0 == (uintptr_t)&c);
    clear_log();
    CHECK_EQ_I64(t, CALL(cond_broadcast, &c), PORTS_OS_OK);
    SEQ(t, OP_COND_BROADCAST);
    CHECK(t, F.log[0].p0 == (uintptr_t)&c);
    clear_log();
    CHECK_EQ_I64(t, CALL(cond_destroy, &c), PORTS_OS_OK);
    SEQ(t, OP_COND_DESTROY);
    CHECK(t, F.log[0].p0 == (uintptr_t)&c);
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        F.err[OP_COND_SIGNAL] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_signal, &c), G[i].r);
        SEQ(t, OP_COND_SIGNAL);
        setup(t);
        F.err[OP_COND_BROADCAST] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_broadcast, &c), G[i].r);
        SEQ(t, OP_COND_BROADCAST);
        setup(t);
        F.err[OP_COND_DESTROY] = G[i].e;
        CHECK_EQ_I64(t, CALL(cond_destroy, &c), G[i].r);
        SEQ(t, OP_COND_DESTROY);
    }
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_signal, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_broadcast, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_destroy, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

static void t_cond_wait_until_converts_the_deadline_exactly(ctest_t *t) {
    static const struct {
        uint64_t ms;
        int64_t sec, nsec;
    } v[] = {
        {1, 0, 1000000},
        {999, 0, 999000000},
        {1000, 1, 0},
        {1001, 1, 1000000},
        {1500, 1, 500000000},
        {86400000, 86400, 0},
        {1234567, 1234, 567000000},
        {1700000000123u, 1700000000, 123000000},
        {UINT64_MAX, 18446744073709551, 615000000},
    };
    ports_cond_t c;
    ports_mutex_t m;
    for (size_t i = 0; i < N(v); i++) {
        setup(t);
        CHECK_EQ_I64(t, CALL(cond_wait_until, &c, &m, v[i].ms), PORTS_OS_OK);
        SEQ(t, OP_COND_TIMEDWAIT);
        CHECK(t, F.log[0].p0 == (uintptr_t)&c);
        CHECK(t, F.log[0].p1 == (uintptr_t)&m);
        CHECK_EQ_I64(t, F.log[0].a, v[i].sec);
        CHECK_EQ_I64(t, F.log[0].b, v[i].nsec);
    }
}

static void t_cond_wait_until_no_deadline_waits_untimed(ctest_t *t) {
    ports_cond_t c;
    ports_mutex_t m;
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_wait_until, &c, &m, PORTS_NO_DEADLINE), PORTS_OS_OK);
    SEQ(t, OP_COND_WAIT);
    CHECK(t, F.log[0].p0 == (uintptr_t)&c);
    CHECK(t, F.log[0].p1 == (uintptr_t)&m);
    static const emap_t r[] = {{EINTR, PORTS_OS_OK}, {EINVAL, PORTS_OS_E_ARG}, {EPERM, PORTS_OS_E_PERM},
                               {EIO, PORTS_OS_E_FAIL}, {EAGAIN, PORTS_OS_E_RESOURCE}};
    for (size_t i = 0; i < N(r); i++) {
        setup(t);
        F.err[OP_COND_WAIT] = r[i].e;
        CHECK_EQ_I64(t, CALL(cond_wait_until, &c, &m, PORTS_NO_DEADLINE), r[i].r);
        SEQ(t, OP_COND_WAIT);
    }
}

static void t_cond_wait_until_maps_results(ctest_t *t) {
    static const emap_t r[] = {{0, PORTS_OS_OK},           {EINTR, PORTS_OS_OK},       {ETIMEDOUT, PORTS_OS_E_TIMEOUT},
                               {EINVAL, PORTS_OS_E_ARG},   {EPERM, PORTS_OS_E_PERM},   {EIO, PORTS_OS_E_FAIL},
                               {EAGAIN, PORTS_OS_E_RESOURCE}, {ENOMEM, PORTS_OS_E_RESOURCE}};
    ports_cond_t c;
    ports_mutex_t m;
    for (size_t i = 0; i < N(r); i++) {
        setup(t);
        F.err[OP_COND_TIMEDWAIT] = r[i].e;
        CHECK_EQ_I64(t, CALL(cond_wait_until, &c, &m, 5000), r[i].r);
        SEQ(t, OP_COND_TIMEDWAIT);
    }
    /* a deadline in the past: still exactly one seam call (the seam answers ETIMEDOUT), nothing else */
    setup(t);
    F.err[OP_COND_TIMEDWAIT] = ETIMEDOUT;
    CHECK_EQ_I64(t, CALL(cond_wait_until, &c, &m, 1), PORTS_OS_E_TIMEOUT);
    SEQ(t, OP_COND_TIMEDWAIT);
    CHECK_EQ_I64(t, F.log[0].a, 0);
    CHECK_EQ_I64(t, F.log[0].b, 1000000);
}

static void t_cond_wait_until_null_arguments_are_arg(ctest_t *t) {
    ports_cond_t c;
    ports_mutex_t m;
    setup(t);
    CHECK_EQ_I64(t, CALL(cond_wait_until, NULL, &m, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_wait_until, &c, NULL, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_wait_until, NULL, NULL, 5000), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_wait_until, NULL, &m, PORTS_NO_DEADLINE), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, CALL(cond_wait_until, &c, NULL, PORTS_NO_DEADLINE), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

/* ---- priority ---------------------------------------------------------------------------------------------- */

static ports_os_err_t prio(ports_os_prio_kind_t k, int32_t v) {
    ports_os_prio_ask_t a = {k, v};
    return P.ops->thread_prio_apply(P.ctx, &a);
}

static void t_prio_fifo_sequence(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{0, 1}, {0, 99}, {0, 50}, {10, 20}, {50, 50}, {1, 1}, {98, 99}};
    for (size_t i = 0; i < N(v); i++) {
        setup(t);
        F.rt_cur = v[i].cur;
        F.rt_set = -1;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, v[i].val), PORTS_OS_OK);
        SEQ(t, OP_RT_GET, OP_RT_SET);
        CHECK_EQ_I64(t, F.rt_set, v[i].val);
    }
}

static void t_prio_fifo_range_is_one_to_ninety_nine(ctest_t *t) {
    static const int32_t bad[] = {0, -1, 100, 101, 1000, INT32_MIN, INT32_MAX};
    setup(t);
    for (size_t i = 0; i < N(bad); i++) {
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, bad[i]), PORTS_OS_E_ARG);
    }
    CHECK_EQ_U64(t, F.n, 0);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 1), PORTS_OS_OK);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 99), PORTS_OS_OK);
}

static void t_prio_fifo_never_lowers(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{50, 10}, {2, 1}, {99, 98}, {99, 1}};
    for (size_t i = 0; i < N(v); i++) {
        setup(t);
        F.rt_cur = v[i].cur;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, v[i].val), PORTS_OS_E_PERM);
        SEQ(t, OP_RT_GET);
    }
}

static void t_prio_fifo_error_at_each_seam_call(ctest_t *t) {
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        F.err[OP_RT_GET] = G[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 5), G[i].r);
        SEQ(t, OP_RT_GET);
        setup(t);
        F.err[OP_RT_SET] = G[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_FIFO, 5), G[i].r);
        SEQ(t, OP_RT_GET, OP_RT_SET);
    }
}

static void t_prio_nice_sequence_and_equal_value(ctest_t *t) {
    static const struct {
        int cur, val;
        bool sets;
    } v[] = {{0, -10, true}, {0, -20, true}, {19, -20, true}, {-5, -6, true}, {5, 4, true}, {0, 0, false},
             {-5, -5, false}, {19, 19, false}, {-20, -20, false}};
    for (size_t i = 0; i < N(v); i++) {
        setup(t);
        F.nice_cur = v[i].cur;
        F.nice_set = 1234;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, v[i].val), PORTS_OS_OK);
        if (v[i].sets) {
            SEQ(t, OP_NICE_GET, OP_NICE_SET);
            CHECK_EQ_I64(t, F.nice_set, v[i].val);
        } else {
            SEQ(t, OP_NICE_GET);
            CHECK_EQ_I64(t, F.nice_set, 1234);
        }
    }
}

static void t_prio_nice_never_lowers(ctest_t *t) {
    static const struct {
        int cur, val;
    } v[] = {{0, 19}, {0, 1}, {-5, -4}, {5, 6}, {-20, 19}, {18, 19}};
    for (size_t i = 0; i < N(v); i++) {
        setup(t);
        F.nice_cur = v[i].cur;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, v[i].val), PORTS_OS_E_PERM);
        SEQ(t, OP_NICE_GET);
    }
}

static void t_prio_nice_range_is_minus_twenty_to_nineteen(ctest_t *t) {
    static const int32_t bad[] = {20, 21, 100, -21, -22, -1000, INT32_MIN, INT32_MAX};
    setup(t);
    for (size_t i = 0; i < N(bad); i++) {
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, bad[i]), PORTS_OS_E_ARG);
    }
    CHECK_EQ_U64(t, F.n, 0);
    F.nice_cur = 19;
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -20), PORTS_OS_OK);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, 19), PORTS_OS_OK); /* equal: nothing to do */
    F.nice_cur = 18;
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, 19), PORTS_OS_E_PERM);
}

static void t_prio_nice_error_at_each_seam_call(ctest_t *t) {
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        F.err[OP_NICE_GET] = G[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -5), G[i].r);
        SEQ(t, OP_NICE_GET);
        setup(t);
        F.err[OP_NICE_SET] = G[i].e;
        CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_NICE, -5), G[i].r);
        SEQ(t, OP_NICE_GET, OP_NICE_SET);
    }
}

static void t_prio_qos_ui_unsupported_and_bad_asks(ctest_t *t) {
    ports_os_prio_ask_t a;
    setup(t);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_QOS_UI, 0), PORTS_OS_E_UNSUPPORTED);
    CHECK_EQ_I64(t, prio(PORTS_OS_PRIO_QOS_UI, 7), PORTS_OS_E_UNSUPPORTED);
    a.kind = (ports_os_prio_kind_t)3;
    a.value = 1;
    CHECK_EQ_I64(t, P.ops->thread_prio_apply(P.ctx, &a), PORTS_OS_E_ARG);
    a.kind = (ports_os_prio_kind_t)99;
    CHECK_EQ_I64(t, P.ops->thread_prio_apply(P.ctx, &a), PORTS_OS_E_ARG);
    a.kind = (ports_os_prio_kind_t)-1;
    CHECK_EQ_I64(t, P.ops->thread_prio_apply(P.ctx, &a), PORTS_OS_E_ARG);
    CHECK_EQ_I64(t, P.ops->thread_prio_apply(P.ctx, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

static void t_thread_nice_reads_the_seam_and_leaves_outputs_on_error(ctest_t *t) {
    static const int vals[] = {0, -3, 19, -20, 7};
    int32_t n;
    for (size_t i = 0; i < N(vals); i++) {
        setup(t);
        F.nice_cur = vals[i];
        n = 77;
        CHECK_EQ_I64(t, CALL(thread_nice, &n), PORTS_OS_OK);
        CHECK_EQ_I64(t, n, vals[i]);
        SEQ(t, OP_NICE_GET);
    }
    for (size_t i = 0; i < N(G); i++) {
        setup(t);
        F.err[OP_NICE_GET] = G[i].e;
        n = 77;
        CHECK_EQ_I64(t, CALL(thread_nice, &n), G[i].r);
        CHECK_EQ_I64(t, n, 77);
        SEQ(t, OP_NICE_GET);
    }
    setup(t);
    CHECK_EQ_I64(t, CALL(thread_nice, NULL), PORTS_OS_E_ARG);
    CHECK_EQ_U64(t, F.n, 0);
}

/* ---- memory lock ------------------------------------------------------------------------------------------- */

static void t_mem_lock_locks_then_prefaults(ctest_t *t) {
    setup(t);
    CHECK_EQ_I64(t, P.ops->mem_lock(P.ctx), PORTS_OS_OK);
    SEQ(t, OP_MLOCKALL, OP_PREFAULT);
    CHECK_EQ_I64(t, F.mlock_flags, MCL_CURRENT | MCL_FUTURE);
    CHECK_EQ_U64(t, F.prefault_bytes, OSAL_PREFAULT_BYTES);
}

static void t_mem_lock_error_skips_the_prefault_and_maps(ctest_t *t) {
    static const emap_t r[] = {
        {ENOSYS, PORTS_OS_E_UNSUPPORTED}, {ENOTSUP, PORTS_OS_E_UNSUPPORTED}, {EPERM, PORTS_OS_E_PERM},
        {EACCES, PORTS_OS_E_PERM},        {ENOMEM, PORTS_OS_E_PERM},         {EAGAIN, PORTS_OS_E_PERM},
        {EINVAL, PORTS_OS_E_FAIL},        {EIO, PORTS_OS_E_FAIL},            {EINTR, PORTS_OS_E_FAIL},
    };
    for (size_t i = 0; i < N(r); i++) {
        setup(t);
        F.err[OP_MLOCKALL] = r[i].e;
        CHECK_EQ_I64(t, P.ops->mem_lock(P.ctx), r[i].r);
        SEQ(t, OP_MLOCKALL);
        CHECK_EQ_U64(t, F.prefault_bytes, 0);
    }
}

CTEST_SUITE("osal",
    {"port_over_validates_and_shares_ops", t_port_over_validates_and_shares_ops},
    {"port_over_accepts_a_complete_table_followed_by_a_zero_word", t_port_over_accepts_a_complete_table_followed_by_a_zero_word},
    {"real_table_is_complete_and_stable", t_real_table_is_complete_and_stable},
    {"thread_start_seam_calls_and_stack_geometry", t_thread_start_seam_calls_and_stack_geometry},
    {"thread_start_entry_runs_fn_with_arg_once", t_thread_start_entry_runs_fn_with_arg_once},
    {"thread_start_checks_arguments_and_stack_size", t_thread_start_checks_arguments_and_stack_size},
    {"thread_start_error_at_each_seam_call", t_thread_start_error_at_each_seam_call},
    {"thread_join_makes_one_seam_call_with_the_created_id", t_thread_join_makes_one_seam_call_with_the_created_id},
    {"thread_join_twice_unstarted_and_null_are_arg", t_thread_join_twice_unstarted_and_null_are_arg},
    {"thread_join_error_mapping_and_handle_stays_started", t_thread_join_error_mapping_and_handle_stays_started},
    {"mutex_init_without_inheritance_is_one_seam_call", t_mutex_init_without_inheritance_is_one_seam_call},
    {"mutex_init_with_inheritance_sequence", t_mutex_init_with_inheritance_sequence},
    {"mutex_init_falls_back_silently_and_reports_it", t_mutex_init_falls_back_silently_and_reports_it},
    {"mutex_init_null_mutex_is_arg", t_mutex_init_null_mutex_is_arg},
    {"mutex_init_error_at_each_seam_call", t_mutex_init_error_at_each_seam_call},
    {"mutex_lock_unlock_destroy_map_errors", t_mutex_lock_unlock_destroy_map_errors},
    {"cond_init_sequence", t_cond_init_sequence},
    {"cond_init_error_at_each_seam_call", t_cond_init_error_at_each_seam_call},
    {"cond_signal_broadcast_destroy", t_cond_signal_broadcast_destroy},
    {"cond_wait_until_converts_the_deadline_exactly", t_cond_wait_until_converts_the_deadline_exactly},
    {"cond_wait_until_no_deadline_waits_untimed", t_cond_wait_until_no_deadline_waits_untimed},
    {"cond_wait_until_maps_results", t_cond_wait_until_maps_results},
    {"cond_wait_until_null_arguments_are_arg", t_cond_wait_until_null_arguments_are_arg},
    {"prio_fifo_sequence", t_prio_fifo_sequence},
    {"prio_fifo_range_is_one_to_ninety_nine", t_prio_fifo_range_is_one_to_ninety_nine},
    {"prio_fifo_never_lowers", t_prio_fifo_never_lowers},
    {"prio_fifo_error_at_each_seam_call", t_prio_fifo_error_at_each_seam_call},
    {"prio_nice_sequence_and_equal_value", t_prio_nice_sequence_and_equal_value},
    {"prio_nice_never_lowers", t_prio_nice_never_lowers},
    {"prio_nice_range_is_minus_twenty_to_nineteen", t_prio_nice_range_is_minus_twenty_to_nineteen},
    {"prio_nice_error_at_each_seam_call", t_prio_nice_error_at_each_seam_call},
    {"prio_qos_ui_unsupported_and_bad_asks", t_prio_qos_ui_unsupported_and_bad_asks},
    {"thread_nice_reads_the_seam_and_leaves_outputs_on_error", t_thread_nice_reads_the_seam_and_leaves_outputs_on_error},
    {"mem_lock_locks_then_prefaults", t_mem_lock_locks_then_prefaults},
    {"mem_lock_error_skips_the_prefault_and_maps", t_mem_lock_error_skips_the_prefault_and_maps})
