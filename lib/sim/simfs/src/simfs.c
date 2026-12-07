/* simfs: an in-memory ports_kfs_t with a durability model and scripted faults (see simfs.h).
 *
 * Between two calls the visible state equals the durable state, so only one copy of the directory is kept. A call
 * walks its steps (a "plan"), counting each one and asking the armed faults about it; the effect of the call is
 * applied once, at the end, if (and only if) the durable state after the step where the call stopped has it. Every
 * rollback is therefore "do nothing", and a crash needs no state of its own.
 *
 * Storage layout: see lib/sim/simfs_tab (entry table, then data_cap bytes of packed contents). The state lives inside
 * the caller's simfs_t. */
#include <stdint.h>
#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simfs_tab/simfs_tab.h"

#define MAGIC 0x53494d46u
#define MAX_FILES 65535u
#define MODE_MASK 0777u
#define MODE_NEW 0600u

typedef struct fs_t {
    uint32_t magic;
    simtab_t tab;
    bool torn_on;
    uint64_t cap;
    uint64_t limit; /* min(cap, NO_SPACE fault's limit) */
    uint64_t steps;
    uint64_t fsyncs;
    uint64_t fsync_left; /* countdowns of the armed faults; 0 = disarmed */
    uint64_t rename_left;
    uint64_t crash_left;
    uint64_t torn_j;
    uint64_t die_left;
    bool dead;
} fs_t;

_Static_assert(sizeof(fs_t) <= SIMFS_STATE_SIZE, "simfs state fits the opaque block");
_Static_assert(_Alignof(fs_t) <= 16, "simfs state alignment");

typedef struct loc_t {
    fs_t *f;
    uint32_t i; /* index of `name`, or where it would be inserted */
    bool found;
} loc_t;

/* ---- state access -------------------------------------------------------------------------------------- */

static fs_t *lookup(void *p) {
    fs_t *f = p;
    return (f != NULL && f->magic == MAGIC) ? f : NULL;
}

static bool is_dead(void *ctx) {
    const fs_t *state = lookup(ctx);
    return state != NULL && state->dead;
}

static fs_t *lookup_alive(void *ctx) {
    fs_t *state = lookup(ctx);
    return (state != NULL && !state->dead) ? state : NULL;
}

/* The argument rules every name-taking call shares, then the lookup of the name. */
static ports_kfs_err_t locate(void *ctx, core_str_t name, const void *p, size_t n, loc_t *l) {
    ports_kfs_err_t e;
    if (is_dead(ctx)) {
        return PORTS_KFS_E_IO;
    }
    l->f = lookup(ctx);
    if (l->f == NULL || n > SIMFS_MAX_IO || (p == NULL && n > 0)) {
        return PORTS_KFS_E_ARG;
    }
    e = simtab_name_err(name);
    if (e != PORTS_KFS_OK) {
        return e;
    }
    l->i = simtab_first_ge(&l->f->tab, name);
    l->found = simtab_is_at(&l->f->tab, l->i, name);
    return PORTS_KFS_OK;
}

/* NO_SPACE: no free file slot for a new name, or used + n beyond the limit. */
static bool no_room(const fs_t *f, bool create, size_t n) {
    return (create && f->tab.count >= f->tab.nfiles) || simtab_used(&f->tab) + n > f->limit;
}

/* ---- steps and faults ----------------------------------------------------------------------------------- */

typedef enum { K_PLAIN, K_FSYNC, K_RENAME, K_END } kind_t;
typedef enum { V_OK, V_FAIL, V_CRASH } verdict_t;

static const kind_t k_replace[] = {K_PLAIN, K_FSYNC, K_RENAME, K_FSYNC, K_END};
static const kind_t k_append[] = {K_PLAIN, K_FSYNC, K_END};
static const kind_t k_create[] = {K_PLAIN, K_FSYNC, K_FSYNC, K_END};
static const kind_t k_remove[] = {K_PLAIN, K_FSYNC, K_END};

/* Counts down an armed fault; true when this is the step it fires on (it is then disarmed). */
static bool tick(uint64_t *left) {
    if (*left == 0) {
        return false;
    }
    *left -= 1u;
    return *left == 0;
}

static bool died(fs_t *state) {
    if (tick(&state->die_left)) {
        state->dead = true;
    }
    return state->dead;
}

static verdict_t step(fs_t *f, kind_t k) {
    bool fail = false;
    bool crash;
    f->steps++;
    if (k == K_FSYNC) {
        f->fsyncs++;
        fail = tick(&f->fsync_left);
    }
    if (k == K_RENAME) {
        fail = tick(&f->rename_left);
    }
    crash = tick(&f->crash_left);
    crash = died(f) || crash;
    if (fail) {
        return V_FAIL;
    }
    return crash ? V_CRASH : V_OK;
}

/* Walks the plan. *apply: the effect of the call is durable (OK, or a crash after the last step); a failed step
 * rolls everything back. The last step of every plan is the one that makes the effect durable. */
static ports_kfs_err_t run(fs_t *f, const kind_t *plan, bool *apply) {
    uint32_t i;
    for (i = 0; plan[i] != K_END; i++) {
        verdict_t v = step(f, plan[i]);
        if (v == V_FAIL) {
            *apply = false;
            return PORTS_KFS_E_IO;
        }
        if (v == V_CRASH) {
            *apply = plan[i + 1u] == K_END;
            return PORTS_KFS_E_IO;
        }
    }
    *apply = true;
    return PORTS_KFS_OK;
}

static void disarm(fs_t *f) {
    f->limit = f->cap;
    f->fsync_left = 0;
    f->rename_left = 0;
    f->crash_left = 0;
    f->die_left = 0;
    f->torn_on = false;
}

static bool arm_count(uint64_t *left, uint64_t k) {
    if (k == 0) {
        return false;
    }
    *left = k;
    return true;
}

static bool arm_die(fs_t *state, const simfs_fault_t *fault) {
    return fault->kind == SIMFS_FAULT_DIE && arm_count(&state->die_left, fault->arg);
}

/* ---- the kfs table -------------------------------------------------------------------------------------- */

static ports_kfs_err_t kfs_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *n) {
    loc_t l;
    const simtab_ent_t *e;
    ports_kfs_err_t r;
    if (is_dead(ctx)) {
        return PORTS_KFS_E_IO;
    }
    if (n == NULL) {
        return PORTS_KFS_E_ARG;
    }
    r = locate(ctx, name, buf, cap, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (!l.found) {
        return PORTS_KFS_E_NOT_FOUND;
    }
    e = &l.f->tab.ents[l.i];
    *n = e->size;
    if (e->size > cap) {
        return PORTS_KFS_E_TOO_BIG;
    }
    if (buf != NULL) {
        memcpy(buf, l.f->tab.data + simtab_off(&l.f->tab, l.i), e->size);
    }
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_replace(void *ctx, core_str_t name, const void *p, size_t n, uint16_t mode) {
    loc_t l;
    bool apply;
    ports_kfs_err_t r = locate(ctx, name, p, n, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (no_room(l.f, !l.found, n)) {
        return PORTS_KFS_E_NO_SPACE;
    }
    r = run(l.f, k_replace, &apply);
    if (apply) {
        if (!l.found) {
            simtab_insert(&l.f->tab, l.i, name);
        }
        simtab_set_data(&l.f->tab, l.i, 0, p, n);
        l.f->tab.ents[l.i].mode = mode & MODE_MASK;
    }
    return r;
}

static void append_apply(const loc_t *l, core_str_t name, const void *p, size_t n) {
    if (!l->found) {
        simtab_insert(&l->f->tab, l->i, name);
        l->f->tab.ents[l->i].mode = MODE_NEW;
    }
    simtab_set_data(&l->f->tab, l->i, l->f->tab.ents[l->i].size, p, n);
}

/* The TORN_APPEND fault: one step, only p[0..j) arrives (visible and durable), and the call fails. */
static ports_kfs_err_t torn_append(const loc_t *l, core_str_t name, const void *p) {
    size_t j = (size_t)l->f->torn_j;
    l->f->torn_on = false;
    (void)step(l->f, K_PLAIN);
    append_apply(l, name, p, j);
    return PORTS_KFS_E_IO;
}

static ports_kfs_err_t kfs_append(void *ctx, core_str_t name, const void *p, size_t n) {
    loc_t l;
    bool apply;
    ports_kfs_err_t r = locate(ctx, name, p, n, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (l.found && n == 0) {
        return PORTS_KFS_OK;
    }
    if (no_room(l.f, !l.found, n)) {
        return PORTS_KFS_E_NO_SPACE;
    }
    if (l.f->torn_on && n > l.f->torn_j) {
        return torn_append(&l, name, p);
    }
    r = run(l.f, l.found ? k_append : k_create, &apply);
    if (apply) {
        append_apply(&l, name, p, n);
    }
    return r;
}

static bool list_args_bad(const fs_t *f, core_str_t after, const ports_kfs_dirent_t *out, uint32_t cap,
                          const uint32_t *n, const bool *more) {
    return f == NULL || out == NULL || n == NULL || more == NULL || cap == 0 || simtab_str_bad(after);
}

static void fill_dirent(ports_kfs_dirent_t *d, const simtab_ent_t *e) {
    memcpy(d->name, e->name, e->len);
    d->name[e->len] = 0;
    d->name_len = e->len;
    d->size = e->size;
}

static ports_kfs_err_t kfs_list(void *ctx, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                                bool *more) {
    const fs_t *f = lookup(ctx);
    uint32_t i;
    uint32_t k = 0;
    if (is_dead(ctx)) {
        return PORTS_KFS_E_IO;
    }
    if (list_args_bad(f, after, out, cap, n, more)) {
        return PORTS_KFS_E_ARG;
    }
    i = simtab_first_ge(&f->tab, after);
    if (simtab_is_at(&f->tab, i, after)) {
        i++;
    }
    for (; i < f->tab.count && k < cap; i++) {
        fill_dirent(&out[k], &f->tab.ents[i]);
        k++;
    }
    *n = k;
    *more = i < f->tab.count;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_remove(void *ctx, core_str_t name) {
    loc_t l;
    bool apply;
    ports_kfs_err_t r = locate(ctx, name, NULL, 0, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (!l.found) {
        return PORTS_KFS_E_NOT_FOUND;
    }
    r = run(l.f, k_remove, &apply);
    if (apply) {
        simtab_erase(&l.f->tab, l.i);
    }
    return r;
}

static ports_kfs_err_t kfs_free(void *ctx, uint64_t *out) {
    const fs_t *f = lookup(ctx);
    uint64_t used;
    if (is_dead(ctx)) {
        return PORTS_KFS_E_IO;
    }
    if (f == NULL || out == NULL) {
        return PORTS_KFS_E_ARG;
    }
    used = simtab_used(&f->tab);
    *out = used < f->limit ? f->limit - used : 0;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n) {
    loc_t l;
    const simtab_ent_t *e;
    size_t got = 0;
    ports_kfs_err_t r;
    if (is_dead(ctx)) {
        return PORTS_KFS_E_IO;
    }
    if (n == NULL) {
        return PORTS_KFS_E_ARG;
    }
    r = locate(ctx, name, buf, cap, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (!l.found) {
        return PORTS_KFS_E_NOT_FOUND;
    }
    e = &l.f->tab.ents[l.i];
    if (offset < e->size) {
        got = e->size - (size_t)offset;
        got = got < cap ? got : cap;
    }
    if (got > 0) {
        memcpy(buf, l.f->tab.data + simtab_off(&l.f->tab, l.i) + (size_t)offset, got);
    }
    *n = got;
    return PORTS_KFS_OK;
}

static ports_kfs_err_t kfs_truncate(void *ctx, core_str_t name, uint64_t size) {
    loc_t l;
    bool apply;
    ports_kfs_err_t r = locate(ctx, name, NULL, 0, &l);
    if (r != PORTS_KFS_OK) {
        return r;
    }
    if (!l.found) {
        return PORTS_KFS_E_NOT_FOUND;
    }
    if (size > l.f->tab.ents[l.i].size) {
        return PORTS_KFS_E_ARG;
    }
    r = run(l.f, k_append, &apply);
    if (apply) {
        simtab_set_data(&l.f->tab, l.i, (size_t)size, NULL, 0);
    }
    return r;
}

static const ports_kfs_ops_t k_ops = {kfs_read_all, kfs_read_at, kfs_truncate, kfs_replace,
                                      kfs_append,   kfs_list,    kfs_remove,   kfs_free};

/* ---- the public functions ------------------------------------------------------------------------------- */

size_t simfs_storage_bytes(uint32_t nfiles, size_t data_cap) {
    if (nfiles == 0 || nfiles > MAX_FILES || data_cap > SIMFS_MAX_IO) {
        return 0;
    }
    return (size_t)nfiles * sizeof(simtab_ent_t) + data_cap;
}

bool simfs_init(simfs_t *fs, void *storage, size_t bytes, uint32_t nfiles, size_t data_cap) {
    size_t need = simfs_storage_bytes(nfiles, data_cap);
    fs_t *f;
    if (fs == NULL || storage == NULL || need == 0 || bytes < need || (uintptr_t)storage % 16u != 0) {
        return false;
    }
    f = (void *)fs;
    memset(f, 0, sizeof *f);
    f->magic = MAGIC;
    simtab_init(&f->tab, storage, nfiles);
    f->cap = data_cap;
    disarm(f);
    return true;
}

ports_kfs_t simfs_port(simfs_t *fs) {
    ports_kfs_t p = {&k_ops, fs};
    return p;
}

ports_kfs_err_t simfs_read_all(simfs_t *fs, core_str_t name, const simfs_read *read) {
    if (read == NULL) return PORTS_KFS_E_ARG;
    return kfs_read_all(fs, name, read->buffer, read->capacity, read->bytes);
}

ports_kfs_err_t simfs_append_sync(simfs_t *fs, core_str_t name, const void *bytes, size_t count) {
    return kfs_append(fs, name, bytes, count);
}

ports_kfs_err_t simfs_truncate(simfs_t *fs, core_str_t name, uint64_t size) {
    return kfs_truncate(fs, name, size);
}

ports_kfs_err_t simfs_remove(simfs_t *fs, core_str_t name) {
    return kfs_remove(fs, name);
}

ports_kfs_err_t simfs_free_bytes(simfs_t *fs, uint64_t *free_bytes) {
    return kfs_free(fs, free_bytes);
}

bool simfs_fault(simfs_t *fs, const simfs_fault_t *a) {
    fs_t *f = lookup_alive(fs);
    if (f == NULL || a == NULL) {
        return false;
    }
    switch (a->kind) {
    case SIMFS_FAULT_NONE:
        disarm(f);
        return true;
    case SIMFS_FAULT_NO_SPACE:
        f->limit = a->arg < f->cap ? a->arg : f->cap;
        return true;
    case SIMFS_FAULT_FSYNC_IO:
        return arm_count(&f->fsync_left, a->arg);
    case SIMFS_FAULT_RENAME_IO:
        return arm_count(&f->rename_left, a->arg);
    case SIMFS_FAULT_TORN_APPEND:
        f->torn_on = true;
        f->torn_j = a->arg;
        return true;
    case SIMFS_FAULT_CRASH:
        return arm_count(&f->crash_left, a->arg);
    default:
        return arm_die(f, a);
    }
}

bool simfs_revive(simfs_t *fs) {
    fs_t *state = lookup(fs);
    if (state == NULL) {
        return false;
    }
    state->dead = false;
    disarm(state);
    return true;
}

uint64_t simfs_steps(const simfs_t *fs) {
    const fs_t *f = (const void *)fs;
    return f == NULL ? 0 : f->steps;
}

uint64_t simfs_fsyncs(const simfs_t *fs) {
    const fs_t *f = (const void *)fs;
    return f == NULL ? 0 : f->fsyncs;
}

bool simfs_mode(const simfs_t *fs, core_str_t name, uint16_t *mode) {
    const fs_t *f = (const void *)fs;
    uint32_t i;
    if (f == NULL || mode == NULL || simtab_name_err(name) != PORTS_KFS_OK) {
        return false;
    }
    i = simtab_first_ge(&f->tab, name);
    if (!simtab_is_at(&f->tab, i, name)) {
        return false;
    }
    *mode = f->tab.ents[i].mode;
    return true;
}
