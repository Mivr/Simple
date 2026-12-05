#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

enum { NONE = MONEY_CONVERT_NO_COMMAND };

static const money_convert_row ROWS[] = {
    {OLD_SALES_RECEIPT_SET, sizeof(old_sales_receipt_t), MONEY_SALES_RECEIPT_SET, NONE, 0, 0},
    {OLD_SALES_NIGHT_TOTALS_SET, sizeof(old_sales_night_totals_t), MONEY_SALES_NIGHT_TOTALS_SET, NONE, 0, 0},
    {OLD_SALES_NIGHT_TOTALS_DROPPED, sizeof(old_sales_night_totals_t), MONEY_SALES_NIGHT_TOTALS_DROPPED, NONE, 0, 0},
    {OLD_SALES_TAKEN_UP_TO, sizeof(old_sales_taken_up_to_t), MONEY_SALES_TAKEN_UP_TO, NONE, 0, 0},
    {OLD_SALES_REJECTED, sizeof(old_sales_rejected_t), MONEY_SALES_REJECTED, 8, OLD_SALES_PUT_RECEIPT, 3},
    {OLD_FORECAST_SET, sizeof(old_forecast_t), 0, NONE, 0, 0},
    {OLD_FORECAST_CLEARED, sizeof(old_forecast_night_id_t), MONEY_FORECAST_CLEARED, NONE, 0, 0},
    {OLD_FORECAST_REJECTED, sizeof(old_forecast_rejected_t), MONEY_FORECAST_REJECTED, 4, OLD_FORECAST_PUT, 2},
    {OLD_LEDGER_ENTRY_ADDED, sizeof(old_ledger_entry_t), 0, NONE, 0, 0},
    {OLD_LEDGER_TEXT_SET, sizeof(textparts_part_t), 0, NONE, 0, 0},
    {OLD_LEDGER_ENTRY_VOIDED, sizeof(old_ledger_void_t), 0, NONE, 0, 0},
    {OLD_LEDGER_COUNT_RECORDED, sizeof(old_ledger_count_t), 0, NONE, 0, 0},
    {OLD_LEDGER_REJECTED, sizeof(old_ledger_rejected_t), MONEY_LEDGER_REJECTED, 8, OLD_LEDGER_ADD_ENTRY, 6},
    {OLD_POS_ITEM_SET, sizeof(old_pos_item_set_t), POS_ITEM_SET, NONE, 0, 0},
    {OLD_POS_ITEM_NAMED, sizeof(old_pos_item_named_t), POS_ITEM_NAMED, NONE, 0, 0},
    {OLD_POS_ITEM_GONE, sizeof(old_pos_key_t), POS_ITEM_GONE, NONE, 0, 0},
    {OLD_POS_ITEM_DROPPED, sizeof(old_pos_key_t), POS_ITEM_DROPPED, NONE, 0, 0},
    {OLD_POS_GROUP_SET, sizeof(old_pos_group_t), POS_GROUP_SET, NONE, 0, 0},
    {OLD_POS_GROUP_DROPPED, sizeof(old_pos_group_id_t), POS_GROUP_DROPPED, NONE, 0, 0},
    {OLD_POS_CHANGE_SET, sizeof(old_pos_change_set_t), POS_CHANGE_SET, NONE, 0, 0},
    {OLD_POS_CHANGE_NAMED, sizeof(old_pos_change_named_t), POS_CHANGE_NAMED, NONE, 0, 0},
    {OLD_POS_CHANGE_APPLIED, sizeof(old_pos_change_applied_t), POS_CHANGE_APPLIED, NONE, 0, 0},
    {OLD_POS_CHANGE_FAILED, sizeof(old_pos_failure_t), POS_CHANGE_FAILED, NONE, 0, 0},
    {OLD_POS_REJECTED, sizeof(old_pos_rejected_t), POS_REJECTED, NONE, 0, 0},
    {OLD_POS_CATEGORY_SET, sizeof(old_pos_category_set_t), POS_CATEGORY_SET, NONE, 0, 0},
    {OLD_POS_CATEGORY_GONE, sizeof(old_pos_group_id_t), POS_CATEGORY_GONE, NONE, 0, 0},
    {OLD_POS_CATEGORY_CHANGE_SET, sizeof(old_pos_category_change_set_t), POS_CATEGORY_CHANGE_SET, NONE, 0, 0},
    {OLD_POS_CATEGORY_APPLIED, sizeof(old_pos_category_applied_t), POS_CATEGORY_APPLIED, NONE, 0, 0},
    {OLD_POS_CATEGORY_FAILED, sizeof(old_pos_failure_t), POS_CATEGORY_FAILED, NONE, 0, 0},
    {OLD_POS_CATEGORY_DROPPED, sizeof(old_pos_group_id_t), POS_CATEGORY_DROPPED, NONE, 0, 0},
    {OLD_CARDPAY_SALE_SET, sizeof(old_cardpay_sale_t), BANK_CARDPAY_SALE_SET, NONE, 0, 0},
    {OLD_CARDPAY_TAKEN_UP_TO, sizeof(old_cardpay_taken_up_to_t), BANK_CARDPAY_TAKEN_UP_TO, NONE, 0, 0},
    {OLD_CARDPAY_REJECTED, sizeof(old_cardpay_rejected_t), BANK_CARDPAY_REJECTED, 20, OLD_CARDPAY_PUT_SALE, 2},
    {OLD_WALLET_BALANCE_SET, sizeof(old_wallet_balance_t), BANK_WALLET_BALANCE_SET, NONE, 0, 0},
    {OLD_WALLET_BENEFICIARY_SET, sizeof(old_wallet_beneficiary_t), BANK_WALLET_BENEFICIARY_SET, NONE, 0, 0},
    {OLD_WALLET_BENEFICIARY_NAMED, sizeof(old_wallet_name_t), BANK_WALLET_BENEFICIARY_NAMED, NONE, 0, 0},
    {OLD_WALLET_TXN_SET, sizeof(old_wallet_txn_t), BANK_WALLET_TXN_SET, NONE, 0, 0},
    {OLD_WALLET_REJECTED, sizeof(old_wallet_rejected_t), BANK_WALLET_REJECTED, 16, OLD_WALLET_PUT_BALANCE, 4},
    {OLD_PAYREQ_ADDED, sizeof(old_payreq_request_t), 0, NONE, 0, 0},
    {OLD_PAYREQ_REASON_SET, sizeof(textparts_part_t), 0, NONE, 0, 0},
    {OLD_PAYREQ_PAYMENT_MARKED, sizeof(old_payreq_paid_t), 0, NONE, 0, 0},
    {OLD_PAYREQ_CANCEL_RECORDED, sizeof(old_payreq_cancel_t), 0, NONE, 0, 0},
    {OLD_PAYREQ_REJECTED, sizeof(old_payreq_rejected_t), BANK_PAYREQ_REJECTED, 4, OLD_PAYREQ_REQUEST, 4},
};

_Static_assert(sizeof ROWS / sizeof ROWS[0] == 43, "5 sales, 3 forecast, 5 ledger, 17 pos, 3 cardpay, 5 wallet, 5 payreq kinds");
_Static_assert(sizeof(old_sales_receipt_t) == sizeof(money_sales_receipt), "a receipt keeps its layout");
_Static_assert(sizeof(old_sales_night_totals_t) == sizeof(money_sales_night_totals), "totals keep their layout");
_Static_assert(sizeof(old_sales_taken_up_to_t) == sizeof(money_sales_mark), "a mark keeps its layout");
_Static_assert(sizeof(old_forecast_night_id_t) == sizeof(money_forecast_cleared), "a cleared night keeps its layout");
_Static_assert(sizeof(old_pos_item_set_t) == sizeof(pos_item_set), "an item keeps its layout");
_Static_assert(sizeof(old_pos_item_named_t) == sizeof(pos_item_named), "an item name keeps its layout");
_Static_assert(sizeof(old_pos_key_t) == sizeof(pos_key), "an item key keeps its layout");
_Static_assert(sizeof(old_pos_group_t) == sizeof(pos_group), "a group keeps its layout");
_Static_assert(sizeof(old_pos_group_id_t) == sizeof(pos_group_id), "a group id keeps its layout");
_Static_assert(sizeof(old_pos_change_set_t) == sizeof(pos_change_set), "a change keeps its layout");
_Static_assert(sizeof(old_pos_change_named_t) == sizeof(pos_change_named), "a change name keeps its layout");
_Static_assert(sizeof(old_pos_change_applied_t) == sizeof(pos_change_applied), "an applied change keeps its layout");
_Static_assert(sizeof(old_pos_failure_t) == sizeof(pos_failure), "a failure keeps its layout");
_Static_assert(sizeof(old_pos_rejected_t) == sizeof(pos_rejected), "a pos rejection keeps its layout");
_Static_assert(sizeof(old_pos_category_set_t) == sizeof(pos_category_set), "a category keeps its layout");
_Static_assert(sizeof(old_pos_category_change_set_t) == sizeof(pos_category_change_set), "a category change is kept");
_Static_assert(sizeof(old_pos_category_applied_t) == sizeof(pos_category_applied), "an applied category is kept");
_Static_assert(OLD_POS_CATEGORY_DROPPED - OLD_POS_ITEM_SET + 1 == OLD_POS_FACTS, "seventeen pos facts");
_Static_assert(POS_CATEGORY_DROPPED - POS_ITEM_SET + 1 == OLD_POS_FACTS, "the new pos facts in the old order");
_Static_assert(sizeof(old_cardpay_sale_t) == sizeof(bank_cardpay_sale), "a card sale keeps its layout");
_Static_assert(sizeof(old_cardpay_taken_up_to_t) == sizeof(bank_cardpay_mark), "a card mark keeps its layout");
_Static_assert(sizeof(old_wallet_balance_t) == sizeof(bank_wallet_balance), "a balance keeps its layout");
_Static_assert(sizeof(old_wallet_beneficiary_t) == sizeof(bank_wallet_beneficiary), "a beneficiary keeps its layout");
_Static_assert(sizeof(old_wallet_name_t) == sizeof(bank_wallet_name), "a name keeps its layout");
_Static_assert(sizeof(old_wallet_txn_t) == sizeof(bank_wallet_txn), "a transaction keeps its layout");

const money_convert_row *money_convert_row_of(uint16_t type) {
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        if (ROWS[index].old_type == type) return &ROWS[index];
    }
    return NULL;
}

bool money_convert_claims(uint16_t type) {
    return money_convert_row_of(type) != NULL;
}

void money_convert_reset(money_convert *money) {
    if (money != NULL) memset(money, 0, sizeof *money);
}

static convert_rc dispatch(money_convert *money, const convert_old *record, convert *frame) {
    uint16_t family = (uint16_t)(record->type & 0xFFF0u);
    if (record->type == OLD_FORECAST_SET) return money_convert_forecast(money, record, frame);
    if (family == OLD_LEDGER_ENTRY_ADDED) return money_convert_ledger(money, record, frame);
    if (family == OLD_PAYREQ_ADDED) return money_convert_payreq(money, record, frame);
    return CONVERT_UNMAPPED;
}

convert_rc money_convert_one(money_convert *money, const convert_old *record, convert *frame) {
    const money_convert_row *row = money_convert_row_of(record->type);
    if (row->command_at != MONEY_CONVERT_NO_COMMAND) return money_convert_rejected(money, record, frame);
    if (row->copy_kind == 0) return dispatch(money, record, frame);
    memcpy(money->payload, record->payload, row->old_bytes);
    return money_convert_rules(money, frame, row->copy_kind, row->old_bytes);
}

static convert_rc map_record(void *context, const convert_old *record, convert *frame) {
    money_convert *money = context;
    const money_convert_row *row = money_convert_row_of(record->type);
    convert_rc result = CONVERT_OK;
    if (row == NULL || record->version != MONEY_CONVERT_OLD_VERSION) return CONVERT_UNMAPPED;
    if (!money_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {
        return CONVERT_MAPPING;
    }
    if (money_convert_keeps(money, record)) return money_convert_take(money, record, frame);
    result = money_convert_flush(money, frame);
    if (result != CONVERT_OK) return result;
    return money_convert_one(money, record, frame);
}

static convert_rc map_flush(void *context, convert *frame) {
    return money_convert_flush(context, frame);
}

convert_mapping money_convert_mapping(money_convert *money) {
    convert_mapping mapping = {money_convert_claims, map_record, map_flush, money_convert_figures, money};
    return mapping;
}
