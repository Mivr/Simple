#ifndef SYSTEMS_MONEY_POS_ITEMS_TESTS_ITEMS_BENCH_H
#define SYSTEMS_MONEY_POS_ITEMS_TESTS_ITEMS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/items/items.h"

enum { BENCH_NOW = 1795600000, BENCH_SYSTEM = 2, BENCH_NO_KIND = 0xFFFF, BENCH_TAX = 2, BENCH_UNIT = 1 };

enum {
    BENCH_COCKTAILS = 5,
    BENCH_HOT = 7,
    BENCH_SOFT = 9,
    BENCH_GIN = 17,
    BENCH_ESPRESSO = 22,
    BENCH_LEMONADE = 30,
    BENCH_MOJITO = 41
};

bool items_bench_open(void);
bool items_bench_open_menu(void);
evtest_kit *items_bench_kit(void);
const items_menu *items_bench_menu(void);
items_menu *items_bench_image(void);
bool items_bench_preset_image(void);
void items_bench_refusing(bool value);

evtest_rc bench_put_item(const pos_put_item *put);
evtest_rc bench_put_name_raw(const pos_put_name *put);
evtest_rc items_bench_put_name(uint32_t pos_id, const char *name);
evtest_rc bench_put_group_raw(const pos_group *put);
evtest_rc bench_put_group(uint32_t group, const char *name);
evtest_rc bench_pull_complete(uint32_t last_pos_id, uint32_t count);
void items_bench_pull(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group);
bool items_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);

pos_put_item bench_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group);
void bench_copy(char *field, size_t bytes, const char *text);
bool items_bench_is(core_str_t text, const char *expected);
items_view items_bench_view(uint32_t key);
items_change_info items_bench_change(uint32_t key);

bool bench_change_set(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask);
bool bench_change_set_fact(const pos_change_set *set);
bool bench_change_named(uint32_t change, const char *name);
bool bench_change_failed(uint32_t change, uint32_t rev, const char *reason);
bool bench_change_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome);
bool bench_local_add(uint32_t change, uint32_t key, const char *name);
bool items_bench_category_add(uint32_t change, uint32_t local_key, const char *name);
pos_change_set bench_change_fact(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask);

uint32_t items_bench_outputs(void);
uint16_t items_bench_kind(uint32_t index);
const unsigned char *items_bench_payload(uint32_t index);
pos_rejected items_bench_rejected(uint32_t index);
pos_item_set bench_item_set(uint32_t index);
pos_item_named bench_item_named(uint32_t index);
uint32_t bench_key_of(uint32_t index);

#endif
