#include "systems/club/pos/catalog/catalog.h"

bool pos_change_of(const pos_slice_t *catalog, uint32_t key, pos_change_info_t *out) {
    (void)catalog;
    (void)key;
    (void)out;
    return false;
}

bool pos_change_get(const pos_slice_t *catalog, uint32_t change, pos_change_info_t *out) {
    (void)catalog;
    (void)change;
    (void)out;
    return false;
}

uint32_t pos_next_waiting(const pos_slice_t *catalog, uint32_t after) {
    (void)catalog;
    (void)after;
    return 0;
}

size_t pos_changes(const pos_slice_t *catalog, uint32_t *changes, size_t cap) {
    (void)catalog;
    (void)changes;
    (void)cap;
    return 0;
}

void pos_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed) {
    (void)catalog;
    if (waiting != NULL) *waiting = 0;
    if (failed != NULL) *failed = 0;
}
