#include "systems/club/pos/catalog/catalog.h"

bool pos_group_is_local(uint32_t group) {
    return group >= POS_GROUP_LOCAL;
}

bool pos_category(const pos_slice_t *catalog, uint32_t group, pos_category_info_t *out) {
    (void)catalog;
    (void)group;
    (void)out;
    return false;
}

uint32_t pos_category_of_key(const pos_slice_t *catalog, uint32_t key) {
    (void)catalog;
    (void)key;
    return 0;
}

bool pos_category_push(const pos_slice_t *catalog, uint32_t change, pos_category_push_t *out) {
    (void)catalog;
    (void)change;
    (void)out;
    return false;
}

uint32_t pos_category_next_waiting(const pos_slice_t *catalog, uint32_t after) {
    (void)catalog;
    (void)after;
    return 0;
}

void pos_category_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed) {
    (void)catalog;
    if (waiting != NULL) *waiting = 0;
    if (failed != NULL) *failed = 0;
}
