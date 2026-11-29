#include <string.h>

#include "systems/club/base/hub/src/hub_internal.h"

enum { INDEX_HEADER_BYTES = 16, INDEX_BYTES_PER_TYPE = 10, INDEX_BYTES_PER_ENTRY = 2, INDEX_ALIGN = 8 };

typedef size_t (*count_fn)(const club_module_t *m);

static size_t types_of(const club_module_t *m) {
    return m->n_types;
}

static size_t folds_of(const club_module_t *m) {
    return m->n_folds;
}

static size_t reactors_of(const club_module_t *m) {
    return m->n_reactors;
}

static size_t reads_of(const club_module_t *m) {
    size_t i, sum = 0;
    for (i = 0; i < m->n_reactors; i++) sum += m->reactors[i].n_reads;
    return sum;
}

static size_t most_reads_of(const club_module_t *m) {
    size_t i, most = 0;
    for (i = 0; i < m->n_reactors; i++) {
        if (m->reactors[i].n_reads > most) most = m->reactors[i].n_reads;
    }
    return most;
}

static hub_rc_t running_total(const hub_plan_t *p, count_fn count, size_t start, size_t limit, size_t *total,
                              uint16_t *module) {
    size_t i, sum = start;
    for (i = 0; i < p->n; i++) {
        sum += count(p->modules[i]);
        if (sum > limit) {
            *module = (uint16_t)i;
            return HUB_E_TOO_MANY;
        }
    }
    *total = sum;
    return HUB_OK;
}

static hub_rc_t reads_per_reactor(const hub_plan_t *p, uint16_t *module) {
    size_t i;
    for (i = 0; i < p->n; i++) {
        if (most_reads_of(p->modules[i]) > RX_MAX_READS) {
            *module = (uint16_t)i;
            return HUB_E_TOO_MANY;
        }
    }
    return HUB_OK;
}

static size_t type_limit(void) {
    return HUB_MAX_TYPES < RXW_MAX_TYPES ? (size_t)HUB_MAX_TYPES : (size_t)RXW_MAX_TYPES;
}

static hub_rc_t count_tables(hub_plan_t *p, uint16_t *module) {
    size_t types = 0, folds = 0, reactors = 0, reads = 0;
    hub_rc_t rc = running_total(p, types_of, club_root_n_types, type_limit(), &types, module);
    if (rc == HUB_OK) rc = running_total(p, folds_of, 0, HUB_MAX_FOLDS, &folds, module);
    if (rc == HUB_OK) rc = running_total(p, reactors_of, 0, HUB_MAX_REACTORS, &reactors, module);
    if (rc == HUB_OK) rc = reads_per_reactor(p, module);
    if (rc == HUB_OK) rc = running_total(p, reads_of, 0, HUB_MAX_READS, &reads, module);
    p->n_types = (uint16_t)types;
    p->n_folds = (uint8_t)folds;
    p->n_reactors = (uint8_t)reactors;
    p->n_reads = (uint16_t)reads;
    return rc;
}

static void fill_types(hub_t *h, const hub_plan_t *p) {
    size_t i, at = club_root_n_types;
    memcpy(h->types_, club_root_types, club_root_n_types * sizeof h->types_[0]);
    for (i = 0; i < p->n; i++) {
        const club_module_t *m = p->modules[i];
        if (m->n_types > 0) memcpy(&h->types_[at], m->types, m->n_types * sizeof h->types_[0]);
        at += m->n_types;
    }
    h->wiring_.types = h->types_;
    h->wiring_.n_types = p->n_types;
}

static bool consumed(const hub_plan_t *p, uint16_t id) {
    size_t i, k;
    for (i = 0; i < p->n; i++) {
        const club_module_t *m = p->modules[i];
        for (k = 0; k < m->n_folds; k++) {
            if (hub_lists(m->folds[k].in, m->folds[k].n_in, id)) return true;
        }
        for (k = 0; k < m->n_reactors; k++) {
            if (hub_lists(m->reactors[k].in, m->reactors[k].n_in, id)) return true;
        }
    }
    return false;
}

static bool is_output(const hub_t *h, const hub_plan_t *p, uint16_t id) {
    uint16_t row = hub_row(h, id);
    return row != HUB_NO_ROW && h->types_[row].cls == EV_EPHEMERAL && !consumed(p, id);
}

static hub_rc_t add_outputs(hub_t *h, hub_plan_t *p, const club_reactor_t *r) {
    size_t i;
    for (i = 0; i < r->n_emits; i++) {
        uint16_t id = r->emits[i];
        if (hub_lists(h->outputs_, p->n_outputs, id) || !is_output(h, p, id)) continue;
        if (p->n_outputs == HUB_MAX_OUTPUTS) return HUB_E_TOO_MANY;
        h->outputs_[p->n_outputs] = id;
        p->n_outputs++;
    }
    return HUB_OK;
}

static hub_rc_t gather_outputs(hub_t *h, hub_plan_t *p, uint16_t *module) {
    size_t i, k;
    p->n_outputs = 0;
    for (i = 0; i < p->n; i++) {
        for (k = 0; k < p->modules[i]->n_reactors; k++) {
            if (add_outputs(h, p, &p->modules[i]->reactors[k]) != HUB_OK) {
                *module = (uint16_t)i;
                return HUB_E_TOO_MANY;
            }
        }
    }
    return HUB_OK;
}

static size_t in_entries(const hub_plan_t *p) {
    size_t i, k, sum = p->n_outputs;
    for (i = 0; i < p->n; i++) {
        const club_module_t *m = p->modules[i];
        for (k = 0; k < m->n_folds; k++) sum += m->folds[k].n_in;
        for (k = 0; k < m->n_reactors; k++) sum += m->reactors[k].n_in;
    }
    return sum;
}

static size_t index_bytes(const hub_plan_t *p) {
    size_t raw = INDEX_HEADER_BYTES + INDEX_BYTES_PER_TYPE * (size_t)p->n_types + INDEX_BYTES_PER_ENTRY * in_entries(p);
    return (raw + INDEX_ALIGN - 1) / INDEX_ALIGN * INDEX_ALIGN;
}

hub_rc_t hub_check_counts(hub_t *h, hub_plan_t *p, uint16_t *module) {
    hub_rc_t rc = count_tables(p, module);
    if (rc != HUB_OK) return rc;
    fill_types(h, p);
    rc = gather_outputs(h, p, module);
    if (rc == HUB_OK && index_bytes(p) > HUB_INDEX_BYTES) {
        *module = HUB_NO_MODULE;
        rc = HUB_E_TOO_MANY;
    }
    return rc;
}
