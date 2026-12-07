/* lib/io/osal/osal.h: the production ports_osal_t (threads, mutex, condition, priority, memory lock) over a
 * pthread seam. The only module that calls pthread.
 *
 * Level L2. Used through mbox and an application's composition root. Memory: none of its
 * own; every object (thread handle, mutex, condition, stack) is caller storage, nothing is allocated, nothing is
 * static and mutable. The sizes of ports_mutex_t / ports_cond_t / ports_thread_t are checked against the
 * native types by static asserts in the implementation. This header needs no POSIX feature macro.
 *
 * ---- Seam -------------------------------------------------------------------------------------------------
 * Only a seam (a const table of functions, `osal_sys_t`) touches the OS, so tests script every call. Every
 * seam function takes `ctx` first (the sys_ctx given to osal_port_over, unchanged, may be NULL) and returns int:
 * 0, or a POSITIVE errno value as pthread does (EAGAIN, EINVAL, ...). Nothing negative is ever returned by a
 * seam function; the adapter treats any nonzero value as an error. A seam function that fails leaves its
 * output parameters unspecified; the adapter never reads them after an error.
 * Objects: the seam receives, as `void *m` / `void *c`, the ADDRESS of the caller's ports_mutex_t /
 * ports_cond_t (the same pointer value the port function was given), so the real table casts it to
 * pthread_mutex_t / pthread_cond_t. Attribute objects (`attr`) are adapter-local scratch of type osal_attr_t,
 * created and destroyed by the adapter through the seam. The adapter makes EXACTLY the seam calls listed per
 * function below, in that order, one call per step, never a retry (not even after EINTR) and no other seam call.
 * Where a step fails, later steps are skipped except the "destroy" steps said to run.
 * The real table `osal_sys_libc` calls the pthread / libc function named by each field (listed at the field),
 * ignores `ctx`, and returns the function's own return value (for nice_get/nice_set/mlockall: 0 or the errno).
 *
 * ---- The port tables ----------------------------------------------------------------------------------------
 * osal_port() returns a pointer to one static const ports_osal_t whose ctx is NULL and whose ops are the
 * shared osal ops table; a NULL ctx means "use osal_sys_libc". osal_port_over(o, sys, sys_ctx) returns a
 * ports_osal_t whose ops are THE SAME shared table (pointer-equal to osal_port()->ops) and whose ctx is `o`
 * (initialised from sys / sys_ctx). It makes no seam call. If `o` or `sys` is NULL, or any entry of `sys` is NULL,
 * it returns {ops = NULL, ctx = NULL} and leaves *o untouched. Every port function checks its pointer
 * arguments first: a NULL ctx is the libc seam; a NULL thread / mutex / cond / fn / ask / out argument that the
 * function needs gives PORTS_OS_E_ARG with NO seam call and nothing written (mutex_init's `inherited` and
 * thread_start's `arg` may be NULL). Port functions are thread-safe in the sense of ports.h; osal_t is only read.
 *
 * ---- Error mapping ------------------------------------------------------------------------------------------
 * Map G (the default for a nonzero seam result): EAGAIN, ENOMEM -> E_RESOURCE; EPERM, EACCES -> E_PERM;
 * ENOSYS, ENOTSUP, EOPNOTSUPP -> E_UNSUPPORTED; ETIMEDOUT -> E_TIMEOUT; EINVAL, EBUSY -> E_ARG; any other value
 * (EINTR included) -> E_FAIL. Per-function overrides are stated below and replace G for that function. EINTR is
 * never retried; it is E_FAIL except for cond_wait_until where it is a spurious wake-up (OK).
 * "Outputs untouched on error" is exact: on any non-OK status the caller's *t, *m, *c, *nice and *inherited are
 * bytewise as they were before the call, even if the seam scribbled on the object before failing.
 *
 * ---- Threads ----------------------------------------------------------------------------------------------
 * thread_start(t, stack, stack_size, fn, arg):
 *   1. t == NULL or fn == NULL -> E_ARG (no seam call).
 *   2. Stack geometry. lo = stack rounded UP to a multiple of 16, hi = stack + stack_size rounded DOWN to a
 *      multiple of 16 (addresses). The record area is [hi - OSAL_STACK_RESERVE, hi): the adapter keeps fn and arg
 *      there for the thread's entry. stack == NULL, hi <= lo, or hi - lo < OSAL_STACK_MIN + OSAL_STACK_RESERVE
 *      -> E_STACK (no seam call). So a 16-aligned stack of exactly OSAL_STACK_MIN + OSAL_STACK_RESERVE bytes is
 *      accepted and one byte less is E_STACK; a stack whose start is misaligned by k bytes loses (16 - k) % 16 bytes.
 *   3. Seam calls, in order: attr_init(attr); attr_setstack(attr, lo, hi - lo - OSAL_STACK_RESERVE);
 *      thread_create(slot, attr, entry, rec); attr_destroy(attr). `slot` is a private OSAL_TID_SIZE-byte scratch
 *      slot of the adapter, `rec` == (void *)(hi - OSAL_STACK_RESERVE). `entry(rec)`, called by the seam on the new
 *      thread (once, the seam may also call it inline in a fake), calls fn(arg) exactly once and returns NULL.
 *      The record stays valid until thread_join returns, as ports.h demands for stack and arg.
 *   4. Failures: attr_init -> G (no attr_destroy). attr_setstack -> E_STACK for any nonzero value, then
 *      attr_destroy. thread_create -> E_STACK for EINVAL, otherwise G (EAGAIN -> E_RESOURCE), then attr_destroy.
 *      An error from attr_destroy is ignored (the result is the earlier status, or OK after a good create).
 *      On any error *t is untouched and no thread exists. On OK the bytes the seam stored in `slot` are copied
 *      into *t and *t is marked started.
 * thread_join(t): t == NULL -> E_ARG. A *t that is not started (zero-filled, or already joined) -> E_ARG, no seam
 *   call. Otherwise one seam call thread_join(slot') where slot' holds, bytewise (first OSAL_TID_SIZE bytes), what
 *   thread_create stored. Result: G, except ESRCH and EDEADLK -> E_ARG. Only on OK is *t invalidated (a second join
 *   gives E_ARG, no seam call); after an error *t is still started and a later join makes the seam call again.
 * thread_prio_apply / thread_nice are in "Priority". Priorities never lower the current priority.
 *
 * ---- Mutexes ----------------------------------------------------------------------------------------------
 * mutex_init(m, want_prio_inherit, inherited):
 *   want_prio_inherit == false: one seam call mutex_init(m, NULL). OK sets *inherited = false (if non-NULL).
 *   want_prio_inherit == true: mutexattr_init(attr); mutexattr_setprotocol_inherit(attr); mutex_init(m, attr);
 *   mutexattr_destroy(attr). A failure of mutexattr_setprotocol_inherit (any value) is NOT an error: the adapter
 *   goes on to mutex_init(m, attr) and, if that is OK, reports *inherited = false; if everything succeeded
 *   *inherited = true. Failures: mutexattr_init -> G (no destroy); mutex_init -> G, then mutexattr_destroy; an
 *   error from mutexattr_destroy is ignored. Error: *m and *inherited untouched.
 * mutex_lock(m): one seam call mutex_lock(m). mutex_unlock(m): one call mutex_unlock(m); EPERM -> E_ARG
 *   (otherwise G). mutex_destroy(m): one call mutex_destroy(m). All map by G. No retry, no deadline.
 *
 * ---- Conditions -------------------------------------------------------------------------------------------
 * cond_init(c): condattr_init(attr); condattr_setclock_monotonic(attr); cond_init(c, attr); condattr_destroy(attr).
 *   Failures: condattr_init -> G (no destroy); condattr_setclock_monotonic -> G, then condattr_destroy; cond_init
 *   -> G, then condattr_destroy. No fallback to another clock. A condattr_destroy error is ignored. Error: *c
 *   untouched.
 * cond_signal(c) / cond_broadcast(c) / cond_destroy(c): one seam call each (cond_signal, cond_broadcast,
 *   cond_destroy); G.
 * cond_wait_until(c, m, deadline_ms): c or m NULL -> E_ARG (no seam call). Then exactly ONE seam call:
 *   deadline_ms == PORTS_NO_DEADLINE: cond_wait(c, m).
 *   otherwise: cond_timedwait(c, m, sec, nsec) with sec = deadline_ms / 1000 and nsec = (deadline_ms % 1000) *
 *   1000000, as an ABSOLUTE time on CLOCK_MONOTONIC (the clock cond_init selected). The adapter reads no clock:
 *   an already-passed deadline is not detected by the adapter, it is simply the seam answering ETIMEDOUT (which
 *   pthread does after re-acquiring m, without waiting). The seam is responsible for re-acquiring m.
 *   Result: 0 -> OK (wake-up, spurious or not); EINTR -> OK; ETIMEDOUT -> E_TIMEOUT; otherwise G.
 *
 * ---- Priority ---------------------------------------------------------------------------------------------
 * thread_prio_apply(ask): ask == NULL -> E_ARG. By ask->kind (any other kind value -> E_ARG, no seam call):
 *   PORTS_OS_PRIO_FIFO: value outside 1..99 -> E_ARG (no seam call). Else rt_prio_get(&cur): error -> G (nothing
 *     else is called). cur is 0 when the thread is not under a real-time policy, else its priority 1..99. If
 *     cur > value the request would lower the priority: E_PERM, no further call. Otherwise rt_prio_set_fifo(value);
 *     error -> G (EPERM -> E_PERM). OK when it returns 0.
 *   PORTS_OS_PRIO_NICE: value outside -20..19 -> E_ARG (no seam call). Else nice_get(&cur): error -> G. If
 *     value > cur (a higher nice is a LOWER priority) -> E_PERM, no further call. If value == cur -> OK with no
 *     further call. Otherwise nice_set(value); error -> G (EPERM and EACCES -> E_PERM).
 *   PORTS_OS_PRIO_QOS_UI: E_UNSUPPORTED on this adapter, no seam call.
 * thread_nice(nice): one seam call nice_get(&cur); OK stores cur in *nice; an error maps by G and leaves *nice
 *   untouched.
 *
 * ---- Memory lock ------------------------------------------------------------------------------------------
 * mem_lock(): mlockall(MCL_CURRENT | MCL_FUTURE) (<sys/mman.h> values, passed as `flags`); on 0, then
 *   stack_prefault(OSAL_PREFAULT_BYTES) (which cannot fail), then OK. If mlockall fails the result is its
 *   mapping and stack_prefault is NOT called: ENOSYS, ENOTSUP, EOPNOTSUPP -> E_UNSUPPORTED; EPERM, EACCES,
 *   ENOMEM, EAGAIN -> E_PERM; anything else -> E_FAIL (this is NOT map G).
 */
#ifndef OSAL_OSAL_H
#define OSAL_OSAL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

/* Smallest usable thread stack (after alignment, before the record area), bytes. */
#define OSAL_STACK_MIN 16384u
/* Bytes at the top of the aligned stack that the adapter keeps for the thread record. */
#define OSAL_STACK_RESERVE 64u
/* Bytes of the calling thread's stack that mem_lock prefaults. */
#define OSAL_PREFAULT_BYTES 65536u
/* Size of the private slot a seam stores a thread id in, and of osal_attr_t. */
#define OSAL_TID_SIZE 16u
#define OSAL_ATTR_SIZE 128u

/* Scratch for pthread_attr_t / pthread_mutexattr_t / pthread_condattr_t, owned by the adapter. */
typedef struct osal_attr_t {
    _Alignas(16) unsigned char opaque_[OSAL_ATTR_SIZE];
} osal_attr_t;

typedef struct osal_nice {
    int32_t value;
} osal_nice;

typedef struct osal_sys_t {
    /* pthread_attr_init / pthread_attr_destroy */
    int (*attr_init)(void *ctx, void *attr);
    int (*attr_destroy)(void *ctx, void *attr);
    /* pthread_attr_setstack(attr, addr, size) */
    int (*attr_setstack)(void *ctx, void *attr, void *addr, size_t size);
    /* pthread_create(slot, attr, entry, arg); stores the thread id in the OSAL_TID_SIZE-byte `slot` */
    int (*thread_create)(void *ctx, void *slot, const void *attr, void *(*entry)(void *), void *arg);
    /* pthread_join(id stored in slot, NULL) */
    int (*thread_join)(void *ctx, void *slot);
    /* pthread_mutexattr_init / pthread_mutexattr_destroy / pthread_mutexattr_setprotocol(PTHREAD_PRIO_INHERIT) */
    int (*mutexattr_init)(void *ctx, void *attr);
    int (*mutexattr_destroy)(void *ctx, void *attr);
    int (*mutexattr_setprotocol_inherit)(void *ctx, void *attr);
    /* pthread_mutex_init(m, attr) (attr may be NULL), _lock, _unlock, _destroy */
    int (*mutex_init)(void *ctx, void *m, const void *attr);
    int (*mutex_lock)(void *ctx, void *m);
    int (*mutex_unlock)(void *ctx, void *m);
    int (*mutex_destroy)(void *ctx, void *m);
    /* pthread_condattr_init / pthread_condattr_destroy / pthread_condattr_setclock(CLOCK_MONOTONIC) */
    int (*condattr_init)(void *ctx, void *attr);
    int (*condattr_destroy)(void *ctx, void *attr);
    int (*condattr_setclock_monotonic)(void *ctx, void *attr);
    /* pthread_cond_init(c, attr), _wait(c, m), _timedwait(c, m, {sec, nsec}) with an absolute CLOCK_MONOTONIC
     * time, _signal, _broadcast, _destroy */
    int (*cond_init)(void *ctx, void *c, const void *attr);
    int (*cond_wait)(void *ctx, void *c, void *m);
    int (*cond_timedwait)(void *ctx, void *c, void *m, int64_t sec, int64_t nsec);
    int (*cond_signal)(void *ctx, void *c);
    int (*cond_broadcast)(void *ctx, void *c);
    int (*cond_destroy)(void *ctx, void *c);
    /* The calling thread's real-time priority (0 when not under SCHED_FIFO / SCHED_RR) and
     * sched_setscheduler / pthread_setschedparam to SCHED_FIFO at `prio`. */
    int (*rt_prio_get)(void *ctx, int *prio);
    int (*rt_prio_set_fifo)(void *ctx, int prio);
    /* getpriority / setpriority(PRIO_PROCESS, 0, ...) on the calling thread; returns 0 or the errno */
    int (*nice_get)(void *ctx, osal_nice *nice);
    int (*nice_set)(void *ctx, int nice);
    /* mlockall(flags) */
    int (*mlockall)(void *ctx, int flags);
    /* Touches `bytes` bytes of the calling thread's stack. Cannot fail. */
    void (*stack_prefault)(void *ctx, size_t bytes);
} osal_sys_t;

/* The real pthread / libc table. */
extern const osal_sys_t osal_sys_libc;

/* Caller-provided storage for a table over a seam. Treat the fields as opaque. */
typedef struct osal_t {
    const osal_sys_t *sys;
    void *sys_ctx;
} osal_t;

/* The real table (ctx == NULL, libc seam). Same pointer every call. */
const ports_osal_t *osal_port(void);

/* A table over `sys` / `sys_ctx`; `o` must outlive every use of the returned value. See "The port tables". */
ports_osal_t osal_port_over(osal_t *o, const osal_sys_t *sys, void *sys_ctx);

#endif
