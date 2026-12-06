/* Scripted fake ports_osal_t shared by the mbox tests (single-threaded; one fake per test process).
 *
 * Mutex model: one boolean "held". lock while held, unlock while not held, wait while not held, or any call with a
 * mutex/cond/ctx other than the ones created through this fake count as violations (FK_VIOL). cond_wait_until
 * releases the mutex, runs the scripted hook (playing "another thread": it may call mbox_post / mbox_close /
 * mbox_latest_publish, which lock and unlock through this very fake), re-acquires the mutex and returns the scripted
 * result, whatever it is. When the script runs out, a wait returns E_TIMEOUT and counts an overrun.
 * Hooks can also be attached to the n-th lock call (they run just BEFORE it is granted) or the n-th unlock call
 * (just AFTER the release), counted from the moment the hook is registered. Failures can be injected into the
 * n-th lock call and into mutex_init / cond_init. Watched memory (up to two regions of at most 256 bytes) must not
 * change between a lock being granted and the matching unlock: a change counts as a violation (copy under lock).
 * The thread / priority / mem_lock entries are never expected to be called: a call counts as a violation. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/ports/ports.h"

typedef void (*fk_hook_t)(void *arg);
enum { FK_LOCK, FK_UNLOCK, FK_WAIT, FK_SIGNAL, FK_BCAST, FK_MINIT, FK_CINIT, FK_MDESTROY, FK_CDESTROY, FK_VIOL,
       FK_OVERRUN, FK_NCOUNT, FK_TOTAL, FK_HELD };
#define FK_MAXSTEP 512u
#define FK_MAXHOOK 4u
#define FK_WMAX 256u

typedef struct step_t {
    ports_os_err_t rc;
    fk_hook_t hook;
    void *arg;
} step_t;
typedef struct hook_t {
    unsigned what, nth;
    fk_hook_t hook;
    void *arg;
} hook_t;
typedef struct watch_t {
    const unsigned char *p;
    size_t n;
    unsigned char snap[FK_WMAX];
} watch_t;

static struct {
    bool held;
    unsigned cnt[FK_NCOUNT];
    ports_mutex_t *mu;
    ports_cond_t *cv;
    step_t step[FK_MAXSTEP];
    uint64_t dl[FK_MAXSTEP];
    unsigned nstep, next, ndl;
    unsigned fail_lock_at;
    bool fail_minit, fail_cinit, fail_wake;
    hook_t hk[FK_MAXHOOK];
    unsigned nhk;
    watch_t w[2];
    unsigned nw;
} g;

static int g_token;
static ports_osal_ops_t g_ops;
static ports_osal_t g_port, g_nulled_port;
static ports_osal_ops_t g_nulled_ops;

static void bad(void) {
    g.cnt[FK_VIOL]++;
}

static void run_hooks(unsigned what, unsigned n) {
    unsigned i;
    for (i = 0; i < g.nhk; i++) {
        hook_t h = g.hk[i];
        if (h.hook != NULL && h.what == what && h.nth == n) {
            g.hk[i].hook = NULL;
            h.hook(h.arg);
        }
    }
}

static void take_snapshots(void) {
    unsigned i;
    for (i = 0; i < g.nw; i++) {
        memcpy(g.w[i].snap, g.w[i].p, g.w[i].n);
    }
}

static void compare_snapshots(void) {
    unsigned i;
    for (i = 0; i < g.nw; i++) {
        if (memcmp(g.w[i].snap, g.w[i].p, g.w[i].n) != 0) {
            bad();
        }
    }
}

static ports_os_err_t f_minit(void *ctx, ports_mutex_t *m, bool pi, bool *inherited) {
    (void)pi;
    g.cnt[FK_MINIT]++;
    if (ctx != &g_token || m == NULL) {
        bad();
    }
    if (g.fail_minit) {
        return PORTS_OS_E_FAIL;
    }
    g.mu = m;
    if (inherited != NULL) {
        *inherited = false;
    }
    return PORTS_OS_OK;
}

static ports_os_err_t f_lock(void *ctx, ports_mutex_t *m) {
    unsigned n = ++g.cnt[FK_LOCK];
    if (ctx != &g_token || m != g.mu) {
        bad();
    }
    run_hooks(FK_LOCK, n);
    if (g.fail_lock_at != 0 && n == g.fail_lock_at) {
        return PORTS_OS_E_FAIL;
    }
    if (g.held) {
        bad();
    }
    g.held = true;
    take_snapshots();
    return PORTS_OS_OK;
}

static ports_os_err_t f_unlock(void *ctx, ports_mutex_t *m) {
    unsigned n = ++g.cnt[FK_UNLOCK];
    if (ctx != &g_token || m != g.mu || !g.held) {
        bad();
    }
    compare_snapshots();
    g.held = false;
    run_hooks(FK_UNLOCK, n);
    return PORTS_OS_OK;
}

static ports_os_err_t f_mdestroy(void *ctx, ports_mutex_t *m) {
    g.cnt[FK_MDESTROY]++;
    if (ctx != &g_token || m != g.mu || g.held) {
        bad();
    }
    return PORTS_OS_OK;
}

static ports_os_err_t f_cinit(void *ctx, ports_cond_t *c) {
    g.cnt[FK_CINIT]++;
    if (ctx != &g_token || c == NULL) {
        bad();
    }
    if (g.fail_cinit) {
        return PORTS_OS_E_FAIL;
    }
    g.cv = c;
    return PORTS_OS_OK;
}

static ports_os_err_t f_wait(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline) {
    step_t s = {PORTS_OS_E_TIMEOUT, NULL, NULL};
    g.cnt[FK_WAIT]++;
    if (ctx != &g_token || c != g.cv || m != g.mu || !g.held) {
        bad();
    }
    if (g.ndl < FK_MAXSTEP) {
        g.dl[g.ndl++] = deadline;
    }
    if (g.next < g.nstep) {
        s = g.step[g.next++];
    } else {
        g.cnt[FK_OVERRUN]++;
    }
    g.held = false;
    if (s.hook != NULL) {
        s.hook(s.arg);
    }
    if (g.held) {
        bad();
    }
    g.held = true;
    return s.rc;
}

static ports_os_err_t f_wake(void *ctx, ports_cond_t *c, unsigned which) {
    g.cnt[which]++;
    if (ctx != &g_token || c != g.cv) {
        bad();
    }
    return g.fail_wake ? PORTS_OS_E_FAIL : PORTS_OS_OK;
}

static ports_os_err_t f_signal(void *ctx, ports_cond_t *c) {
    return f_wake(ctx, c, FK_SIGNAL);
}

static ports_os_err_t f_bcast(void *ctx, ports_cond_t *c) {
    return f_wake(ctx, c, FK_BCAST);
}

static ports_os_err_t f_cdestroy(void *ctx, ports_cond_t *c) {
    g.cnt[FK_CDESTROY]++;
    if (ctx != &g_token || c != g.cv) {
        bad();
    }
    return PORTS_OS_OK;
}

static ports_os_err_t f_tstart(void *ctx, ports_thread_t *t, void *st, size_t sz, ports_thread_fn_t fn, void *arg) {
    (void)ctx, (void)t, (void)st, (void)sz, (void)fn, (void)arg;
    bad();
    return PORTS_OS_E_UNSUPPORTED;
}

static ports_os_err_t f_tjoin(void *ctx, ports_thread_t *t) {
    (void)ctx, (void)t;
    bad();
    return PORTS_OS_E_UNSUPPORTED;
}

static ports_os_err_t f_prio(void *ctx, const ports_os_prio_ask_t *ask) {
    (void)ctx, (void)ask;
    bad();
    return PORTS_OS_E_UNSUPPORTED;
}

static ports_os_err_t f_nice(void *ctx, int32_t *nice) {
    (void)ctx, (void)nice;
    bad();
    return PORTS_OS_E_UNSUPPORTED;
}

static ports_os_err_t f_memlock(void *ctx) {
    (void)ctx;
    bad();
    return PORTS_OS_E_UNSUPPORTED;
}

const ports_osal_t *fk_reset(void) {
    memset(&g, 0, sizeof g);
    g_ops = (ports_osal_ops_t){f_tstart, f_tjoin, f_prio, f_nice, f_minit, f_lock, f_unlock, f_mdestroy,
                               f_cinit, f_wait, f_signal, f_bcast, f_cdestroy, f_memlock};
    g_port.ops = &g_ops;
    g_port.ctx = &g_token;
    return &g_port;
}

/* entry: 0 mutex_init, 1 mutex_lock, 2 mutex_unlock, 3 mutex_destroy, 4 cond_init, 5 cond_wait_until,
 * 6 cond_signal, 7 cond_broadcast, 8 cond_destroy. Returns a port whose table has that entry NULL. */
const ports_osal_t *fk_port_nulled(unsigned entry) {
    g_nulled_ops = g_ops;
    switch (entry) {
    case 0: g_nulled_ops.mutex_init = NULL; break;
    case 1: g_nulled_ops.mutex_lock = NULL; break;
    case 2: g_nulled_ops.mutex_unlock = NULL; break;
    case 3: g_nulled_ops.mutex_destroy = NULL; break;
    case 4: g_nulled_ops.cond_init = NULL; break;
    case 5: g_nulled_ops.cond_wait_until = NULL; break;
    case 6: g_nulled_ops.cond_signal = NULL; break;
    case 7: g_nulled_ops.cond_broadcast = NULL; break;
    default: g_nulled_ops.cond_destroy = NULL; break;
    }
    g_nulled_port.ops = &g_nulled_ops;
    g_nulled_port.ctx = &g_token;
    return &g_nulled_port;
}

unsigned fk_n(unsigned what) {
    unsigned i, total = 0;
    if (what == FK_HELD) {
        return g.held ? 1u : 0u;
    }
    if (what == FK_TOTAL) {
        for (i = 0; i < FK_VIOL; i++) {
            total += g.cnt[i];
        }
        return total;
    }
    return what < FK_NCOUNT ? g.cnt[what] : 0u;
}

void fk_wait_step(ports_os_err_t rc, fk_hook_t hook, void *arg) {
    if (g.nstep < FK_MAXSTEP) {
        g.step[g.nstep].rc = rc;
        g.step[g.nstep].hook = hook;
        g.step[g.nstep].arg = arg;
        g.nstep++;
    }
}

uint64_t fk_wait_deadline(unsigned i) {
    return i < g.ndl ? g.dl[i] : UINT64_MAX - 12345u;
}

void fk_fail_lock(unsigned nth) {
    g.fail_lock_at = g.cnt[FK_LOCK] + nth;
}

void fk_fail_init(bool mutex, bool cond) {
    g.fail_minit = mutex;
    g.fail_cinit = cond;
}

/* Makes cond_signal and cond_broadcast fail (they still count as calls). */
void fk_fail_wake(bool on) {
    g.fail_wake = on;
}

void fk_hook_at(unsigned what, unsigned nth, fk_hook_t hook, void *arg) {
    if (g.nhk < FK_MAXHOOK && (what == FK_LOCK || what == FK_UNLOCK)) {
        g.hk[g.nhk].what = what;
        g.hk[g.nhk].nth = g.cnt[what] + nth;
        g.hk[g.nhk].hook = hook;
        g.hk[g.nhk].arg = arg;
        g.nhk++;
    }
}

void fk_watch(const void *p, size_t n) {
    if (g.nw < 2 && n <= FK_WMAX) {
        g.w[g.nw].p = (const unsigned char *)p;
        g.w[g.nw].n = n;
        g.nw++;
    } else {
        bad();
    }
}
