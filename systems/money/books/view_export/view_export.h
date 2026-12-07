#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_VIEW_EXPORT_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_VIEW_EXPORT_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/fiscal/fiscal.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VIEW_EXPORT_SHAPE_LINE = 1, VIEW_EXPORT_SHAPE_TEXT = 2 };

enum {
    VIEW_EXPORT_KEY_TEXT = 1,
    VIEW_EXPORT_KEY_DATE = 2,
    VIEW_EXPORT_KEY_AMOUNT = 3,
    VIEW_EXPORT_KEY_NUMBER = 4,
    VIEW_EXPORT_KEY_NAME = 5,
    VIEW_EXPORT_KEY_LABEL = 6,
    VIEW_EXPORT_KEY_NOTE = 7
};

enum { VIEW_EXPORT_TOOL = 18 };

enum {
    VIEW_EXPORT_TEXT_BUDGET = 24000,
    VIEW_EXPORT_NOT_SHOWN_RESERVE = 128,
    VIEW_EXPORT_UTC_OFFSET_S = 7200,
    VIEW_EXPORT_STATEMENTS = 64,
    VIEW_EXPORT_EXPLAINED_BYTES = 2048,
    VIEW_EXPORT_LINE_MATCHES = 8,
    VIEW_EXPORT_ENTRY_MATCHES = 8,
    VIEW_EXPORT_PAID_MATCHES = 4,
    VIEW_EXPORT_PAIR_MATCHES = 4,
    VIEW_EXPORT_TRANSFER_DAYS = 7,
    VIEW_EXPORT_EXTENSION_MAX = 8,
    VIEW_EXPORT_CURRENCY_BGN = 975
};

typedef struct view_export_scratch {
    char explained[VIEW_EXPORT_EXPLAINED_BYTES];
    uint32_t matches[RECON_MATCH_MEMBERS_MAX];
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    const recon_member *inner[RECON_MATCH_MEMBERS_MAX];
} view_export_scratch;

_Static_assert(sizeof(view_export_scratch) == 2688, "the view scratch is 2,688 bytes");

extern const ev_module view_export_module;

#endif
