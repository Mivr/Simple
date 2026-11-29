/* lib/rt/rx/src/rx.c: init, the two input lanes, the accessors and rx_emit. rx_step lives in rx_step.c. */
#include "lib/rt/rx/rx.h"

#include <string.h>

#include "lib/rt/rx/src/rxq.h"

static bool is_pow2_in(uint32_t v, uint32_t max) {
    return v != 0 && v <= max && (v & (v - 1u)) == 0;
}

/* Slice table checks: every slice has memory and, when versions go by content, fits in the scratch buffer. */
static bool slices_ok(const rx_config_t *c, const rx_wiring_t *w) {
    uint8_t i;
    bool by_content = c->versions == RX_VERSIONS_BY_CONTENT;
    if (c->n_slices != w->n_slices || c->n_slices > RX_MAX_SLICES) return false;
    if (c->n_slices > 0 && (c->slices == NULL || (by_content && c->scratch == NULL))) return false;
    for (i = 0; i < c->n_slices; i++) {
        if (c->slices[i].mem == NULL || c->slices[i].size == 0) return false;
        if (by_content && c->slices[i].size > c->scratch_cap) return false;
    }
    return true;
}

static bool versions_ok(rx_versions_t v) {
    return v == RX_VERSIONS_BY_CONTENT || v == RX_VERSIONS_BY_CALL;
}

static bool reads_ok(const rx_wiring_t *w) {
    uint8_t i;
    for (i = 0; i < w->n_reactors; i++) {
        if (w->reactors[i].n_reads > RX_MAX_READS) return false;
    }
    return true;
}

bool rx_init(rx_t *rx, const rx_config_t *cfg) {
    elog_t log;
    rx_index_t ix;
    if (rx == NULL || cfg == NULL) return false;
    if (cfg->wiring == NULL || rxwire_validate(cfg->wiring, NULL) != RXW_OK) return false;
    if (!versions_ok(cfg->versions)) return false;
    if (!slices_ok(cfg, cfg->wiring) || !reads_ok(cfg->wiring)) return false;
    if (cfg->queue == NULL || !is_pow2_in(cfg->qcap, RX_QCAP_MAX)) return false;
    if (!elog_init(&log, cfg->log_storage, cfg->log_cap, 1)) return false;
    if (!rxwire_index(cfg->wiring, cfg->index_storage, cfg->index_cap, &ix)) return false;
    rx->w_ = cfg->wiring;
    rx->sl_ = cfg->slices;
    rx->ix_ = ix;
    rx->q_ = cfg->queue;
    rx->scratch_ = cfg->versions == RX_VERSIONS_BY_CONTENT ? cfg->scratch : NULL;
    rx->versions_ = cfg->versions;
    rx->log_ = log;
    rx->qmask_ = cfg->qcap - 1u;
    rx->qlen_ = 0;
    rx->nfront_ = 0;
    rx->clen_ = 0;
    memset(rx->ver_, 0, sizeof rx->ver_);
    rx->ok_ = true;
    return true;
}

static bool can_push(const rx_t *rx, const ev_t *e) {
    rx_consumers_t c;
    if (rx == NULL || !rx->ok_ || e == NULL) return false;
    if (rx->qlen_ > rx->qmask_) return false;
    return rxwire_lookup(&rx->ix_, e->h.type, &c);
}

static ev_t *slot(rx_t *rx, uint32_t i) {
    return &rx->q_[(rx->qhead_ + i) & rx->qmask_];
}

bool rx_push(rx_t *rx, const ev_t *e) {
    if (!can_push(rx, e)) return false;
    *slot(rx, rx->qlen_) = *e;
    rx->qlen_++;
    return true;
}

bool rx_push_front(rx_t *rx, const ev_t *e) {
    uint32_t i;
    if (!can_push(rx, e)) return false;
    for (i = rx->qlen_; i > rx->nfront_; i--) *slot(rx, i) = *slot(rx, i - 1u);
    *slot(rx, rx->nfront_) = *e;
    rx->nfront_++;
    rx->qlen_++;
    return true;
}

bool rxq_pop(rx_t *rx, ev_t *out) {
    if (rx->qlen_ == 0) return false;
    *out = *slot(rx, 0);
    rx->qhead_++;
    rx->qlen_--;
    if (rx->nfront_ > 0) rx->nfront_--;
    return true;
}

bool rx_emit(rx_emit_t *out, const ev_t *e) {
    if (out == NULL || e == NULL) return false;
    if (out->n >= out->cap) {
        out->n = (uint8_t)(out->cap + 1u);
        return false;
    }
    out->ev[out->n] = *e;
    out->n++;
    return true;
}

uint32_t rx_pending(const rx_t *rx) {
    return (rx != NULL && rx->ok_) ? rx->qlen_ : 0;
}

uint32_t rx_version(const rx_t *rx, uint8_t slice) {
    if (rx == NULL || !rx->ok_ || slice >= rx->w_->n_slices) return 0;
    return rx->ver_[slice];
}

const elog_t *rx_log(const rx_t *rx) {
    return (rx != NULL && rx->ok_) ? &rx->log_ : NULL;
}
