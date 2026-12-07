#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_VIEW_PNL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_VIEW_PNL_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VIEW_PNL_SHAPE_LINE = 1, VIEW_PNL_SHAPE_TEXT = 2 };

enum {
    VIEW_PNL_KEY_TEXT = 1,
    VIEW_PNL_KEY_DATE = 2,
    VIEW_PNL_KEY_AMOUNT = 3,
    VIEW_PNL_KEY_NUMBER = 4,
    VIEW_PNL_KEY_NAME = 5
};

enum { VIEW_PNL_TOOL_CLASS = 16, VIEW_PNL_TOOL_PNL = 17 };

enum {
    VIEW_PNL_LABEL_COLUMN = 35,
    VIEW_PNL_FIGURE_COLUMN = 10,
    VIEW_PNL_LAST_DAY = 84005,
    VIEW_PNL_UTC_OFFSET_S = 7200,
    VIEW_PNL_EIK_SHORT = 9,
    VIEW_PNL_EIK_LONG = 13,
    VIEW_PNL_SEEN_CAP = 512,
    VIEW_PNL_REGISTERS = 3,
    VIEW_PNL_UNDOCUMENTED_KINDS = 3,
    VIEW_PNL_CLASS_SLOTS = MONTHEND_CLASSES + 1
};

typedef struct view_pnl_scratch {
    uint32_t seen[VIEW_PNL_SEEN_CAP];
} view_pnl_scratch;

_Static_assert(sizeof(view_pnl_scratch) == 2048, "the view scratch is 2,048 bytes");
_Static_assert(VIEW_PNL_REGISTERS == BOOKS_REGISTER_OTHER, "one register month per register kind");
_Static_assert(VIEW_PNL_CLASS_SLOTS == BOOKS_CLASS_MAX + 1, "one slot per class and one for none");

extern const ev_module view_pnl_module;

#endif
