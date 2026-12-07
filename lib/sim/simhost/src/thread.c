/* simhost cooperative threads and priorities. */
#include "lib/sim/simhost/src/internal.h"

typedef struct th_t {
    const void *mark;
    uint16_t id;
} th_t;

_Static_assert(sizeof(th_t) <= sizeof(ports_thread_t) && _Alignof(th_t) <= _Alignof(ports_thread_t), "thread overlay");

ports_os_err_t sh_mem_lock(void *ctx) {
    (void)ctx;
    return PORTS_OS_OK;
}

static th_t *th_of(ports_thread_t *t) {
    th_t *x = (th_t *)t;
    return t != NULL && x->mark == sh_tag(SH_THREAD) ? x : NULL;
}

/* The only step of a thread task: runs the body to completion, then the thread is finished. */
static uint64_t thread_step(void *ctx, uint64_t now) {
    sh_slot_t *k = ctx;
    (void)now;
    k->tfn(k->targ);
    k->finished = true;
    return SIMHOST_SLEEP;
}

ports_os_err_t sh_thread_start(void *ctx, ports_thread_t *t, void *stack, size_t size, ports_thread_fn_t fn, void *arg) {
    sh_t *s = ctx;
    sh_slot_t proto = { 0 };
    uint16_t id;
    if (t == NULL || fn == NULL) {
        return PORTS_OS_E_ARG;
    }
    if (stack == NULL || size == 0) {
        return PORTS_OS_E_STACK;
    }
    proto.step = thread_step;
    proto.name = "thread";
    proto.tfn = fn;
    proto.targ = arg;
    proto.is_thread = true;
    if (!sh_register(s, &proto, sh_now(s), &id)) {
        return PORTS_OS_E_RESOURCE;
    }
    s->slots[id].ctx = &s->slots[id];
    ((th_t *)t)->mark = sh_tag(SH_THREAD);
    ((th_t *)t)->id = id;
    return PORTS_OS_OK;
}

ports_os_err_t sh_thread_join(void *ctx, ports_thread_t *t) {
    sh_t *s = ctx;
    th_t *x = th_of(t);
    sh_waiter_t w = { .join_id = SIMHOST_NO_TASK };
    if (x == NULL || x->id == s->current) {
        return PORTS_OS_E_ARG;
    }
    w.join_id = x->id;
    if (sh_wait(s, &w) != SH_W_DONE) {
        return PORTS_OS_E_FAIL;
    }
    s->slots[x->id].used = false;
    x->mark = NULL;
    return PORTS_OS_OK;
}

bool simhost_thread_task(const simhost_t *h, const ports_thread_t *t, uint16_t *id) {
    const sh_t *s = sh_get_c(h);
    const th_t *x = (const th_t *)t;
    if (s == NULL || t == NULL || x->mark != sh_tag(SH_THREAD)) {
        return false;
    }
    *id = x->id;
    return true;
}

bool simhost_prio(const simhost_t *h, uint16_t id, ports_os_prio_ask_t *ask) {
    const sh_t *s = sh_get_c(h);
    if (s == NULL || !sh_known(s, id) || !s->slots[id].has_ask) {
        return false;
    }
    *ask = s->slots[id].ask;
    return true;
}

static ports_os_err_t prio_check(const sh_slot_t *k, const ports_os_prio_ask_t *ask) {
    switch (ask->kind) {
    case PORTS_OS_PRIO_FIFO:
        if (ask->value < 1) {
            return PORTS_OS_E_ARG;
        }
        return ask->value < k->fifo_last ? PORTS_OS_E_PERM : PORTS_OS_OK;
    case PORTS_OS_PRIO_NICE:
        if (ask->value < -20 || ask->value > 19) {
            return PORTS_OS_E_ARG;
        }
        return ask->value > k->nice ? PORTS_OS_E_PERM : PORTS_OS_OK;
    case PORTS_OS_PRIO_QOS_UI:
        return PORTS_OS_OK;
    default:
        return PORTS_OS_E_ARG;
    }
}

ports_os_err_t sh_prio_apply(void *ctx, const ports_os_prio_ask_t *ask) {
    sh_t *s = ctx;
    sh_slot_t *k;
    ports_os_err_t rc;
    if (ask == NULL) {
        return PORTS_OS_E_ARG;
    }
    if (s->current == SIMHOST_NO_TASK) {
        return PORTS_OS_E_UNSUPPORTED;
    }
    k = &s->slots[s->current];
    rc = prio_check(k, ask);
    if (rc != PORTS_OS_OK) {
        return rc;
    }
    if (ask->kind == PORTS_OS_PRIO_FIFO) {
        k->fifo_last = ask->value;
    } else if (ask->kind == PORTS_OS_PRIO_NICE) {
        k->nice = ask->value;
    }
    k->ask = *ask;
    k->has_ask = true;
    return PORTS_OS_OK;
}

ports_os_err_t sh_thread_nice(void *ctx, int32_t *nice) {
    const sh_t *s = ctx;
    if (nice == NULL) {
        return PORTS_OS_E_ARG;
    }
    if (s->current == SIMHOST_NO_TASK) {
        return PORTS_OS_E_UNSUPPORTED;
    }
    *nice = s->slots[s->current].nice;
    return PORTS_OS_OK;
}
