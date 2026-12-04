#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_INVOICES_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_INVOICES_H

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    INVOICES_HANDLED_VAT_NO_MIN = 4,
    INVOICES_HANDLED_MASK_TEXTS = 0x0025,
    INVOICES_HANDLED_MASK_PAYMENT = 0x580A,
    INVOICES_HANDLED_ENTRY_MAX = INVOICES_LEDGER_ENTRY_MAX
};

_Static_assert(INVOICES_LEDGER_ENTRY_MAX == LEDGER_SHARED_ENTRIES_CAP, "a cash entry of a link is a ledger entry");
_Static_assert(MONEY_INVOICES_REQUEST_REQUESTED == (int)MONEY_BANK_REQUESTED, "the request states agree");
_Static_assert(MONEY_INVOICES_REQUEST_PAID == (int)MONEY_BANK_PAID, "the request states agree");
_Static_assert(MONEY_INVOICES_REQUEST_CANCELLED == (int)MONEY_BANK_CANCELLED, "the request states agree");

extern const ev_module invoices_module;

#endif
