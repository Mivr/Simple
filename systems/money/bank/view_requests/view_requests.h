#ifndef SYSTEMS_MONEY_BANK_VIEW_REQUESTS_VIEW_REQUESTS_H
#define SYSTEMS_MONEY_BANK_VIEW_REQUESTS_VIEW_REQUESTS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/bank_lines/bank_lines.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VIEW_REQUESTS_TOOL_REQUEST_PAYMENT = 2,
    VIEW_REQUESTS_TOOL_LIST = 3,
    VIEW_REQUESTS_TOOL_MARK_PAID = 4,
    VIEW_REQUESTS_TOOL_CANCEL = 5
};

enum {
    VIEW_REQUESTS_PAGE = 50,
    VIEW_REQUESTS_UTC_OFFSET_S = 7200,
    VIEW_REQUESTS_MICROSECONDS = 1000000
};

typedef struct view_requests_scratch {
    const money_bank_request *page[VIEW_REQUESTS_PAGE];
} view_requests_scratch;

_Static_assert(sizeof(view_requests_scratch) == 400, "the view scratch is 400 bytes");

extern const ev_module view_requests_module;

#endif
