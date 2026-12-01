#include <string.h>

#include "systems/club/base/hub/tests/hubfx.h"

enum { TYPE_POOL = HUB_MAX_TYPES + 64, FOLD_POOL = 64, REACTOR_POOL = 64, LIST_POOL = 24, MEMORY_BYTES = 64 * HGEN_FOLD_BYTES };

static club_module_t g_modules[HGEN_MODULES];
static const club_module_t *g_pointers[HGEN_MODULES];
static ev_type_t g_types[TYPE_POOL];
static club_fold_t g_folds[FOLD_POOL];
static club_reactor_t g_reactors[REACTOR_POOL];
static uint16_t g_ids[LIST_POOL][HGEN_LIST];
static uint8_t g_slices[LIST_POOL][HGEN_LIST];
static size_t g_used_types, g_used_folds, g_used_reactors, g_used_ids, g_used_slices;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];

static void gen_fold(void *slice, const ev_t *e) {
    (void)slice;
    (void)e;
}

static void gen_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    (void)slices;
    (void)e;
    (void)out;
}

void hgen_reset(void) {
    size_t i;
    memset(g_modules, 0, sizeof g_modules);
    for (i = 0; i < HGEN_MODULES; i++) {
        g_modules[i].name = "gen";
        g_pointers[i] = &g_modules[i];
    }
    g_used_types = 0;
    g_used_folds = 0;
    g_used_reactors = 0;
    g_used_ids = 0;
    g_used_slices = 0;
}

club_module_t *hgen_module(size_t i) {
    return &g_modules[i];
}

const club_module_t *const *hgen_modules(void) {
    return g_pointers;
}

ev_type_t *hgen_types(club_module_t *m, size_t n, uint16_t first_id, uint8_t cls) {
    ev_type_t *rows = &g_types[g_used_types];
    size_t i;
    for (i = 0; i < n; i++) rows[i] = (ev_type_t){(uint16_t)(first_id + i), 1, cls, 0, 8, "gen.type"};
    g_used_types += n;
    m->types = rows;
    m->n_types = (uint16_t)n;
    return rows;
}

club_fold_t *hgen_folds(club_module_t *m, size_t n, uint8_t first_slice) {
    club_fold_t *folds = &g_folds[g_used_folds];
    size_t i;
    for (i = 0; i < n; i++) {
        folds[i] = (club_fold_t){(uint8_t)(first_slice + i), HGEN_FOLD_BYTES, gen_fold, NULL, 0, "gen.fold"};
    }
    g_used_folds += n;
    m->folds = folds;
    m->n_folds = (uint8_t)n;
    return folds;
}

club_reactor_t *hgen_reactors(club_module_t *m, size_t n) {
    club_reactor_t *reactors = &g_reactors[g_used_reactors];
    size_t i;
    for (i = 0; i < n; i++) {
        reactors[i] = (club_reactor_t){gen_react, NULL, 0, NULL, 0, NULL, 0, 0, CLUB_RANK_DOMAIN, "gen.react"};
    }
    g_used_reactors += n;
    m->reactors = reactors;
    m->n_reactors = (uint8_t)n;
    return reactors;
}

const uint16_t *hgen_same_ids(uint16_t id) {
    uint16_t *list = g_ids[g_used_ids];
    size_t i;
    for (i = 0; i < HGEN_LIST; i++) list[i] = id;
    g_used_ids++;
    return list;
}

const uint16_t *hgen_run_of_ids(uint16_t first) {
    uint16_t *list = g_ids[g_used_ids];
    size_t i;
    for (i = 0; i < HGEN_LIST; i++) list[i] = (uint16_t)(first + i);
    g_used_ids++;
    return list;
}

const uint8_t *hgen_same_slices(uint8_t slice) {
    uint8_t *list = g_slices[g_used_slices];
    memset(list, slice, HGEN_LIST);
    g_used_slices++;
    return list;
}

void *hgen_memory(void) {
    return g_memory;
}

size_t hgen_memory_cap(void) {
    return sizeof g_memory;
}

hub_rc_t hgen_open(hub_t *h, size_t n, hub_report_t *report) {
    return hub_open(h, g_pointers, n, g_memory, sizeof g_memory, report);
}
