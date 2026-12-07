/* The real pthread / libc seam table. The only file that calls pthread. */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>

#include "lib/io/osal/osal.h"

_Static_assert(sizeof(pthread_t) <= OSAL_TID_SIZE, "pthread_t fits the thread id slot");
_Static_assert(sizeof(pthread_attr_t) <= OSAL_ATTR_SIZE, "pthread_attr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_mutexattr_t) <= OSAL_ATTR_SIZE, "pthread_mutexattr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_condattr_t) <= OSAL_ATTR_SIZE, "pthread_condattr_t fits osal_attr_t");
_Static_assert(sizeof(pthread_mutex_t) <= PORTS_MUTEX_SIZE, "pthread_mutex_t fits ports_mutex_t");
_Static_assert(sizeof(pthread_cond_t) <= PORTS_COND_SIZE, "pthread_cond_t fits ports_cond_t");
_Static_assert(_Alignof(pthread_t) <= 16 && _Alignof(pthread_mutex_t) <= 16 && _Alignof(pthread_cond_t) <= 16 &&
                   _Alignof(pthread_attr_t) <= 16,
               "native types need no more than 16-byte alignment");

#define PAGE 4096u

static int s_attr_init(void *ctx, void *attr) { (void)ctx; return pthread_attr_init(attr); }
static int s_attr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_attr_destroy(attr); }
static int s_attr_setstack(void *ctx, void *attr, void *addr, size_t size) {
    (void)ctx;
    return pthread_attr_setstack(attr, addr, size);
}
static int s_thread_create(void *ctx, void *slot, const void *attr, void *(*entry)(void *), void *arg) {
    (void)ctx;
    return pthread_create(slot, attr, entry, arg);
}
static int s_thread_join(void *ctx, void *slot) {
    (void)ctx;
    return pthread_join(*(pthread_t *)slot, NULL);
}
static int s_mattr_init(void *ctx, void *attr) { (void)ctx; return pthread_mutexattr_init(attr); }
static int s_mattr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_mutexattr_destroy(attr); }
static int s_mattr_inherit(void *ctx, void *attr) {
    (void)ctx;
    return pthread_mutexattr_setprotocol(attr, PTHREAD_PRIO_INHERIT);
}
static int s_mutex_init(void *ctx, void *m, const void *attr) { (void)ctx; return pthread_mutex_init(m, attr); }
static int s_mutex_lock(void *ctx, void *m) { (void)ctx; return pthread_mutex_lock(m); }
static int s_mutex_unlock(void *ctx, void *m) { (void)ctx; return pthread_mutex_unlock(m); }
static int s_mutex_destroy(void *ctx, void *m) { (void)ctx; return pthread_mutex_destroy(m); }
static int s_cattr_init(void *ctx, void *attr) { (void)ctx; return pthread_condattr_init(attr); }
static int s_cattr_destroy(void *ctx, void *attr) { (void)ctx; return pthread_condattr_destroy(attr); }
static int s_cattr_clock(void *ctx, void *attr) {
    (void)ctx;
    return pthread_condattr_setclock(attr, CLOCK_MONOTONIC);
}
static int s_cond_init(void *ctx, void *c, const void *attr) { (void)ctx; return pthread_cond_init(c, attr); }
static int s_cond_wait(void *ctx, void *c, void *m) { (void)ctx; return pthread_cond_wait(c, m); }
static int s_cond_timedwait(void *ctx, void *c, void *m, int64_t sec, int64_t nsec) {
    (void)ctx;
    struct timespec ts;
    ts.tv_sec = (time_t)sec;
    ts.tv_nsec = (long)nsec;
    return pthread_cond_timedwait(c, m, &ts);
}
static int s_cond_signal(void *ctx, void *c) { (void)ctx; return pthread_cond_signal(c); }
static int s_cond_broadcast(void *ctx, void *c) { (void)ctx; return pthread_cond_broadcast(c); }
static int s_cond_destroy(void *ctx, void *c) { (void)ctx; return pthread_cond_destroy(c); }

static int s_rt_prio_get(void *ctx, int *prio) {
    (void)ctx;
    int policy;
    struct sched_param sp;
    int rc = pthread_getschedparam(pthread_self(), &policy, &sp);
    if (rc != 0) {
        return rc;
    }
    *prio = (policy == SCHED_FIFO || policy == SCHED_RR) ? sp.sched_priority : 0;
    return 0;
}

static int s_rt_prio_set_fifo(void *ctx, int prio) {
    (void)ctx;
    struct sched_param sp;
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

static int s_nice_get(void *ctx, osal_nice *nice) {
    (void)ctx;
    errno = 0;
    int v = getpriority(PRIO_PROCESS, 0);
    if (v == -1 && errno != 0) {
        return errno;
    }
    nice->value = v;
    return 0;
}

static int s_nice_set(void *ctx, int nice) {
    (void)ctx;
    return setpriority(PRIO_PROCESS, 0, nice) == 0 ? 0 : errno;
}

static int s_mlockall(void *ctx, int flags) {
    (void)ctx;
    return mlockall(flags) == 0 ? 0 : errno;
}

/* Writes one byte per page of the stack below the caller's frame, never past the thread's stack bottom. */
static void s_stack_prefault(void *ctx, size_t bytes) {
    (void)ctx;
    pthread_attr_t attr;
    void *bottom = NULL;
    size_t size = 0;
    volatile unsigned char here = 0;
    if (pthread_getattr_np(pthread_self(), &attr) != 0) {
        return;
    }
    (void)pthread_attr_getstack(&attr, &bottom, &size);
    (void)pthread_attr_destroy(&attr);
    uintptr_t top = (uintptr_t)&here - 1024u; /* below this frame and its callees' red zone */
    uintptr_t low = (uintptr_t)bottom + PAGE;
    if (top <= low) {
        return;
    }
    size_t room = (size_t)(top - low);
    size_t n = bytes < room ? bytes : room;
    for (size_t off = 0; off < n; off += PAGE) {
        *(volatile unsigned char *)(top - off) = 0;
    }
}

const osal_sys_t osal_sys_libc = {
    s_attr_init, s_attr_destroy, s_attr_setstack, s_thread_create, s_thread_join,
    s_mattr_init, s_mattr_destroy, s_mattr_inherit, s_mutex_init, s_mutex_lock, s_mutex_unlock, s_mutex_destroy,
    s_cattr_init, s_cattr_destroy, s_cattr_clock, s_cond_init, s_cond_wait, s_cond_timedwait, s_cond_signal,
    s_cond_broadcast, s_cond_destroy, s_rt_prio_get, s_rt_prio_set_fifo, s_nice_get, s_nice_set, s_mlockall,
    s_stack_prefault,
};
