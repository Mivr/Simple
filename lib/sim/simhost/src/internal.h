/* lib/sim/simhost/src/internal.h: private types and helpers shared by the simhost sources. Not a public header. */
#ifndef SIMHOST_INTERNAL_H
#define SIMHOST_INTERNAL_H

#include "lib/sim/simhost/simhost.h"

typedef enum sh_kind_t { SH_HOST = 0, SH_MUTEX, SH_COND, SH_THREAD } sh_kind_t;

/* One task slot (overlays simhost_slot_t). */
typedef struct sh_slot_t {
    simhost_step_fn step;
    void *ctx;
    const char *name;
    ports_thread_fn_t tfn; /* threads only */
    void *targ;            /* threads only */
    ports_os_prio_ask_t ask;
    int32_t fifo_last;     /* last accepted FIFO value, 1 until set */
    int32_t nice;          /* current nice, 0 until set */
    bool used, running, finished, is_thread, has_ask;
} sh_slot_t;

/* The host (overlays simhost_t). */
typedef struct sh_t {
    const void *mark;
    simclock_t *clock;
    sh_slot_t *slots;
    simhost_log_entry_t *log;
    dset_t set;
    simrng_t rng;
    uint64_t steps, hash;
    uint32_t log_cap, log_n, deadlocks, lat_lo, lat_hi;
    uint16_t cap, current;
} sh_t;

/* A parked wait (cond) or a join, living on the C stack of the waiting call. */
typedef struct sh_waiter {
    struct sh_waiter *next;
    uint64_t wake_at, deadline;
    uint16_t join_id; /* SIMHOST_NO_TASK for a cond wait */
    bool signalled;
} sh_waiter_t;

typedef enum sh_wait_t { SH_W_DONE, SH_W_TIMEOUT, SH_W_DEADLOCK } sh_wait_t;

/* host.c */
const void *sh_tag(sh_kind_t kind);
sh_t *sh_get(simhost_t *h);
const sh_t *sh_get_c(const simhost_t *h);
uint64_t sh_now(const sh_t *s);
uint64_t sh_min(uint64_t a, uint64_t b);
uint64_t sh_max(uint64_t a, uint64_t b);
bool sh_next_wake(const sh_t *s, uint64_t *at);
bool sh_step_due(sh_t *s);
bool sh_known(const sh_t *s, uint16_t id);
bool sh_register(sh_t *s, const sh_slot_t *proto, uint64_t at, uint16_t *id);

/* wait.c */
sh_wait_t sh_wait(sh_t *s, sh_waiter_t *w);

/* osal.c */
ports_os_err_t sh_thread_start(void *ctx, ports_thread_t *t, void *stack, size_t size, ports_thread_fn_t fn, void *arg);
ports_os_err_t sh_thread_join(void *ctx, ports_thread_t *t);
ports_os_err_t sh_prio_apply(void *ctx, const ports_os_prio_ask_t *ask);
ports_os_err_t sh_thread_nice(void *ctx, int32_t *nice);
ports_os_err_t sh_mutex_init(void *ctx, ports_mutex_t *m, bool pi, bool *inherited);
ports_os_err_t sh_mutex_lock(void *ctx, ports_mutex_t *m);
ports_os_err_t sh_mutex_unlock(void *ctx, ports_mutex_t *m);
ports_os_err_t sh_mutex_destroy(void *ctx, ports_mutex_t *m);
ports_os_err_t sh_cond_init(void *ctx, ports_cond_t *c);
ports_os_err_t sh_cond_wait(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline);
ports_os_err_t sh_cond_signal(void *ctx, ports_cond_t *c);
ports_os_err_t sh_cond_broadcast(void *ctx, ports_cond_t *c);
ports_os_err_t sh_cond_destroy(void *ctx, ports_cond_t *c);
ports_os_err_t sh_mem_lock(void *ctx);

#endif
