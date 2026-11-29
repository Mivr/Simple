/* lib/rt/rx/src/rx_step.c: rx_step, one instant: the taken input, then the FIFO cascade. */
#include <string.h>

#include "lib/rt/rx/rx.h"
#include "lib/rt/rx/src/rxq.h"

static const ev_type_t *type_row(const rx_wiring_t *w, uint16_t id) {
    uint16_t i = 0;
    while (w->types[i].id != id) i++; /* every event type was checked against the rows on entry */
    return &w->types[i];
}

/* Calls the fold and keeps the version of its slice: +1 per call (by call), or +1 when the bytes changed (by content). */
static void run_fold(rx_t *rx, const rx_fold_desc_t *f, const ev_t *e) {
    const rx_slice_t *s = &rx->sl_[f->slice];
    if (rx->versions_ == RX_VERSIONS_BY_CALL) {
        f->fn(s->mem, e);
        rx->ver_[f->slice]++;
        return;
    }
    memcpy(rx->scratch_, s->mem, s->size);
    f->fn(s->mem, e);
    if (memcmp(rx->scratch_, s->mem, s->size) != 0) rx->ver_[f->slice]++;
}

static bool emits_type(const rx_reactor_desc_t *r, uint16_t type) {
    uint8_t i;
    for (i = 0; i < r->n_emits; i++) {
        if (r->emits[i] == type) return true;
    }
    return false;
}

/* Appends the kept events of rx->emit_ to the cascade; returns the fault flags. */
static uint8_t queue_emits(rx_t *rx, const rx_reactor_desc_t *r, uint8_t n) {
    uint8_t flags = 0;
    uint8_t j;
    if (n > r->max_emit) {
        flags |= RX_F_EMIT_OVERFLOW;
        n = r->max_emit;
    }
    for (j = 0; j < n; j++) {
        if (!emits_type(r, rx->emit_[j].h.type)) {
            flags |= RX_F_BAD_EMIT;
        } else if (rx->clen_ == RX_CASCADE_CAP) {
            flags |= RX_F_CASCADE_FULL;
            break;
        } else {
            rx->casc_[(rx->chead_ + rx->clen_) & (RX_CASCADE_CAP - 1u)] = rx->emit_[j];
            rx->clen_++;
        }
    }
    return flags;
}

static uint8_t run_reactor(rx_t *rx, const rx_reactor_desc_t *r, const ev_t *e) {
    rx_emit_t out;
    uint8_t k;
    for (k = 0; k < r->n_reads; k++) rx->rd_[k] = rx->sl_[r->reads[k]].mem;
    out.ev = rx->emit_;
    out.n = 0;
    out.cap = r->max_emit;
    r->fn(rx->rd_, e, &out);
    return queue_emits(rx, r, out.n);
}

/* Processes rx->cur_. */
static uint8_t process(rx_t *rx, rx_effects_t *fx, bool input) {
    const rx_wiring_t *w = rx->w_;
    ev_t *e = &rx->cur_;
    const ev_type_t *row = type_row(w, e->h.type);
    rx_consumers_t c;
    uint8_t flags = 0;
    uint16_t i;
    (void)elog_append(&rx->log_, e, row); /* ephemeral events are not logged and keep their seq */
    (void)rxwire_lookup(&rx->ix_, e->h.type, &c);
    if (!input && (row->cls == EV_DURABLE || c.n_reactors == 0)) {
        if (fx->n < RX_EFFECTS_CAP) {
            fx->ev[fx->n] = *e;
            fx->n++;
        } else {
            flags |= RX_F_EFFECTS_FULL;
        }
    }
    for (i = 0; i < c.n_folds; i++) run_fold(rx, &w->folds[c.folds[i]], e);
    for (i = 0; i < c.n_reactors; i++) flags |= run_reactor(rx, &w->reactors[c.reactors[i]], e);
    return flags;
}

static bool cascade_pop(rx_t *rx, ev_t *out) {
    if (rx->clen_ == 0) return false;
    *out = rx->casc_[rx->chead_ & (RX_CASCADE_CAP - 1u)];
    rx->chead_++;
    rx->clen_--;
    return true;
}

bool rx_step(rx_t *rx, rx_effects_t *fx) {
    bool input = true;
    if (rx == NULL || !rx->ok_ || fx == NULL) return false;
    fx->n = 0;
    fx->flags = 0;
    if (!rxq_pop(rx, &rx->cur_)) return false;
    do {
        fx->flags |= process(rx, fx, input);
        input = false;
    } while (cascade_pop(rx, &rx->cur_));
    return true;
}
