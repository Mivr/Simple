#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_VIEW_CARD_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_VIEW_CARD_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum { VIEW_CARD_SHAPE_HEAD = 1, VIEW_CARD_SHAPE_LINE = 2, VIEW_CARD_SHAPE_TEXT = 3 };

enum {
    VIEW_CARD_KEY_TEXT = 1,
    VIEW_CARD_KEY_DATE = 2,
    VIEW_CARD_KEY_TIME = 3,
    VIEW_CARD_KEY_WEEKDAY = 4,
    VIEW_CARD_KEY_AMOUNT = 5,
    VIEW_CARD_KEY_NUMBER = 6,
    VIEW_CARD_KEY_ID = 7,
    VIEW_CARD_KEY_NAME = 8,
    VIEW_CARD_KEY_IBAN = 9,
    VIEW_CARD_KEY_NOTE = 10,
    VIEW_CARD_KEY_OFFSET = 11,
    VIEW_CARD_KEY_TERMINAL = 12,
    VIEW_CARD_KEY_TYPE = 13
};

enum { VIEW_CARD_TOOL_CARD_INCOME = 0, VIEW_CARD_TOOL_WALLET = 1 };

enum {
    VIEW_CARD_TEXT_BUDGET = 24000,
    VIEW_CARD_NOT_SHOWN_RESERVE = 128,
    VIEW_CARD_RANGE_NIGHTS = 62,
    VIEW_CARD_TXNS_SHOWN = 50,
    VIEW_CARD_UTC_OFFSET_S = 7200,
    VIEW_CARD_LAST_DAY = 84005,
    VIEW_CARD_CURRENCY_EUR = 978,
    VIEW_CARD_MICROSECONDS = 1000000
};

typedef struct view_card_scratch {
    cardpay_match match;
    const money_bank_night *viva_nights[VIEW_CARD_RANGE_NIGHTS];
    const money_sales_shared_night *fiscal_nights[VIEW_CARD_RANGE_NIGHTS];
    const wallet_payee *payees[WALLET_PAYEES_CAP];
    const bank_wallet_balance *balances[WALLET_WALLETS_CAP];
    const bank_wallet_txn *txns[VIEW_CARD_TXNS_SHOWN];
} view_card_scratch;

_Static_assert(sizeof(view_card_scratch) == 23072, "the view scratch is 23,072 bytes");

extern const ev_module view_card_module;

#endif
