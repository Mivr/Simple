#include <string.h>

#include "systems/club/base/hub/src/hub_internal.h"

static void outbox_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
}

static size_t aligned(size_t bytes) {
    return (bytes + HUB_SLICE_ALIGN - 1u) / HUB_SLICE_ALIGN * HUB_SLICE_ALIGN;
}

size_t hub_memory_bytes(const club_module_t *const *modules, size_t n) {
    uint16_t module;
    size_t i, k, sum = 0;
    if (hub_check_shape(modules, n, &module) != HUB_OK) return 0;
    if (hub_check_slice_ids(modules, n, &module) != HUB_OK) return 0;
    if (hub_check_slice_bytes(modules, n, &module) != HUB_OK) return 0;
    for (i = 0; i < n; i++) {
        for (k = 0; k < modules[i]->n_folds; k++) sum += aligned(modules[i]->folds[k].bytes);
    }
    return sum;
}

static rxwire_report_t no_wiring_report(void) {
    rxwire_report_t w;
    w.err = RXW_OK;
    w.type = RXW_NONE;
    w.fold = RXW_NONE;
    w.reactor = RXW_NONE;
    w.other = RXW_NONE;
    w.slice = RXW_NONE;
    w.depth = RXW_NONE;
    w.fanout = RXW_NONE;
    return w;
}

static bool has_folds(const hub_plan_t *p) {
    size_t i;
    for (i = 0; i < p->n; i++) {
        if (p->modules[i]->n_folds > 0) return true;
    }
    return false;
}

static bool memory_usable(const void *mem) {
    return mem != NULL && (uintptr_t)mem % HUB_SLICE_ALIGN == 0;
}

static hub_rc_t check_start(const hub_t *h, const hub_plan_t *p, const void *mem, uint16_t *module) {
    hub_rc_t rc;
    *module = HUB_NO_MODULE;
    if (h == NULL) return HUB_E_ARG;
    rc = hub_check_shape(p->modules, p->n, module);
    if (rc == HUB_OK && has_folds(p) && !memory_usable(mem)) rc = HUB_E_ARG;
    if (rc == HUB_OK) rc = hub_check_root(p, module);
    if (rc == HUB_OK) rc = hub_check_slice_ids(p->modules, p->n, module);
    return rc;
}

static void place_folds(hub_t *h, const hub_plan_t *p) {
    size_t i, k;
    uint8_t d = 0;
    for (i = 0; i < p->n; i++) {
        for (k = 0; k < p->modules[i]->n_folds; k++) {
            const club_fold_t *f = &p->modules[i]->folds[k];
            h->folds_[d] = (rx_fold_desc_t){d, f->in, f->n_in, f->fn, f->name};
            h->slices_[d] = (rx_slice_t){NULL, f->bytes};
            h->owner_fold_[d] = (uint16_t)i;
            d++;
        }
    }
    h->folds_[d] = (rx_fold_desc_t){d, h->outputs_, p->n_outputs, outbox_fold, "hub.outbox"};
    h->slices_[d] = (rx_slice_t){h->outbox_, sizeof h->outbox_};
    h->owner_fold_[d] = HUB_NO_MODULE;
}

static void place_reactor(hub_t *h, const club_reactor_t *r, size_t j, size_t at) {
    size_t i;
    for (i = 0; i < r->n_reads; i++) h->reads_[at + i] = h->dense_[r->reads[i]];
    h->reactors_[j] = (rx_reactor_desc_t){r->in,    r->n_in,     &h->reads_[at], r->n_reads, r->emits,
                                          r->n_emits, r->max_emit, r->rank,        r->fn,      r->name};
}

static void place_reactors(hub_t *h, const hub_plan_t *p) {
    size_t i, k, j = 0, at = 0;
    for (i = 0; i < p->n; i++) {
        for (k = 0; k < p->modules[i]->n_reactors; k++) {
            place_reactor(h, &p->modules[i]->reactors[k], j, at);
            h->owner_reactor_[j] = (uint16_t)i;
            at += p->modules[i]->reactors[k].n_reads;
            j++;
        }
    }
}

static uint16_t wiring_owner(const hub_t *h, const rxwire_report_t *w) {
    if (w->fold != RXW_NONE && w->fold < h->wiring_.n_folds) return h->owner_fold_[w->fold];
    if (w->reactor != RXW_NONE && w->reactor < h->wiring_.n_reactors) return h->owner_reactor_[w->reactor];
    return HUB_NO_MODULE;
}

static hub_rc_t wire(hub_t *h, const hub_plan_t *p, hub_report_t *report) {
    place_folds(h, p);
    place_reactors(h, p);
    h->wiring_.folds = h->folds_;
    h->wiring_.n_folds = (uint8_t)(p->n_folds + 1u);
    h->wiring_.reactors = h->reactors_;
    h->wiring_.n_reactors = p->n_reactors;
    h->wiring_.n_slices = h->wiring_.n_folds;
    if (rxwire_validate(&h->wiring_, &report->wiring) == RXW_OK) {
        report->wiring = no_wiring_report();
        return HUB_OK;
    }
    report->module = wiring_owner(h, &report->wiring);
    return HUB_E_WIRING;
}

static void carve(hub_t *h, const hub_plan_t *p, void *mem) {
    unsigned char *at = mem;
    size_t d;
    for (d = 0; d < p->n_folds; d++) {
        h->slices_[d].mem = at;
        memset(at, 0, h->slices_[d].size);
        at += aligned(h->slices_[d].size);
    }
    h->outbox_[0] = 0;
}

static hub_rc_t start(hub_t *h, const hub_plan_t *p, void *mem, size_t cap) {
    rx_config_t cfg;
    if (cap < hub_memory_bytes(p->modules, p->n)) return HUB_E_MEMORY;
    carve(h, p, mem);
    memset(&cfg, 0, sizeof cfg);
    cfg.wiring = &h->wiring_;
    cfg.slices = h->slices_;
    cfg.n_slices = h->wiring_.n_slices;
    cfg.queue = h->queue_;
    cfg.qcap = HUB_QUEUE_CAP;
    cfg.log_storage = h->log_;
    cfg.log_cap = HUB_LOG_CAP;
    cfg.index_storage = h->index_;
    cfg.index_cap = sizeof h->index_;
    cfg.versions = RX_VERSIONS_BY_CALL;
    return rx_init(&h->rx_, &cfg) ? HUB_OK : HUB_E_RUNTIME;
}

static hub_rc_t compose(hub_t *h, hub_plan_t *p, void *mem, size_t cap, hub_report_t *report) {
    hub_rc_t rc = check_start(h, p, mem, &report->module);
    if (rc == HUB_OK) rc = hub_check_counts(h, p, &report->module);
    if (rc == HUB_OK) rc = hub_check_slice_bytes(p->modules, p->n, &report->module);
    if (rc == HUB_OK) rc = hub_check_meaning(h, p, &report->module);
    if (rc == HUB_OK) rc = wire(h, p, report);
    if (rc == HUB_OK) rc = hub_check_fanout(h, p, report);
    if (rc == HUB_OK) rc = start(h, p, mem, cap);
    return rc;
}

hub_rc_t hub_open(hub_t *h, const club_module_t *const *modules, size_t n, void *mem, size_t cap,
                  hub_report_t *report) {
    hub_plan_t plan = {modules, n, 0, 0, 0, 0, 0};
    hub_report_t result;
    result.rc = HUB_OK;
    result.module = HUB_NO_MODULE;
    result.wiring = no_wiring_report();
    if (h != NULL) h->ready_ = false;
    result.rc = compose(h, &plan, mem, cap, &result);
    if (h != NULL) h->ready_ = result.rc == HUB_OK;
    if (report != NULL) *report = result;
    return result.rc;
}
