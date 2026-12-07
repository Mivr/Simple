#ifndef SYSTEMS_MONEY_POS_POS_ASK_TESTS_POS_ASK_BENCH_H
#define SYSTEMS_MONEY_POS_POS_ASK_TESTS_POS_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/pos_ask/pos_ask.h"

enum {
    ASK_BENCH_TAIL_MAX = 65472,
    ASK_BENCH_RECORD_BYTES = 4400,
    ASK_BENCH_SYSTEM = 2,
    ASK_BENCH_SLOT = 2,
    ASK_BENCH_COCKTAILS = 5,
    ASK_BENCH_HOT = 7,
    ASK_BENCH_SOFT = 9,
    ASK_BENCH_DOOR = 12,
    ASK_BENCH_SPECIALS = 15,
    ASK_BENCH_TAX = 2,
    ASK_BENCH_UNIT = 1
};

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_RECORD_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} ask_bench_book;

typedef struct ask_bench_request {
    uint16_t kind;
    const void *fixed;
    uint32_t bytes;
} ask_bench_request;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    const items_menu *menu;
} ask_bench_scene;

bool pos_ask_bench_open(void);
bool pos_ask_bench_reset(void);
evtest_kit *pos_ask_bench_kit(void);
const items_menu *ask_bench_menu(void);
bool pos_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
bool ask_bench_group(uint32_t group, const char *name);
bool ask_bench_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name);
bool ask_bench_retired(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name);
bool ask_bench_menu_of_old_fixture(void);
bool ask_bench_category_add(uint32_t change, uint32_t key, const char *name);
bool ask_bench_category_failed(uint32_t change, const char *reason);
bool ask_bench_category_listed(uint32_t group);
bool ask_bench_category_gone(uint32_t group);
void ask_bench_copy(char *field, uint32_t bytes, const char *text);

call_request pos_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc pos_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc pos_ask_bench_ask(uint16_t tool, const char *arguments);
bool ask_bench_products_is(uint16_t tool, const char *arguments, const pos_answered_products *answered,
                           const char *text);
bool ask_bench_categories_is(uint16_t tool, const char *arguments, const pos_answered_categories *answered,
                             const char *text);
bool pos_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool pos_ask_bench_broken(uint16_t tool, const char *arguments);
bool pos_ask_bench_request_is(uint16_t tool, const char *arguments, const ask_bench_request *request);
bool ask_bench_change_is(uint16_t tool, const char *arguments, const pos_request_change *request);
bool ask_bench_add_is(uint16_t tool, const char *arguments, const pos_request_add *request);
bool ask_bench_category_add_is(uint16_t tool, const char *arguments, const pos_request_category_add *request);
bool ask_bench_category_change_is(uint16_t tool, const char *arguments, const pos_request_category_change *request);
bool ask_bench_discard_is(uint16_t tool, const char *arguments, const pos_request_category_discard *request);
uint32_t pos_ask_bench_outputs(void);
uint16_t pos_ask_bench_output_kind(uint32_t index);
bool pos_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
void pos_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif
