/* simhost core: init, tasks, scheduling rule, run loops, accessors. */
#include "lib/sim/simhost/src/internal.h"

_Static_assert(sizeof(sh_t) <= sizeof(simhost_t), "host state fits simhost_t");
_Static_assert(_Alignof(sh_t) <= _Alignof(simhost_t), "host state alignment");
_Static_assert(sizeof(sh_slot_t) <= sizeof(simhost_slot_t), "slot state fits simhost_slot_t");
_Static_assert(_Alignof(sh_slot_t) <= _Alignof(simhost_slot_t), "slot state alignment");

sh_t *sh_get(simhost_t *h) {
    sh_t *s = (sh_t *)h;
    return h != NULL && s->mark == sh_tag(SH_HOST) ? s : NULL;
}

const sh_t *sh_get_c(const simhost_t *h) {
    const sh_t *s = (const sh_t *)h;
    return h != NULL && s->mark == sh_tag(SH_HOST) ? s : NULL;
}

uint64_t sh_now(const sh_t *s) {
    ports_clock_t p = simclock_port(s->clock);
    return p.ops->now_ms(p.ctx);
}

uint64_t sh_min(uint64_t a, uint64_t b) { return a < b ? a : b; }
uint64_t sh_max(uint64_t a, uint64_t b) { return a > b ? a : b; }

bool sh_next_wake(const sh_t *s, uint64_t *at) {
    uint16_t id;
    return dset_next(&s->set, &id, at);
}

/* Tasks that exist (also while running or finished). */
bool sh_known(const sh_t *s, uint16_t id) { return id < s->cap && s->slots[id].used; }

/* Existing, not running, not finished. */
static bool live(const sh_t *s, uint16_t id) {
    return sh_known(s, id) && !s->slots[id].running && !s->slots[id].finished;
}

/* The wake time of a live task (SIMHOST_SLEEP when it is not armed). */
static uint64_t wake_of(const sh_t *s, uint16_t id) {
    uint64_t at;
    if (!dset_armed(&s->set, id, &at)) {
        at = SIMHOST_SLEEP;
    }
    return at;
}

bool sh_register(sh_t *s, const sh_slot_t *proto, uint64_t at, uint16_t *id) {
    uint16_t i = 0;
    while (i < s->cap && s->slots[i].used) {
        i++;
    }
    if (i == s->cap) {
        return false;
    }
    s->slots[i] = *proto;
    s->slots[i].used = true;
    (void)dset_arm(&s->set, i, at);
    *id = i;
    return true;
}

/* The tasks runnable at `now` are the armed ones with a wake time <= now (a running task is not armed).
 * Counts them; the want-th (0-based) is stored in *pick. */
static uint32_t due_scan(const sh_t *s, uint64_t now, uint32_t want, uint16_t *pick) {
    uint32_t n = 0;
    uint32_t i;
    uint64_t at;
    for (i = 0; i < s->cap; i++) {
        if (!dset_armed(&s->set, (uint16_t)i, &at) || at > now) {
            continue;
        }
        if (n == want) {
            *pick = (uint16_t)i;
        }
        n++;
    }
    return n;
}

static uint64_t fnv_le(uint64_t h, uint64_t v, unsigned n) {
    static const uint64_t prime = UINT64_C(0x100000001b3);
    unsigned i;
    for (i = 0; i < n; i++) {
        h ^= (uint8_t)(v >> (8u * i));
        h *= prime;
    }
    return h;
}

static void record(sh_t *s, uint16_t id, uint64_t now) {
    s->hash = fnv_le(fnv_le(s->hash, id, 2), now, 8);
    if (s->log_n < s->log_cap) {
        s->log[s->log_n].task = id;
        s->log[s->log_n].at = now;
        s->log_n++;
    }
    s->steps++;
}

static void run_task(sh_t *s, uint16_t id) {
    sh_slot_t *k = &s->slots[id];
    uint16_t prev = s->current;
    uint64_t now = sh_now(s);
    uint64_t r;
    (void)dset_cancel(&s->set, id);
    record(s, id, now);
    k->running = true;
    s->current = id;
    r = k->step(k->ctx, now);
    s->current = prev;
    k->running = false;
    if (!k->finished && r != 0 && r != SIMHOST_SLEEP) {
        (void)dset_arm(&s->set, id, sh_max(r, sh_now(s)));
    }
}

/* Rule 1: if some task is runnable now, runs one chosen at random. */
bool sh_step_due(sh_t *s) {
    uint64_t now = sh_now(s);
    uint16_t id = SIMHOST_NO_TASK;
    uint32_t n = due_scan(s, now, UINT32_MAX, &id);
    if (n == 0) {
        return false;
    }
    (void)due_scan(s, now, (uint32_t)simrng_below(&s->rng, n), &id);
    run_task(s, id);
    return true;
}

simhost_rc_t simhost_init(simhost_t *h, const simhost_cfg_t *cfg) {
    dset_t set;
    sh_t *s = (sh_t *)h;
    uint32_t i;
    if (h == NULL || cfg == NULL || cfg->clock == NULL || cfg->slots == NULL) {
        return SIMHOST_ARG;
    }
    if (!dset_init(&set, cfg->heap, cfg->pos, cfg->cap)) {
        return SIMHOST_ARG;
    }
    s->clock = cfg->clock;
    s->slots = (sh_slot_t *)cfg->slots;
    s->log = cfg->log;
    s->set = set;
    simrng_seed(&s->rng, cfg->seed);
    s->steps = 0;
    s->hash = UINT64_C(0xcbf29ce484222325);
    s->log_cap = cfg->log == NULL ? 0 : cfg->log_cap;
    s->log_n = 0;
    s->deadlocks = 0;
    s->lat_lo = 0;
    s->lat_hi = 0;
    s->cap = cfg->cap;
    s->current = SIMHOST_NO_TASK;
    for (i = 0; i < s->cap; i++) {
        s->slots[i].used = false;
    }
    s->mark = sh_tag(SH_HOST);
    return SIMHOST_OK;
}

simhost_rc_t simhost_add(simhost_t *h, const simhost_task_t *task, uint64_t start_ms, uint16_t *id) {
    sh_t *s = sh_get(h);
    sh_slot_t proto = { 0 };
    uint16_t got;
    if (s == NULL || task == NULL || task->step == NULL || task->name == NULL) {
        return SIMHOST_ARG;
    }
    proto.step = task->step;
    proto.ctx = task->ctx;
    proto.name = task->name;
    if (!sh_register(s, &proto, sh_max(start_ms, sh_now(s)), &got)) {
        return SIMHOST_FULL;
    }
    if (id != NULL) {
        *id = got;
    }
    return SIMHOST_OK;
}

simhost_rc_t simhost_wake(simhost_t *h, uint16_t id) {
    sh_t *s = sh_get(h);
    if (s == NULL || !live(s, id)) {
        return SIMHOST_ARG;
    }
    (void)dset_arm(&s->set, id, sh_min(wake_of(s, id), sh_now(s)));
    return SIMHOST_OK;
}

bool simhost_wake_time(const simhost_t *h, uint16_t id, uint64_t *at) {
    const sh_t *s = sh_get_c(h);
    if (s == NULL || !live(s, id)) {
        return false;
    }
    if (at != NULL) {
        *at = wake_of(s, id);
    }
    return true;
}

simhost_rc_t simhost_run_until(simhost_t *h, uint64_t t) {
    sh_t *s = sh_get(h);
    uint32_t before;
    uint64_t now, at;
    if (s == NULL) {
        return SIMHOST_ARG;
    }
    before = s->deadlocks;
    for (;;) {
        now = sh_now(s);
        if (now > t) {
            break;
        }
        if (sh_step_due(s)) {
            continue;
        }
        if (!sh_next_wake(s, &at) || at > t) {
            break;
        }
        simclock_advance(s->clock, at - now);
    }
    simclock_advance(s->clock, sh_max(t, now) - now);
    return s->deadlocks == before ? SIMHOST_OK : SIMHOST_DEADLOCK;
}

/* Rule 1, else rule 2 (advance to the earliest wake time) and rule 1. False: nothing has a finite wake time. */
static bool advance_and_step(sh_t *s) {
    uint64_t at;
    if (sh_step_due(s)) {
        return true;
    }
    if (!sh_next_wake(s, &at)) {
        return false;
    }
    simclock_advance(s->clock, at - sh_now(s));
    return sh_step_due(s);
}

simhost_rc_t simhost_run_steps(simhost_t *h, uint32_t n) {
    sh_t *s = sh_get(h);
    uint32_t before, i;
    bool idle = false;
    if (s == NULL) {
        return SIMHOST_ARG;
    }
    before = s->deadlocks;
    for (i = 0; i < n && !idle; i++) {
        idle = !advance_and_step(s);
    }
    if (s->deadlocks != before) {
        return SIMHOST_DEADLOCK;
    }
    return idle ? SIMHOST_IDLE : SIMHOST_OK;
}

simhost_rc_t simhost_set_wake_latency(simhost_t *h, uint32_t lo, uint32_t hi) {
    sh_t *s = sh_get(h);
    if (s == NULL || lo > hi) {
        return SIMHOST_ARG;
    }
    s->lat_lo = lo;
    s->lat_hi = hi;
    return SIMHOST_OK;
}

uint64_t simhost_steps(const simhost_t *h) {
    const sh_t *s = sh_get_c(h);
    return s == NULL ? 0 : s->steps;
}

uint64_t simhost_hash(const simhost_t *h) {
    const sh_t *s = sh_get_c(h);
    return s == NULL ? 0 : s->hash;
}

uint32_t simhost_log_count(const simhost_t *h) {
    const sh_t *s = sh_get_c(h);
    return s == NULL ? 0 : s->log_n;
}

uint32_t simhost_deadlocks(const simhost_t *h) {
    const sh_t *s = sh_get_c(h);
    return s == NULL ? 0 : s->deadlocks;
}

const char *simhost_task_name(const simhost_t *h, uint16_t id) {
    const sh_t *s = sh_get_c(h);
    return s != NULL && sh_known(s, id) ? s->slots[id].name : NULL;
}

uint16_t simhost_current(const simhost_t *h) {
    const sh_t *s = sh_get_c(h);
    return s == NULL ? SIMHOST_NO_TASK : s->current;
}
