#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_BENCH_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_TESTS_VIEW_CATEGORIES_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/view_categories/view_categories.h"

enum {
    VC_SYSTEM = 2,
    VC_SLOT = 2,
    VC_COCKTAILS = 5,
    VC_HOT = 7,
    VC_SOFT = 9,
    VC_DOOR = 12,
    VC_LOCAL_FIRST = 1,
    VC_SPECIALS = 15,
    VC_TAX = 2,
    VC_UNIT = 1,
    VC_TAIL_MAX = 4096,
    VC_DIRECT_BYTES = 70000
};

typedef struct vc_direct_run {
    unsigned char bytes[VC_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool with_scratch;
    bool reserved_flag;
} vc_direct_run;

typedef struct vc_direct_input {
    const pos_answered_categories *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const items_menu *menu;
    bool with_scratch;
} vc_direct_input;

typedef struct vc_change_spec {
    uint32_t change;
    uint32_t rev;
    uint32_t key;
    uint8_t kind;
    uint8_t mask;
    uint8_t forbid;
    int32_t price_cents;
    uint32_t group;
    const char *name;
} vc_change_spec;

typedef struct vc_category_spec {
    uint32_t change;
    uint32_t rev;
    uint32_t group;
    uint16_t order;
    uint8_t kind;
    uint8_t mask;
    const char *name;
} vc_category_spec;

bool vc_open(void);
bool vc_reset(void);
evtest_kit *vc_kit(void);
const items_menu *vc_image(void);
bool vc_fold(uint16_t kind, const void *payload, uint32_t bytes);
void vc_copy(char *field, uint32_t bytes, const char *text);

bool vc_group(uint32_t group, const char *name);
pos_put_item vc_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group);
bool vc_put(const pos_put_item *put, const char *name);
bool vc_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name);
bool vc_pull_complete(uint32_t last_pos_id, uint32_t count);
bool vc_menu(void);
bool vc_listed_menu(void);
bool vc_many_products(uint32_t count);

bool vc_change(const vc_change_spec *spec);
bool vc_category_update(const vc_category_spec *spec);
bool vc_add_tonic(uint8_t forbid);
bool vc_update(uint32_t change, uint32_t pos_id, uint8_t mask, int32_t price_cents);
bool vc_retire(uint32_t change, uint32_t pos_id, uint8_t forbid);
bool vc_failed(uint32_t change, uint32_t rev, const char *reason);
bool vc_applied(uint32_t change, uint32_t key, uint32_t pos_id);
bool vc_local_category(uint32_t change, uint32_t local_key, const char *name);
bool vc_category_failed(uint32_t change, const char *reason);
bool vc_category_listed(uint32_t group, int32_t order);
bool vc_category_stand(uint32_t group, uint32_t stand, const char *stand_name);
bool vc_category_applied(uint32_t change, uint32_t local_key, uint32_t pos_group);
uint32_t vc_key_of(uint32_t pos_id);

pos_answered_categories vc_answered(uint16_t tool, uint8_t outcome);
evtest_rc vc_deliver(const pos_answered_categories *answered, const unsigned char *tail, uint32_t length);
bool vc_rendered(core_str_t *text, bool *is_error);
const char *vc_joined(const char *const *lines, size_t count);
bool vc_says(const pos_answered_categories *answered, const char *tail, const char *expected);
bool vc_says_error(const pos_answered_categories *answered, const char *tail, const char *expected);
bool vc_lists_categories(const char *expected);
bool vc_listed_text(core_str_t *text, bool *is_error);
const vc_direct_run *vc_direct(const vc_direct_input *input);
bool vc_direct_text(const vc_direct_run *run, core_str_t *text, bool *is_error);

#endif
