#include <string.h>

#include "systems/club/base/hub/src/hub_internal.h"

uint16_t hub_row(const hub_t *h, uint16_t id) {
    uint16_t i;
    for (i = 0; i < h->wiring_.n_types; i++) {
        if (h->types_[i].id == id) return i;
    }
    return HUB_NO_ROW;
}

uint16_t hub_row_owner(const hub_plan_t *p, uint16_t row) {
    size_t i, end = club_root_n_types;
    if (row < end) return HUB_NO_MODULE;
    for (i = 0; i < p->n; i++) {
        end += p->modules[i]->n_types;
        if (row < end) return (uint16_t)i;
    }
    return HUB_NO_MODULE;
}

bool hub_is_fact(const hub_t *h, uint16_t id) {
    uint16_t row = hub_row(h, id);
    return row != HUB_NO_ROW && h->types_[row].cls == EV_DURABLE;
}

static uint16_t first_repeated_row(const hub_t *h) {
    uint16_t row, k;
    for (row = 1; row < h->wiring_.n_types; row++) {
        for (k = 0; k < row; k++) {
            if (h->types_[k].id == h->types_[row].id) return row;
        }
    }
    return HUB_NO_ROW;
}

static hub_rc_t check_types_once(const hub_t *h, const hub_plan_t *p, uint16_t *module) {
    uint16_t row = first_repeated_row(h);
    if (row == HUB_NO_ROW) return HUB_OK;
    *module = hub_row_owner(p, row);
    return HUB_E_TYPE_TWICE;
}

static hub_rc_t number_slices(hub_t *h, const hub_plan_t *p, uint16_t *module) {
    size_t i, k;
    uint8_t dense = 0;
    memset(h->dense_, HUB_NO_DENSE, sizeof h->dense_);
    for (i = 0; i < p->n; i++) {
        for (k = 0; k < p->modules[i]->n_folds; k++) {
            uint8_t slice = p->modules[i]->folds[k].slice;
            if (h->dense_[slice] != HUB_NO_DENSE) {
                *module = (uint16_t)i;
                return HUB_E_SLICE_TWICE;
            }
            h->dense_[slice] = dense;
            dense++;
        }
    }
    return HUB_OK;
}

static bool reads_known(const hub_t *h, const club_reactor_t *r) {
    size_t i;
    for (i = 0; i < r->n_reads; i++) {
        if (h->dense_[r->reads[i]] == HUB_NO_DENSE) return false;
    }
    return true;
}

static bool any_fact(const hub_t *h, const uint16_t *list, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (hub_is_fact(h, list[i])) return true;
    }
    return false;
}

static bool fact_from_fact(const hub_t *h, const club_reactor_t *r) {
    return any_fact(h, r->in, r->n_in) && any_fact(h, r->emits, r->n_emits);
}

typedef bool (*reactor_rule_fn)(const hub_t *h, const club_reactor_t *r);

static bool reads_unknown(const hub_t *h, const club_reactor_t *r) {
    return !reads_known(h, r);
}

static hub_rc_t check_reactors(const hub_t *h, const hub_plan_t *p, reactor_rule_fn broken, hub_rc_t rc,
                               uint16_t *module) {
    size_t i, k;
    for (i = 0; i < p->n; i++) {
        for (k = 0; k < p->modules[i]->n_reactors; k++) {
            if (broken(h, &p->modules[i]->reactors[k])) {
                *module = (uint16_t)i;
                return rc;
            }
        }
    }
    return HUB_OK;
}

hub_rc_t hub_check_meaning(hub_t *h, const hub_plan_t *p, uint16_t *module) {
    hub_rc_t rc = check_types_once(h, p, module);
    if (rc == HUB_OK) rc = number_slices(h, p, module);
    if (rc == HUB_OK) rc = check_reactors(h, p, reads_unknown, HUB_E_NO_SLICE, module);
    if (rc == HUB_OK) rc = check_reactors(h, p, fact_from_fact, HUB_E_FACT_FROM_FACT, module);
    return rc;
}
