#include "systems/club/base/hub/src/hub_internal.h"

static bool list_ok(const void *list, size_t n) {
    return list != NULL || n == 0;
}

static bool fold_ok(const club_fold_t *f) {
    return f->fn != NULL && f->name != NULL && list_ok(f->in, f->n_in);
}

static bool reactor_ok(const club_reactor_t *r) {
    return r->fn != NULL && r->name != NULL && list_ok(r->in, r->n_in) && list_ok(r->reads, r->n_reads) &&
           list_ok(r->emits, r->n_emits);
}

static bool module_ok(const club_module_t *m) {
    size_t i;
    if (m == NULL || !list_ok(m->types, m->n_types)) return false;
    if (!list_ok(m->folds, m->n_folds) || !list_ok(m->reactors, m->n_reactors)) return false;
    for (i = 0; i < m->n_folds; i++) {
        if (!fold_ok(&m->folds[i])) return false;
    }
    for (i = 0; i < m->n_reactors; i++) {
        if (!reactor_ok(&m->reactors[i])) return false;
    }
    return true;
}

hub_rc_t hub_check_shape(const club_module_t *const *modules, size_t n, uint16_t *module) {
    size_t i;
    *module = HUB_NO_MODULE;
    if ((modules == NULL && n > 0) || n > HUB_MAX_MODULES) return HUB_E_ARG;
    for (i = 0; i < n; i++) {
        if (!module_ok(modules[i])) {
            *module = (uint16_t)i;
            return HUB_E_ARG;
        }
    }
    return HUB_OK;
}

bool hub_lists(const uint16_t *list, size_t n, uint16_t id) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (list[i] == id) return true;
    }
    return false;
}

static bool root_type(uint16_t id) {
    return id >= CLUB_BASE_ROOT && id <= CLUB_BASE_ROOT + 0xFF;
}

static bool root_slice(uint8_t slice) {
    return slice >= CLUB_SLICE_ROOT && slice < CLUB_SLICE_IDS;
}

static bool emits_root(const club_reactor_t *r) {
    size_t i;
    for (i = 0; i < r->n_emits; i++) {
        if (root_type(r->emits[i]) && r->emits[i] != CLUB_NET_WANTED) return true;
    }
    return false;
}

static bool reads_root(const club_reactor_t *r) {
    size_t i;
    for (i = 0; i < r->n_reads; i++) {
        if (root_slice(r->reads[i])) return true;
    }
    return false;
}

static bool module_root_ok(const club_module_t *m) {
    size_t i;
    for (i = 0; i < m->n_types; i++) {
        if (root_type(m->types[i].id)) return false;
    }
    for (i = 0; i < m->n_folds; i++) {
        if (hub_lists(m->folds[i].in, m->folds[i].n_in, CLUB_CALLED) || root_slice(m->folds[i].slice)) return false;
    }
    for (i = 0; i < m->n_reactors; i++) {
        const club_reactor_t *r = &m->reactors[i];
        if (hub_lists(r->in, r->n_in, CLUB_CALLED) || emits_root(r) || reads_root(r)) return false;
    }
    return true;
}

hub_rc_t hub_check_root(const hub_plan_t *p, uint16_t *module) {
    size_t i;
    for (i = 0; i < p->n; i++) {
        if (!module_root_ok(p->modules[i])) {
            *module = (uint16_t)i;
            return HUB_E_ROOT;
        }
    }
    return HUB_OK;
}

static bool module_slice_ids_ok(const club_module_t *m) {
    size_t i, k;
    for (i = 0; i < m->n_folds; i++) {
        if (m->folds[i].slice >= CLUB_SLICE_IDS) return false;
    }
    for (i = 0; i < m->n_reactors; i++) {
        for (k = 0; k < m->reactors[i].n_reads; k++) {
            if (m->reactors[i].reads[k] >= CLUB_SLICE_IDS) return false;
        }
    }
    return true;
}

hub_rc_t hub_check_slice_ids(const club_module_t *const *modules, size_t n, uint16_t *module) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (!module_slice_ids_ok(modules[i])) {
            *module = (uint16_t)i;
            return HUB_E_SLICE_ID;
        }
    }
    return HUB_OK;
}

static bool module_slice_bytes_ok(const club_module_t *m) {
    size_t i;
    for (i = 0; i < m->n_folds; i++) {
        if (m->folds[i].bytes == 0 || m->folds[i].bytes > HUB_SLICE_MAX_BYTES) return false;
    }
    return true;
}

hub_rc_t hub_check_slice_bytes(const club_module_t *const *modules, size_t n, uint16_t *module) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (!module_slice_bytes_ok(modules[i])) {
            *module = (uint16_t)i;
            return HUB_E_SLICE_BYTES;
        }
    }
    return HUB_OK;
}
