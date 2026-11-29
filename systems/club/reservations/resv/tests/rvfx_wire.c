#include <string.h>

#include "systems/club/reservations/resv/tests/rvfx.h"

enum { MAX_TYPES = 64, MAX_FOLDS = 4, MAX_REACTORS = 4, SLICES = RESV_SLICE_TEXTS + 1 };

static ev_type_t g_types[MAX_TYPES];
static rx_fold_desc_t g_folds[MAX_FOLDS];
static rx_reactor_desc_t g_reactors[MAX_REACTORS];
static uint16_t g_n_types;
static uint8_t g_n_folds, g_n_reactors;

static void add_types(const ev_type_t *types, size_t n) {
    size_t i;
    for (i = 0; i < n && g_n_types < MAX_TYPES; i++) g_types[g_n_types++] = types[i];
}

static void add_module(const club_module_t *m) {
    uint8_t i;
    add_types(m->types, m->n_types);
    for (i = 0; i < m->n_folds && g_n_folds < MAX_FOLDS; i++) {
        const club_fold_t *f = &m->folds[i];
        g_folds[g_n_folds++] = (rx_fold_desc_t){f->slice, f->in, f->n_in, f->fn, f->name};
    }
    for (i = 0; i < m->n_reactors && g_n_reactors < MAX_REACTORS; i++) {
        const club_reactor_t *r = &m->reactors[i];
        g_reactors[g_n_reactors++] = (rx_reactor_desc_t){r->in,       r->n_in,     r->reads, r->n_reads, r->emits,
                                                         r->n_emits,  r->max_emit, r->rank,  r->fn,      r->name};
    }
}

rx_wiring_t rvfx_wiring(void) {
    g_n_types = 0;
    g_n_folds = 0;
    g_n_reactors = 0;
    add_module(&cal_module);
    add_module(&resv_module);
    add_types(club_root_types, club_root_n_types);
    return (rx_wiring_t){g_types, g_n_types, g_folds, g_n_folds, g_reactors, g_n_reactors, SLICES};
}
