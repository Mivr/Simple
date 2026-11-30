#ifndef CATALOG_TESTS_CATFX_H
#define CATALOG_TESTS_CATFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/pos/catalog/tests/posfx.h"

enum {
    CATFX_ORDER_COCKTAILS = 3,
    CATFX_ORDER_HOT = 7,
    CATFX_ORDER_SOFT = 1,
    CATFX_SNACKS = 12,
    CATFX_NEW_ID = 40,
    CATFX_STAND = 2
};

static const uint32_t CATFX_FIRST_LOCAL = 0x80000001u;
static const uint32_t CATFX_SECOND_LOCAL = 0x80000002u;

pos_put_category_t catfx_listing(uint32_t group, uint32_t prev_group, int32_t order);
unsigned catfx_put_name(pos_slice_t *catalog, uint32_t group, const char *name);
unsigned catfx_put_category(pos_slice_t *catalog, const pos_put_category_t *put);
unsigned catfx_list_row(pos_slice_t *catalog, uint32_t group, uint32_t prev_group, int32_t order, const char *name);
unsigned catfx_complete(pos_slice_t *catalog, uint32_t last_group, uint32_t count);
unsigned catfx_list_menu(pos_slice_t *catalog);
void catfx_listed_menu(pos_slice_t *catalog);

pos_request_category_add_t catfx_add_request(const char *name, uint8_t mask, uint16_t order);
unsigned catfx_add(pos_slice_t *catalog, const char *name);
unsigned catfx_add_ordered(pos_slice_t *catalog, const char *name, uint16_t order);
pos_request_category_change_t catfx_rename(uint32_t group, const char *name);
pos_request_category_change_t catfx_reorder(uint32_t group, uint16_t order);
unsigned catfx_change(pos_slice_t *catalog, const pos_request_category_change_t *request);
unsigned catfx_discard(pos_slice_t *catalog, uint32_t group);
unsigned catfx_done(pos_slice_t *catalog, uint32_t change, uint32_t rev, uint32_t group);
unsigned catfx_refused(pos_slice_t *catalog, uint32_t change, uint32_t rev, const char *reason);

pos_category_change_set_t catfx_change_set_fact(unsigned index);
pos_category_applied_t catfx_applied_fact(unsigned index);
pos_category_set_t catfx_set_fact(unsigned index);
pos_failure_t catfx_failed_fact(unsigned index);
uint32_t catfx_group_fact(unsigned index, uint16_t type);
pos_group_t catfx_group_set_fact(unsigned index);

pos_category_info_t catfx_info(const pos_slice_t *catalog, uint32_t group);
int32_t catfx_order(const pos_slice_t *catalog, uint32_t group);
uint8_t catfx_kind(const pos_slice_t *catalog, uint32_t group);
uint32_t catfx_rev(const pos_slice_t *catalog, uint32_t group);
uint8_t catfx_flags(const pos_slice_t *catalog, uint32_t group);
uint8_t catfx_state(const pos_slice_t *catalog, uint32_t group);
uint8_t catfx_name_flags(const pos_slice_t *catalog, uint32_t group);
bool catfx_order_known(const pos_slice_t *catalog, uint32_t group);
bool catfx_pushable(const pos_slice_t *catalog, uint32_t change);
uint8_t catfx_sync(const pos_slice_t *catalog, uint32_t group);
bool catfx_failed_is(unsigned index, uint32_t change, const char *reason);
bool catfx_named(const pos_slice_t *catalog, uint32_t group, const char *name);
pos_category_push_t catfx_push(const pos_slice_t *catalog, uint32_t change);
const pos_category_t *catfx_entry(const pos_slice_t *catalog, uint32_t group);
#endif
