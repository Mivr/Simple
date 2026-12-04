#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

const char card_ice_id[] = "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d";
const char card_stools_id[] = "c4a07b21-5e6f-4a1b-9c2d-3e4f5a6b7c8d";
const char card_ice_iban[] = "BG95EXMP12341012345678";
const char card_sound_id[] = "9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f";
const char card_sound_iban[] = "BG73TEST56781098765432";
const char card_other_iban[] = "BG15XMPL98765432109876";

static const ev_fold *fold_of(const ev_module *module, uint16_t kind) {
    const ev_selector *selector = &module->selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static bool fold_into(const ev_module *module, void *state, uint16_t kind, const void *bytes) {
    const ev_fold *fold = fold_of(module, kind);
    ev_head head = {.len = fold == NULL ? 0u : fold->least, .kind = kind, .seq = 1, .time_us = 1};
    if (fold == NULL) return false;
    fold->fold(state, &head, bytes);
    return true;
}

bank_cardpay_sale card_sale_of(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    bank_cardpay_sale sale;
    memset(&sale, 0, sizeof sale);
    memcpy(sale.sale_id, &number, sizeof number);
    sale.sale_id[8] = 0xA5;
    sale.sale_id[BANK_ID_BYTES - 1u] = 0xC4;
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, CARD_UTC_OFFSET);
    sale.amount_cents = amount_cents;
    sale.terminal = CARD_TERMINAL;
    sale.status = BANK_SALE_FINISHED;
    sale.type = MONEY_BANK_TYPE_CHARGE;
    sale.flags = BANK_SALE_TILL;
    return sale;
}

bool card_put_sale(const bank_cardpay_sale *sale) {
    return fold_into(&money_bank_module, card_bank(), BANK_CARDPAY_SALE_SET, sale);
}

bool card_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    bank_cardpay_sale sale = card_sale_of(number, ins_utc, amount_cents);
    return card_put_sale(&sale);
}

bool card_viva_up_to(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return fold_into(&money_bank_module, card_bank(), BANK_CARDPAY_TAKEN_UP_TO, &mark);
}

money_sales_receipt card_receipt_of(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents) {
    money_sales_receipt made;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = eutime_night(complete_utc, CARD_UTC_OFFSET);
    made.complete_utc = complete_utc;
    made.card_cents = card_cents;
    made.tip_cents = tip_cents;
    made.reg = MONEY_REG_BAR;
    made.status = MONEY_RECEIPT_COMPLETE;
    made.kind = MONEY_RECEIPT_SALE;
    return made;
}

bool card_put_receipt(const money_sales_receipt *receipt) {
    return fold_into(&money_sales_shared_module, card_sales(), MONEY_SALES_RECEIPT_SET, receipt);
}

bool card_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents) {
    money_sales_receipt made = card_receipt_of(receipt, complete_utc, card_cents, tip_cents);
    return card_put_receipt(&made);
}

bool card_receipts_up_to(int64_t up_to_utc) {
    money_sales_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.up_to_utc = up_to_utc;
    return fold_into(&money_sales_shared_module, card_sales(), MONEY_SALES_TAKEN_UP_TO, &mark);
}

bool card_put_balance(const bank_wallet_balance *balance) {
    return fold_into(&wallet_module, card_wallet(), BANK_WALLET_BALANCE_SET, balance);
}

bool card_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary) {
    bank_wallet_balance balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.amount_cents = amount_cents;
    balance.available_cents = amount_cents;
    balance.changed_utc = card_local("2026-11-30", 14, 5);
    balance.currency = currency;
    balance.primary = primary;
    return card_put_balance(&balance);
}

bool card_payee_named(const char *account, uint8_t field, core_str_t text) {
    bank_wallet_name name;
    memset(&name, 0, sizeof name);
    if (!wallet_id_from_text(core_str_from_cstr(account), name.account) || text.len > BANK_NAME_MAX) return false;
    name.field = field;
    name.len = (uint8_t)text.len;
    memcpy(name.text, text.ptr, text.len);
    return fold_into(&wallet_module, card_wallet(), BANK_WALLET_BENEFICIARY_NAMED, &name);
}

bool card_payee_flagged(const char *account, const char *iban, uint8_t flags) {
    bank_wallet_beneficiary payee;
    memset(&payee, 0, sizeof payee);
    if (!wallet_id_from_text(core_str_from_cstr(account), payee.account)) return false;
    payee.iban_len = (uint8_t)strlen(iban);
    memcpy(payee.iban, iban, payee.iban_len);
    payee.flags = flags;
    payee.currency = VIEW_CARD_CURRENCY_EUR;
    return fold_into(&wallet_module, card_wallet(), BANK_WALLET_BENEFICIARY_SET, &payee);
}

bool card_payee(const char *account, const char *iban, const char *friendly, const char *name, bool archived) {
    uint8_t flags = archived ? BANK_BENEFICIARY_ARCHIVED : 0;
    if (!card_payee_flagged(account, iban, flags)) return false;
    return card_payee_named(account, BANK_NAME_FRIENDLY, core_str_from_cstr(friendly)) &&
           card_payee_named(account, BANK_NAME_BENEFICIARY, core_str_from_cstr(name));
}

bool card_put_txn(const bank_wallet_txn *txn) {
    return fold_into(&wallet_module, card_wallet(), BANK_WALLET_TXN_SET, txn);
}

bool card_txn(uint32_t seed, int64_t created_utc, int64_t amount_cents, const char *note) {
    bank_wallet_txn txn;
    size_t length = strlen(note);
    memset(&txn, 0, sizeof txn);
    memcpy(txn.txn_id, &seed, sizeof seed);
    txn.txn_id[BANK_ID_BYTES - 1u] = 0x7E;
    txn.created_utc = created_utc;
    txn.amount_cents = amount_cents;
    txn.balance_after_cents = 100000;
    txn.wallet = 100000000001u;
    txn.subtype = 3;
    txn.type = 2;
    txn.text_len = (uint8_t)length;
    memcpy(txn.text, note, length);
    return card_put_txn(&txn);
}
