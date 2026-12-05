#include "systems/money/bank/catalog/bank_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_entry *const bank_entries[] = {
    &bank_cardpay_put_sale_entry, &bank_cardpay_put_taken_up_to_entry, &bank_cardpay_sale_set_entry,
    &bank_cardpay_taken_up_to_entry, &bank_cardpay_rejected_entry, &bank_wallet_put_balance_entry,
    &bank_wallet_put_beneficiary_entry, &bank_wallet_put_beneficiary_name_entry, &bank_wallet_put_txn_entry,
    &bank_wallet_balance_set_entry, &bank_wallet_beneficiary_set_entry, &bank_wallet_beneficiary_named_entry,
    &bank_wallet_txn_set_entry, &bank_wallet_rejected_entry, &bank_payreq_request_entry,
    &bank_payreq_mark_paid_entry, &bank_payreq_cancel_entry, &bank_payreq_added_entry,
    &bank_payreq_reason_set_entry, &bank_payreq_payment_marked_entry, &bank_payreq_cancel_recorded_entry,
    &bank_payreq_rejected_entry, &bank_answered_card_entry, &bank_answered_requests_entry,
    &bank_raise_refused_entry, &clock_tick_entry, &call_asked_entry, &call_reply_entry, &declare_row_entry, &clock_wake_entry};

static const ev_catalog *const bank_libraries[] = {&clock_library, &call_library, &declare_library};

const ev_catalog bank_catalog = {
    .name = "money.bank",
    .scope = BANK_SCOPE,
    .entries = bank_entries,
    .entry_count = sizeof bank_entries / sizeof bank_entries[0],
    .libraries = bank_libraries,
    .library_count = sizeof bank_libraries / sizeof bank_libraries[0],
};
