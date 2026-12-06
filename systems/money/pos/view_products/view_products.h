#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_VIEW_PRODUCTS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { VIEW_PRODUCTS_SHAPE_HEAD = 1, VIEW_PRODUCTS_SHAPE_LINE = 2, VIEW_PRODUCTS_SHAPE_TEXT = 3 };

enum {
    VIEW_PRODUCTS_KEY_TEXT = 1,
    VIEW_PRODUCTS_KEY_NUMBER = 2,
    VIEW_PRODUCTS_KEY_ID = 3,
    VIEW_PRODUCTS_KEY_PRICE = 4,
    VIEW_PRODUCTS_KEY_NAME = 5,
    VIEW_PRODUCTS_KEY_REASON = 6,
    VIEW_PRODUCTS_KEY_GROUP = 7,
    VIEW_PRODUCTS_KEY_INVENTORY = 8,
    VIEW_PRODUCTS_KEY_OFFSET = 9
};

enum { VIEW_PRODUCTS_TEXT_BUDGET = 24000, VIEW_PRODUCTS_CLOSING_RESERVE = 128 };

typedef struct view_products_scratch {
    uint32_t keys[POS_ITEMS_CAP];
} view_products_scratch;

_Static_assert(sizeof(view_products_scratch) == 2048, "the view scratch is 2,048 bytes");

extern const ev_module view_products_module;

#endif
