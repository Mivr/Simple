#ifndef SYSTEMS_MONEY_BANK_BANK_ASK_BANK_ASK_H
#define SYSTEMS_MONEY_BANK_BANK_ASK_BANK_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"

enum { BANK_ASK_ARENA_BYTES = 262144, BANK_ASK_TEXT_BYTES = 4096 };

enum {
    BANK_ASK_TOOL_CARD_INCOME = 0,
    BANK_ASK_TOOL_WALLET = 1,
    BANK_ASK_TOOL_REQUEST_PAYMENT = 2,
    BANK_ASK_TOOL_LIST_REQUESTS = 3,
    BANK_ASK_TOOL_MARK_PAID = 4,
    BANK_ASK_TOOL_CANCEL_REQUEST = 5
};

enum {
    BANK_ASK_RANGE_NIGHTS_MAX = 62,
    BANK_ASK_DEFAULT_SPAN = 6,
    BANK_ASK_DUE_DAYS_MAX = 366,
    BANK_ASK_PAID_DAYS_BACK = 366,
    BANK_ASK_INVOICE_ID_MAX = 999999999,
    BANK_ASK_SHOWN_DAY_MAX = 84005,
    BANK_ASK_UTC_OFFSET_S = 7200,
    BANK_ASK_MICROSECONDS = 1000000
};

typedef struct bank_ask_scratch {
    _Alignas(16) unsigned char arena[BANK_ASK_ARENA_BYTES];
    char text[BANK_ASK_TEXT_BYTES];
} bank_ask_scratch;

_Static_assert(sizeof(bank_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(BANK_ASK_TEXT_BYTES <= BANK_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(BANK_ASK_TOOL_CANCEL_REQUEST + 1 == BANK_TOOLS, "one ask per tool row of bank_table");
_Static_assert(BANK_REQUESTS_MAX == 2048, "the request_id and offset texts say 2048");
_Static_assert(BANK_PAYMENTS_OFFSET_MAX == 1024, "the offset text of get_card_income says 1024");
_Static_assert(BANK_INVOICES_MAX == 16, "the invoice_ids text says 16");
_Static_assert(BANK_REASON_MAX == 140, "the reason text says 140 bytes");
_Static_assert(BANK_REQUEST_MAX_CENTS == 10000000, "the amount text says 100000");

extern const ev_module bank_ask_module;

#endif
