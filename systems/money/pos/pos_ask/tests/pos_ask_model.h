#ifndef SYSTEMS_MONEY_POS_POS_ASK_TESTS_POS_ASK_MODEL_H
#define SYSTEMS_MONEY_POS_POS_ASK_TESTS_POS_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum { MODEL_JSON_CAP = 2048, MODEL_RECORD_CAP = 512, MODEL_SELECTORS = 12, MODEL_NAMES = 10 };

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG, MODEL_TEXT };

typedef struct model_pick {
    const char *json;
    const char *text;
    uint64_t number;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_call {
    uint16_t tool;
    bool unknown;
    bool unknown_first;
    const model_pick *product;
    const model_pick *name;
    const model_pick *category;
    const model_pick *price_eur;
    const model_pick *price_cents;
    const model_pick *tax_group;
    const model_pick *unit;
    const model_pick *search;
    const model_pick *retired;
    const model_pick *offset;
    const model_pick *order;
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint32_t bytes;
    unsigned char payload[MODEL_RECORD_CAP];
} model_expect;

typedef struct model_removal {
    uint8_t reason;
    uint32_t group;
} model_removal;

extern const char *const model_group_names[MODEL_NAMES];

void pos_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t pos_ask_model_json(const model_call *call, char *json, size_t capacity);
void pos_ask_model_expect_of(const model_call *call, const call_request *prefix, const items_menu *menu, model_expect *want);

const char *model_unknown_text(uint16_t tool);
bool pos_ask_model_name_of(const model_pick *pick, const char **text, size_t *length);
bool model_search_of(const model_pick *pick, const char **text, size_t *length);
uint32_t model_category(const items_menu *menu, const char *text);
uint32_t model_product(const items_menu *menu, uint64_t number);
model_removal pos_ask_model_remove(const items_menu *menu, uint32_t group);

#endif
