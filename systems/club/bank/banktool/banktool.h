#ifndef BANKTOOL_H
#define BANKTOOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/ledger/ledger.h"
#include "systems/club/money/sales/sales.h"

enum {
    BANKTOOL_TEXT_BUDGET = 24000,
    BANKTOOL_NOT_SHOWN_RESERVE = 128,
    BANKTOOL_RANGE_MAX_NIGHTS = 62,
    BANKTOOL_DEFAULT_NIGHTS = 7,
    BANKTOOL_PAGE_LINES = 50,
    BANKTOOL_INVOICES_MAX = 16,
    BANKTOOL_TXNS_SHOWN = 50,
    BANKTOOL_FACTS_CAP = 8,
    BANKTOOL_DUE_DAYS_MAX = 366,
    BANKTOOL_PAID_DAYS_BACK = 366,
    BANKTOOL_TOOLCTX_LIMIT = 1048576
};

typedef struct {
    club_env_t env;
    invoices_requests_t invoice_requests;
    cardpay_match_t match;
    const cardpay_night_t *viva_nights[BANKTOOL_RANGE_MAX_NIGHTS];
    const sales_night_t *fiscal_nights[BANKTOOL_RANGE_MAX_NIGHTS];
    const payreq_record_t *requests[BANKTOOL_PAGE_LINES];
    const wallet_payee_t *payees[WALLET_BENEFICIARIES_CAP];
    const wallet_balance_t *balances[WALLET_WALLETS_CAP];
    const wallet_txn_t *txns[BANKTOOL_TXNS_SHOWN];
    uint32_t invoices[BANKTOOL_INVOICES_MAX];
    ev_t facts[BANKTOOL_FACTS_CAP];
    char reason[PAYREQ_REASON_MAX];
} banktool_ctx_t;

_Static_assert(sizeof(banktool_ctx_t) <= BANKTOOL_TOOLCTX_LIMIT, "the context fits the root's tool memory");
_Static_assert(BANKTOOL_FACTS_CAP >= PAYREQ_MAX_EMIT, "every fact of one command is read back");

extern const club_toolset_t banktool_toolset;
#endif
