#include "systems/club/staff/shifts/tests/sfx.h"

enum { TYPES_CAP = 64, FOLDS_CAP = 4, REACTORS_CAP = 6 };

static ev_type_t g_types[TYPES_CAP];
static rx_fold_desc_t g_folds[FOLDS_CAP];
static rx_reactor_desc_t g_reactors[REACTORS_CAP];

static void add_types(rx_wiring_t *w, const ev_type_t *rows, size_t n) {
    size_t i;
    for (i = 0; i < n && w->n_types < TYPES_CAP; i++) g_types[w->n_types++] = rows[i];
}

static void add_module(rx_wiring_t *w, const club_module_t *m) {
    uint8_t i;
    add_types(w, m->types, m->n_types);
    for (i = 0; i < m->n_folds && w->n_folds < FOLDS_CAP; i++) {
        const club_fold_t *f = &m->folds[i];
        g_folds[w->n_folds++] = (rx_fold_desc_t){f->slice, f->in, f->n_in, f->fn, f->name};
    }
    for (i = 0; i < m->n_reactors && w->n_reactors < REACTORS_CAP; i++) {
        const club_reactor_t *r = &m->reactors[i];
        g_reactors[w->n_reactors++] = (rx_reactor_desc_t){r->in,       r->n_in,     r->reads, r->n_reads, r->emits,
                                                          r->n_emits,  r->max_emit, r->rank,  r->fn,      r->name};
    }
}

rx_wiring_t sfx_wiring(void) {
    rx_wiring_t w = {g_types, 0, g_folds, 0, g_reactors, 0, SFX_SLICES};
    add_types(&w, club_root_types, club_root_n_types);
    add_module(&w, &cal_module);
    add_module(&w, &people_module);
    add_module(&w, &shifts_module);
    return w;
}
