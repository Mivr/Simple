/* Contract smoke test for lib/base/ports/ports.h: every table compiles and links as a static const instance
 * of stub functions, a table is only function pointers, and a call through each entry reaches its stub with
 * the arguments the header promises. No behaviour is tested (there is none). Public header only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "ctest/ctest.h"

/* A table is only function pointers: its size is exactly the field count times a pointer. */
_Static_assert(sizeof(ports_clock_ops_t) == 1 * sizeof(void *), "clock ops");
_Static_assert(sizeof(ports_wall_ops_t) == 1 * sizeof(void *), "wall ops");
_Static_assert(sizeof(ports_stream_ops_t) == 4 * sizeof(void *), "stream ops");
_Static_assert(sizeof(ports_kfs_ops_t) == 8 * sizeof(void *), "kfs ops");
_Static_assert(sizeof(ports_random_ops_t) == 1 * sizeof(void *), "random ops");
_Static_assert(sizeof(ports_lock_ops_t) == 3 * sizeof(void *), "lock ops");
_Static_assert(sizeof(ports_osal_ops_t) == 14 * sizeof(void *), "osal ops");

/* Every port value is exactly {ops, ctx}. */
_Static_assert(sizeof(ports_clock_t) == 2 * sizeof(void *), "clock port");
_Static_assert(sizeof(ports_wall_t) == 2 * sizeof(void *), "wall port");
_Static_assert(sizeof(ports_stream_t) == 2 * sizeof(void *), "stream port");
_Static_assert(sizeof(ports_kfs_t) == 2 * sizeof(void *), "kfs port");
_Static_assert(sizeof(ports_random_t) == 2 * sizeof(void *), "random port");
_Static_assert(sizeof(ports_lock_t) == 2 * sizeof(void *), "lock port");
_Static_assert(sizeof(ports_osal_t) == 2 * sizeof(void *), "osal port");

/* The osal objects are caller storage of the promised size and alignment. */
_Static_assert(sizeof(ports_mutex_t) == PORTS_MUTEX_SIZE, "mutex size");
_Static_assert(sizeof(ports_cond_t) == PORTS_COND_SIZE, "cond size");
_Static_assert(sizeof(ports_thread_t) == PORTS_THREAD_SIZE, "thread size");
_Static_assert(_Alignof(ports_mutex_t) >= 16, "mutex align");
_Static_assert(_Alignof(ports_cond_t) >= 16, "cond align");
_Static_assert(_Alignof(ports_thread_t) >= 16, "thread align");

/* Success statuses are zero in every enum, and no deadline is zero. */
_Static_assert(PORTS_WALL_OK == 0 && PORTS_STREAM_OK == 0 && PORTS_KFS_OK == 0, "ok is zero");
_Static_assert(PORTS_RANDOM_OK == 0 && PORTS_LOCK_OK == 0 && PORTS_OS_OK == 0, "ok is zero");
_Static_assert(PORTS_NO_DEADLINE == 0, "no deadline is zero");

/* A directory entry holds a maximal name plus its NUL. */
_Static_assert(sizeof(((ports_kfs_dirent_t *)0)->name) == PORTS_KFS_NAME_MAX + 1u, "dirent name");

/* ---- stubs: each records its arguments in the ctx so the test can see the call went through ---------- */

typedef struct probe_t {
    int calls;
    uint64_t u64;
    size_t sz;
    const void *ptr;
    uint16_t u16;
    int32_t i32;
} probe_t;

static uint64_t s_now(void *ctx) { ((probe_t *)ctx)->calls++; return 7; }
static const ports_clock_ops_t clock_ops = {s_now};

static ports_wall_err_t s_wall(void *ctx, ports_wall_time_t *out) {
    ((probe_t *)ctx)->calls++;
    out->sec = 1700000000;
    out->ms = 999;
    return PORTS_WALL_OK;
}
static const ports_wall_ops_t wall_ops = {s_wall};

static ports_stream_err_t s_connect(void *ctx, core_str_t host, uint16_t port, uint64_t dl) {
    probe_t *p = ctx;
    p->calls++;
    p->sz = host.len;
    p->u16 = port;
    p->u64 = dl;
    return PORTS_STREAM_OK;
}
static ports_stream_err_t s_swrite(void *ctx, const void *buf, size_t len) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = buf;
    p->sz = len;
    return PORTS_STREAM_OK;
}
static ports_stream_err_t s_sread(void *ctx, void *buf, size_t cap, size_t *n) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = buf;
    *n = cap;
    return PORTS_STREAM_OK;
}
static ports_stream_err_t s_sclose(void *ctx) { ((probe_t *)ctx)->calls++; return PORTS_STREAM_E_CLOSED; }
static const ports_stream_ops_t stream_ops = {s_connect, s_swrite, s_sread, s_sclose};

static ports_kfs_err_t k_read(void *ctx, core_str_t name, void *buf, size_t cap, size_t *n) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = buf;
    (void)name;
    *n = cap;
    return PORTS_KFS_E_TOO_BIG;
}
static ports_kfs_err_t k_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = buf;
    p->u64 = offset;
    p->sz = name.len;
    *n = cap;
    return PORTS_KFS_E_NAME;
}
static ports_kfs_err_t k_truncate(void *ctx, core_str_t name, uint64_t size) {
    probe_t *p = ctx;
    p->calls++;
    p->u64 = size;
    p->sz = name.len;
    return PORTS_KFS_E_ARG;
}
static ports_kfs_err_t k_replace(void *ctx, core_str_t name, const void *d, size_t n, uint16_t mode) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = d;
    p->sz = n + name.len;
    p->u16 = mode;
    return PORTS_KFS_OK;
}
static ports_kfs_err_t k_append(void *ctx, core_str_t name, const void *d, size_t n) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = d;
    p->sz = n + name.len;
    return PORTS_KFS_E_NO_SPACE;
}
static ports_kfs_err_t k_list(void *ctx, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                              bool *more) {
    probe_t *p = ctx;
    p->calls++;
    p->sz = after.len;
    out[0].name[0] = 'a';
    out[0].name[1] = '\0';
    out[0].name_len = 1;
    out[0].size = 3;
    *n = cap;
    *more = true;
    return PORTS_KFS_OK;
}
static ports_kfs_err_t k_remove(void *ctx, core_str_t name) {
    probe_t *p = ctx;
    p->calls++;
    p->sz = name.len;
    return PORTS_KFS_E_NOT_FOUND;
}
static ports_kfs_err_t k_free(void *ctx, uint64_t *out) {
    ((probe_t *)ctx)->calls++;
    *out = 4096;
    return PORTS_KFS_OK;
}
static const ports_kfs_ops_t kfs_ops = {k_read, k_read_at, k_truncate, k_replace, k_append, k_list, k_remove, k_free};

static ports_random_err_t r_fill(void *ctx, void *buf, size_t len) {
    probe_t *p = ctx;
    p->calls++;
    p->ptr = buf;
    p->sz = len;
    return PORTS_RANDOM_E_FAIL;
}
static const ports_random_ops_t random_ops = {r_fill};

static ports_lock_err_t l_acquire(void *ctx, core_str_t key, uint64_t dl) {
    probe_t *p = ctx;
    p->calls++;
    p->sz = key.len;
    p->u64 = dl;
    return PORTS_LOCK_E_BUSY;
}
static ports_lock_err_t l_release(void *ctx) { ((probe_t *)ctx)->calls++; return PORTS_LOCK_E_NOT_HELD; }
static bool l_held(void *ctx) { ((probe_t *)ctx)->calls++; return true; }
static const ports_lock_ops_t lock_ops = {l_acquire, l_release, l_held};

static ports_os_err_t o_tstart(void *ctx, ports_thread_t *t, void *stack, size_t size, ports_thread_fn_t fn,
                               void *arg) {
    probe_t *p = ctx;
    (void)t;
    (void)fn;
    (void)arg;
    p->calls++;
    p->ptr = stack;
    p->sz = size;
    return PORTS_OS_E_STACK;
}
static ports_os_err_t o_tjoin(void *ctx, ports_thread_t *t) { (void)t; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_prio(void *ctx, const ports_os_prio_ask_t *ask) {
    probe_t *p = ctx;
    p->calls++;
    p->i32 = ask->value + (int32_t)ask->kind;
    return PORTS_OS_E_PERM;
}
static ports_os_err_t o_nice(void *ctx, int32_t *nice) {
    ((probe_t *)ctx)->calls++;
    *nice = -10;
    return PORTS_OS_OK;
}
static ports_os_err_t o_minit(void *ctx, ports_mutex_t *m, bool want, bool *inh) {
    (void)m;
    ((probe_t *)ctx)->calls++;
    *inh = want;
    return PORTS_OS_OK;
}
static ports_os_err_t o_mlock(void *ctx, ports_mutex_t *m) { (void)m; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_munlock(void *ctx, ports_mutex_t *m) { (void)m; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_mdestroy(void *ctx, ports_mutex_t *m) { (void)m; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_cinit(void *ctx, ports_cond_t *c) { (void)c; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_cwait(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t dl) {
    probe_t *p = ctx;
    (void)c;
    (void)m;
    p->calls++;
    p->u64 = dl;
    return PORTS_OS_E_TIMEOUT;
}
static ports_os_err_t o_csig(void *ctx, ports_cond_t *c) { (void)c; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_cbcast(void *ctx, ports_cond_t *c) { (void)c; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_cdestroy(void *ctx, ports_cond_t *c) { (void)c; ((probe_t *)ctx)->calls++; return PORTS_OS_OK; }
static ports_os_err_t o_memlock(void *ctx) { ((probe_t *)ctx)->calls++; return PORTS_OS_E_UNSUPPORTED; }
static const ports_osal_ops_t osal_ops = {o_tstart, o_tjoin,  o_prio,  o_nice,  o_minit,   o_mlock,  o_munlock,
                                          o_mdestroy, o_cinit, o_cwait, o_csig, o_cbcast, o_cdestroy, o_memlock};

static void noop_thread(void *arg) { (void)arg; }

/* ---- tests -------------------------------------------------------------------------------------------- */

static void t_clock_wall(ctest_t *t) {
    probe_t pr = {0};
    ports_clock_t c = {&clock_ops, &pr};
    CHECK_EQ_U64(t, c.ops->now_ms(c.ctx), 7);
    ports_wall_t w = {&wall_ops, &pr};
    ports_wall_time_t wt = {0, 0};
    CHECK_EQ_I64(t, w.ops->now_utc(w.ctx, &wt), PORTS_WALL_OK);
    CHECK_EQ_I64(t, wt.sec, 1700000000);
    CHECK_EQ_U64(t, wt.ms, 999);
    CHECK_EQ_I64(t, pr.calls, 2);
}

static void t_stream(ctest_t *t) {
    probe_t pr = {0};
    ports_stream_t s = {&stream_ops, &pr};
    unsigned char b[4];
    size_t n = 0;
    CHECK_EQ_I64(t, s.ops->connect(s.ctx, (core_str_t){"h", 1}, 443, 55), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, pr.u16, 443);
    CHECK_EQ_U64(t, pr.u64, 55);
    CHECK_EQ_I64(t, s.ops->write(s.ctx, b, sizeof b), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, pr.sz, sizeof b);
    CHECK_EQ_I64(t, s.ops->read(s.ctx, b, sizeof b, &n), PORTS_STREAM_OK);
    CHECK_EQ_U64(t, n, sizeof b);
    CHECK_EQ_I64(t, s.ops->close(s.ctx), PORTS_STREAM_E_CLOSED);
    CHECK_EQ_I64(t, pr.calls, 4);
}

static void t_kfs(ctest_t *t) {
    probe_t pr = {0};
    ports_kfs_t k = {&kfs_ops, &pr};
    unsigned char b[8];
    size_t n = 0;
    uint32_t cnt = 0;
    bool more = false;
    uint64_t freeb = 0;
    ports_kfs_dirent_t ents[2];
    core_str_t nm = {"book", 4};
    CHECK_EQ_I64(t, k.ops->read_all(k.ctx, nm, b, sizeof b, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_U64(t, n, sizeof b);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, nm, 77, b, 5, &n), PORTS_KFS_E_NAME);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, pr.u64, 77);
    CHECK(t, pr.ptr == b);
    CHECK_EQ_I64(t, k.ops->truncate(k.ctx, nm, 9), PORTS_KFS_E_ARG);
    CHECK_EQ_U64(t, pr.u64, 9);
    CHECK_EQ_U64(t, pr.sz, 4);
    CHECK_EQ_I64(t, k.ops->replace(k.ctx, nm, b, 3, 0600), PORTS_KFS_OK);
    CHECK_EQ_U64(t, pr.u16, 0600);
    CHECK_EQ_U64(t, pr.sz, 7);
    CHECK_EQ_I64(t, k.ops->append_sync(k.ctx, nm, b, 1), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, (core_str_t){NULL, 0}, ents, 2, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 2);
    CHECK(t, more);
    CHECK_EQ_U64(t, ents[0].name_len, 1);
    CHECK_EQ_U64(t, ents[0].size, 3);
    CHECK_EQ_I64(t, k.ops->remove(k.ctx, nm), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(t, k.ops->free_bytes(k.ctx, &freeb), PORTS_KFS_OK);
    CHECK_EQ_U64(t, freeb, 4096);
    CHECK_EQ_I64(t, pr.calls, 8);
}

static void t_random_lock(ctest_t *t) {
    probe_t pr = {0};
    ports_random_t r = {&random_ops, &pr};
    unsigned char b[32];
    CHECK_EQ_I64(t, r.ops->fill(r.ctx, b, sizeof b), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, pr.sz, sizeof b);
    probe_t pl = {0};
    ports_lock_t l = {&lock_ops, &pl};
    CHECK_EQ_I64(t, l.ops->acquire(l.ctx, (core_str_t){"k", 1}, 100), PORTS_LOCK_E_BUSY);
    CHECK_EQ_U64(t, pl.u64, 100);
    CHECK(t, l.ops->held(l.ctx));
    CHECK_EQ_I64(t, l.ops->release(l.ctx), PORTS_LOCK_E_NOT_HELD);
    CHECK_EQ_I64(t, pl.calls, 3);
}

static void t_osal(ctest_t *t) {
    probe_t pr = {0};
    ports_osal_t os = {&osal_ops, &pr};
    ports_mutex_t m;
    ports_cond_t c;
    ports_thread_t th;
    unsigned char stack[64];
    bool inh = false;
    int32_t nice = 0;
    ports_os_prio_ask_t ask = {PORTS_OS_PRIO_NICE, -10};
    CHECK_EQ_I64(t, os.ops->thread_start(os.ctx, &th, stack, sizeof stack, noop_thread, NULL), PORTS_OS_E_STACK);
    CHECK_EQ_U64(t, pr.sz, sizeof stack);
    CHECK_EQ_I64(t, os.ops->thread_join(os.ctx, &th), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->thread_prio_apply(os.ctx, &ask), PORTS_OS_E_PERM);
    CHECK_EQ_I64(t, pr.i32, -9);
    CHECK_EQ_I64(t, os.ops->thread_nice(os.ctx, &nice), PORTS_OS_OK);
    CHECK_EQ_I64(t, nice, -10);
    CHECK_EQ_I64(t, os.ops->mutex_init(os.ctx, &m, true, &inh), PORTS_OS_OK);
    CHECK(t, inh);
    CHECK_EQ_I64(t, os.ops->mutex_lock(os.ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->cond_init(os.ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->cond_wait_until(os.ctx, &c, &m, 9), PORTS_OS_E_TIMEOUT);
    CHECK_EQ_U64(t, pr.u64, 9);
    CHECK_EQ_I64(t, os.ops->cond_signal(os.ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->cond_broadcast(os.ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->mutex_unlock(os.ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->cond_destroy(os.ctx, &c), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->mutex_destroy(os.ctx, &m), PORTS_OS_OK);
    CHECK_EQ_I64(t, os.ops->mem_lock(os.ctx), PORTS_OS_E_UNSUPPORTED);
    CHECK_EQ_I64(t, pr.calls, 14);
}

CTEST_SUITE("ports_compile",
    {"clock_wall", t_clock_wall},
    {"stream", t_stream},
    {"kfs", t_kfs},
    {"random_lock", t_random_lock},
    {"osal", t_osal})
