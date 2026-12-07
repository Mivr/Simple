#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_BENCH_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/view_products/view_products.h"

enum {
    VP_SYSTEM = 2,
    VP_SLOT = 2,
    VP_COCKTAILS = 5,
    VP_HOT = 7,
    VP_SOFT = 9,
    VP_DOOR = 12,
    VP_SPECIALS = 15,
    VP_TAX = 2,
    VP_UNIT = 1,
    VP_TAIL_MAX = 4096,
    VP_DIRECT_BYTES = 70000
};

typedef struct vp_direct_run {
    unsigned char bytes[VP_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool with_scratch;
    bool reserved_flag;
} vp_direct_run;

typedef struct vp_direct_input {
    const pos_answered_products *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const items_menu *menu;
    bool with_scratch;
} vp_direct_input;

typedef struct vp_change_spec {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint8_t kind;
    uint8_t mask;
    uint8_t forbid;
    int32_t price_cents;
    uint32_t group;
    const char *name;
} vp_change_spec;

bool view_products_vp_open(void);
bool vp_reset(void);
evtest_kit *vp_kit(void);
const items_menu *vp_image(void);
bool vp_fold(uint16_t kind, const void *payload, uint32_t bytes);
void vp_copy(char *field, uint32_t bytes, const char *text);

bool vp_group(uint32_t group, const char *name);
pos_put_item vp_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group);
bool vp_put(const pos_put_item *put, const char *name);
bool vp_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name);
bool vp_pull_complete(uint32_t last_pos_id, uint32_t count);
bool vp_menu(void);
bool vp_many_products(uint32_t count);

bool vp_change(const vp_change_spec *spec);
bool vp_add_tonic(uint8_t forbid);
bool vp_update(uint32_t change, uint32_t pos_id, uint8_t mask, int32_t price_cents);
bool vp_retire(uint32_t change, uint32_t pos_id, uint8_t forbid);
bool vp_failed(uint32_t change, uint32_t rev, const char *reason);
bool vp_applied(uint32_t change, uint32_t key, uint32_t pos_id);
bool vp_local_category(uint32_t change, uint32_t local_key, const char *name);
bool vp_category_failed(uint32_t change, const char *reason);
bool vp_category_listed(uint32_t group);
uint32_t vp_key_of(uint32_t pos_id);

pos_answered_products vp_answered(uint16_t tool, uint8_t outcome);
evtest_rc vp_deliver(const pos_answered_products *answered, const unsigned char *tail, uint32_t length);
bool vp_rendered(core_str_t *text, bool *is_error);
const char *vp_joined(const char *const *lines, size_t count);
bool vp_says(const pos_answered_products *answered, const char *tail, const char *expected);
bool vp_says_error(const pos_answered_products *answered, const char *tail, const char *expected);
bool vp_lists(const char *search, uint32_t group, const char *expected);
bool vp_lists_all(const char *search, uint32_t group, const char *expected);
bool vp_changes_say(uint32_t key, const char *expected);
const vp_direct_run *vp_direct(const vp_direct_input *input);
bool vp_direct_text(const vp_direct_run *run, core_str_t *text, bool *is_error);

#endif
