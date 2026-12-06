#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_VIEW_CATEGORIES_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_VIEW_CATEGORIES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { VIEW_CATEGORIES_SHAPE_HEAD = 1, VIEW_CATEGORIES_SHAPE_LINE = 2, VIEW_CATEGORIES_SHAPE_TEXT = 3 };

enum {
    VIEW_CATEGORIES_KEY_TEXT = 1,
    VIEW_CATEGORIES_KEY_NUMBER = 2,
    VIEW_CATEGORIES_KEY_ID = 3,
    VIEW_CATEGORIES_KEY_PRICE = 4,
    VIEW_CATEGORIES_KEY_NAME = 5,
    VIEW_CATEGORIES_KEY_REASON = 6,
    VIEW_CATEGORIES_KEY_GROUP = 7,
    VIEW_CATEGORIES_KEY_ORDER = 8,
    VIEW_CATEGORIES_KEY_STAND = 9
};

enum { VIEW_CATEGORIES_TEXT_BUDGET = 24000, VIEW_CATEGORIES_CLOSING_RESERVE = 128 };

typedef struct view_categories_scratch {
    uint32_t keys[POS_ITEMS_CAP];
} view_categories_scratch;

_Static_assert(sizeof(view_categories_scratch) == 2048, "the view scratch is 2,048 bytes");

extern const ev_module view_categories_module;

#endif
