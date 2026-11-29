/* lib/rt/rxwire/src/rxwire.c: the wiring validator. See rxwire.h for the contract. */
#include "lib/rt/rxwire/rxwire.h"

/* ---- shared helpers ------------------------------------------------------------------------------------------ */

static bool has_id(const uint16_t *l, uint8_t n, uint16_t id) {
    for (uint8_t i = 0; i < n; i++) {
        if (l[i] == id) {
            return true;
        }
    }
    return false;
}

/* Position of the row with this id, or RXW_NONE. */
static uint16_t row_pos(const rx_wiring_t *w, uint16_t id) {
    for (uint16_t i = 0; i < w->n_types; i++) {
        if (w->types[i].id == id) {
            return i;
        }
    }
    return RXW_NONE;
}

/* ---- well formedness ----------------------------------------------------------------------------------------- */

static bool types_ok(const rx_wiring_t *w) {
    for (uint16_t i = 0; i < w->n_types; i++) {
        if (w->types[i].id == 0) {
            return false;
        }
        for (uint16_t j = 0; j < i; j++) {
            if (w->types[j].id == w->types[i].id) {
                return false;
            }
        }
    }
    return true;
}

static bool folds_ok(const rx_wiring_t *w) {
    for (uint8_t i = 0; i < w->n_folds; i++) {
        const rx_fold_desc_t *f = &w->folds[i];
        if (f->fn == NULL || f->name == NULL || (f->n_in > 0 && f->in == NULL) || f->slice >= w->n_slices) {
            return false;
        }
    }
    return true;
}

static bool reactors_ok(const rx_wiring_t *w) {
    for (uint8_t i = 0; i < w->n_reactors; i++) {
        const rx_reactor_desc_t *r = &w->reactors[i];
        if (r->fn == NULL || r->name == NULL) {
            return false;
        }
        if ((r->n_in > 0 && r->in == NULL) || (r->n_reads > 0 && r->reads == NULL) ||
            (r->n_emits > 0 && r->emits == NULL)) {
            return false;
        }
    }
    return true;
}

bool rxwire_well_formed(const rx_wiring_t *w) {
    if (w == NULL || w->n_types > RXW_MAX_TYPES) {
        return false;
    }
    if ((w->n_types > 0 && w->types == NULL) || (w->n_folds > 0 && w->folds == NULL) ||
        (w->n_reactors > 0 && w->reactors == NULL)) {
        return false;
    }
    return types_ok(w) && folds_ok(w) && reactors_ok(w);
}

/* ---- validation checks: each returns true when it found its error and filled the report ----------------------- */

static bool chk_class(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint16_t i = 0; i < w->n_types; i++) {
        uint8_t c = w->types[i].cls;
        if (c != EV_DURABLE && c != EV_SESSION && c != EV_EPHEMERAL) {
            r->type = w->types[i].id;
            return true;
        }
    }
    return false;
}

/* First id of the list that is not a row; true and *bad set when there is one. */
static bool undeclared_in(const rx_wiring_t *w, const uint16_t *l, uint8_t n, uint16_t *bad) {
    for (uint8_t i = 0; i < n; i++) {
        if (row_pos(w, l[i]) == RXW_NONE) {
            *bad = l[i];
            return true;
        }
    }
    return false;
}

static bool chk_undeclared(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t f = 0; f < w->n_folds; f++) {
        if (undeclared_in(w, w->folds[f].in, w->folds[f].n_in, &r->type)) {
            r->fold = f;
            return true;
        }
    }
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        const rx_reactor_desc_t *x = &w->reactors[c];
        if (undeclared_in(w, x->in, x->n_in, &r->type) || undeclared_in(w, x->emits, x->n_emits, &r->type)) {
            r->reactor = c;
            return true;
        }
    }
    return false;
}

static bool chk_two_folds(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t f = 1; f < w->n_folds; f++) {
        for (uint8_t g = 0; g < f; g++) {
            if (w->folds[g].slice == w->folds[f].slice) {
                r->slice = w->folds[f].slice;
                r->fold = f;
                r->other = g;
                return true;
            }
        }
    }
    return false;
}

static bool slice_written(const rx_wiring_t *w, uint8_t s) {
    for (uint8_t f = 0; f < w->n_folds; f++) {
        if (w->folds[f].slice == s) {
            return true;
        }
    }
    return false;
}

static bool chk_unread(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        const rx_reactor_desc_t *x = &w->reactors[c];
        for (uint8_t i = 0; i < x->n_reads; i++) {
            if (!slice_written(w, x->reads[i])) {
                r->reactor = c;
                r->slice = x->reads[i];
                return true;
            }
        }
    }
    return false;
}

static bool chk_emit_bound(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        if (w->reactors[c].max_emit > RX_MAX_EMIT) {
            r->reactor = c;
            r->fanout = w->reactors[c].max_emit;
            return true;
        }
    }
    return false;
}

static bool chk_rank(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t e = 0; e < w->n_reactors; e++) {
        const rx_reactor_desc_t *em = &w->reactors[e];
        for (uint8_t i = 0; i < em->n_emits; i++) {
            for (uint8_t c = 0; c < w->n_reactors; c++) {
                const rx_reactor_desc_t *co = &w->reactors[c];
                if (has_id(co->in, co->n_in, em->emits[i]) && co->rank <= em->rank) {
                    r->type = em->emits[i];
                    r->other = e;
                    r->reactor = c;
                    return true;
                }
            }
        }
    }
    return false;
}

static bool consumed(const rx_wiring_t *w, uint16_t t) {
    for (uint8_t f = 0; f < w->n_folds; f++) {
        if (has_id(w->folds[f].in, w->folds[f].n_in, t)) {
            return true;
        }
    }
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        if (has_id(w->reactors[c].in, w->reactors[c].n_in, t)) {
            return true;
        }
    }
    return false;
}

static bool chk_no_consumer(const rx_wiring_t *w, rxwire_report_t *r) {
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        const rx_reactor_desc_t *x = &w->reactors[c];
        for (uint8_t i = 0; i < x->n_emits; i++) {
            if (!consumed(w, x->emits[i])) {
                r->type = x->emits[i];
                r->reactor = c;
                return true;
            }
        }
    }
    return false;
}

/* ---- cascade depth ------------------------------------------------------------------------------------------- */

/* Raises dep[] for the types reactor x consumes: one more than its deepest emitted type. */
static void relax(const rx_wiring_t *w, const rx_reactor_desc_t *x, uint16_t *dep) {
    uint16_t below = 0;
    for (uint8_t i = 0; i < x->n_emits; i++) {
        uint16_t d = dep[row_pos(w, x->emits[i])];
        if (d > below) {
            below = d;
        }
    }
    for (uint8_t i = 0; i < x->n_in; i++) {
        uint16_t p = row_pos(w, x->in[i]);
        if (dep[p] < below + 1) {
            dep[p] = (uint16_t)(below + 1);
        }
    }
}

/* The highest reactor rank below *prev (any rank when prev is NULL), stored in *out; false when there is none.
 * prev may point at out: *out is only written at the end. */
static bool next_rank(const rx_wiring_t *w, const uint8_t *prev, uint8_t *out) {
    bool found = false;
    uint8_t best;
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        uint8_t rk = w->reactors[c].rank;
        if ((prev == NULL || rk < *prev) && (!found || rk > best)) {
            best = rk;
            found = true;
        }
    }
    if (found) {
        *out = best;
    }
    return found;
}

/* Fills dep[] for every row and returns the depth. Reactors run from the highest rank down: every consumer of what a
 * reactor emits has a higher rank, so it is final by then. */
static uint16_t depth_of(const rx_wiring_t *w, uint16_t *dep) {
    uint16_t depth = 0;
    uint8_t rank;
    for (uint16_t i = 0; i < w->n_types; i++) {
        dep[i] = 1;
    }
    for (bool more = next_rank(w, NULL, &rank); more; more = next_rank(w, &rank, &rank)) {
        for (uint8_t c = 0; c < w->n_reactors; c++) {
            if (w->reactors[c].rank == rank) {
                relax(w, &w->reactors[c], dep);
            }
        }
    }
    for (uint16_t i = 0; i < w->n_types; i++) {
        if (dep[i] > depth) {
            depth = dep[i];
        }
    }
    return depth;
}

static uint16_t widest(const rx_wiring_t *w) {
    uint16_t m = 0;
    for (uint8_t c = 0; c < w->n_reactors; c++) {
        if (w->reactors[c].max_emit > m) {
            m = w->reactors[c].max_emit;
        }
    }
    return m;
}

/* Check 9; on success (false) the report carries the depth and the fan-out. */
static bool chk_queue(const rx_wiring_t *w, rxwire_report_t *r) {
    uint16_t dep[RXW_MAX_TYPES];
    r->depth = depth_of(w, dep);
    r->fanout = widest(w);
    if (r->depth <= RX_QUEUE_CAP) {
        return false;
    }
    r->fanout = RXW_NONE;
    for (uint16_t i = 0; i < w->n_types; i++) {
        if (dep[i] == r->depth) {
            r->type = w->types[i].id;
            break;
        }
    }
    return true;
}

typedef bool (*check_fn)(const rx_wiring_t *w, rxwire_report_t *r);

static rxwire_err_t first_error(const rx_wiring_t *w, rxwire_report_t *r) {
    static const struct {
        check_fn fn;
        rxwire_err_t err;
    } checks[] = {
        {chk_class, RXW_UNKNOWN_CLASS}, {chk_undeclared, RXW_UNDECLARED_TYPE}, {chk_two_folds, RXW_SLICE_TWO_FOLDS},
        {chk_unread, RXW_UNREAD_SLICE}, {chk_emit_bound, RXW_EMIT_BOUND},      {chk_rank, RXW_RANK_CYCLE},
        {chk_no_consumer, RXW_NO_CONSUMER}, {chk_queue, RXW_QUEUE_BOUND},
    };
    for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        if (checks[i].fn(w, r)) {
            return checks[i].err;
        }
    }
    return RXW_OK;
}

rxwire_err_t rxwire_validate(const rx_wiring_t *w, rxwire_report_t *rep) {
    rxwire_report_t r;
    r.type = r.fold = r.reactor = r.other = r.slice = r.fanout = RXW_NONE;
    r.depth = 0;
    r.err = rxwire_well_formed(w) ? first_error(w, &r) : RXW_ARG;
    if (rep != NULL) {
        *rep = r;
    }
    return r.err;
}
