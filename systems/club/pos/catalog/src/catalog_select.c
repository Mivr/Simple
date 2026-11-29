#include "systems/club/pos/catalog/catalog.h"

bool pos_menu_read(const pos_slice_t *catalog) {
    (void)catalog;
    return false;
}

uint32_t pos_key_of_pos_id(const pos_slice_t *catalog, uint32_t pos_id) {
    (void)catalog;
    (void)pos_id;
    return 0;
}

bool pos_view(const pos_slice_t *catalog, uint32_t key, pos_view_t *out) {
    (void)catalog;
    (void)key;
    (void)out;
    return false;
}

size_t pos_list(const pos_slice_t *catalog, const pos_query_t *query, uint32_t *keys, size_t cap) {
    (void)catalog;
    (void)query;
    (void)keys;
    (void)cap;
    return 0;
}

core_str_t pos_group_name(const pos_slice_t *catalog, uint32_t group) {
    (void)catalog;
    (void)group;
    return (core_str_t){NULL, 0};
}

uint32_t pos_group_by_name(const pos_slice_t *catalog, core_str_t name) {
    (void)catalog;
    (void)name;
    return 0;
}

bool pos_group_info(const pos_slice_t *catalog, uint32_t group, pos_group_info_t *out) {
    (void)catalog;
    (void)group;
    (void)out;
    return false;
}

size_t pos_group_list(const pos_slice_t *catalog, uint32_t *groups, size_t cap) {
    (void)catalog;
    (void)groups;
    (void)cap;
    return 0;
}
