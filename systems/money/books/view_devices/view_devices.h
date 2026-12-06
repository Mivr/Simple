#ifndef SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_VIEW_DEVICES_H
#define SYSTEMS_MONEY_BOOKS_VIEW_DEVICES_VIEW_DEVICES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    VIEW_DEVICES_SHAPE_HEAD = 1,
    VIEW_DEVICES_SHAPE_TEXT = 2
};

enum {
    VIEW_DEVICES_KEY_TEXT = 1,
    VIEW_DEVICES_KEY_DATE = 2,
    VIEW_DEVICES_KEY_AMOUNT = 3,
    VIEW_DEVICES_KEY_NUMBER = 4,
    VIEW_DEVICES_KEY_LABEL = 5,
    VIEW_DEVICES_KEY_SERIAL = 6
};

enum {
    VIEW_DEVICES_TOOL_LIST = 12,
    VIEW_DEVICES_TOOL_SET = 13,
    VIEW_DEVICES_TOOL_REPORT = 14,
    VIEW_DEVICES_TOOL_MONTH = 15,
    VIEW_DEVICES_FIRST_TOOL = VIEW_DEVICES_TOOL_LIST,
    VIEW_DEVICES_LAST_TOOL = VIEW_DEVICES_TOOL_MONTH
};

enum {
    VIEW_DEVICES_REFUSAL_LABEL_TAKEN = 1,
    VIEW_DEVICES_REFUSAL_SERIAL_TAKEN = 2,
    VIEW_DEVICES_REFUSAL_PRINTED_ONLY = 3,
    VIEW_DEVICES_MONTHS_SHOWN = 3,
    VIEW_DEVICES_LAST_DAY = 84005,
    VIEW_DEVICES_CURRENCY_EUR = 978,
    VIEW_DEVICES_CURRENCY_BGN = 975,
    VIEW_DEVICES_REVIEW_BITS = 8
};

_Static_assert(VIEW_DEVICES_FIRST_TOOL >= BOOKS_FAMILY_TOOLS, "the device tools are month-end tools");
_Static_assert(VIEW_DEVICES_LAST_TOOL < BOOKS_TOOLS, "the device tools are inside the books family");

extern const ev_module view_devices_module;

#endif
