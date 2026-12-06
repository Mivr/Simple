#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/pos/catalog/catalog.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char example_iban[] = "BG80BNBG96611020345678";

static void fill_id(uint8_t identifier[CLUB_ID_BYTES], unsigned number) {
    memset(identifier, 0, CLUB_ID_BYTES);
    identifier[0] = 0xb7;
    identifier[CLUB_ID_BYTES - 1u] = (uint8_t)number;
}

void fx_card_sale(unsigned number, int32_t night, int32_t amount, int32_t tip) {
    cardpay_sale_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.sale_id, number);
    payload.ins_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + 4000 + (int64_t)number;
    payload.night = night;
    payload.amount_cents = amount;
    payload.tip_cents = tip;
    payload.commission_cents = amount / 50;
    payload.terminal = 7001;
    payload.status = CARDPAY_STATUS_FINISHED;
    payload.type = 1;
    payload.flags = CARDPAY_FLAG_TILL;
    fx_fact(CARDPAY_SALE_SET, &payload, sizeof payload);
}

void fx_card_taken_up_to(int64_t utc) {
    cardpay_taken_up_to_t payload = {utc};
    fx_fact(CARDPAY_TAKEN_UP_TO, &payload, sizeof payload);
}

void fx_card_rejected(unsigned number, int32_t night) {
    cardpay_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.sale, number);
    payload.night = night;
    payload.command = CARDPAY_PUT_TAKEN_UP_TO;
    payload.reason = CARDPAY_REJECT_BAD_TIME;
    fx_fact(CARDPAY_REJECTED, &payload, sizeof payload);
}

void fx_wallet_balance(uint64_t wallet, int64_t amount, int64_t available) {
    wallet_balance_t payload;
    memset(&payload, 0, sizeof payload);
    payload.wallet = wallet;
    payload.amount_cents = amount;
    payload.available_cents = available;
    payload.overdraft_cents = 500;
    payload.changed_utc = FX_FIRST_NIGHT;
    payload.currency = 978;
    payload.primary = 1;
    fx_fact(WALLET_BALANCE_SET, &payload, sizeof payload);
}

void fx_wallet_payee(unsigned number, const char *name, const char *friendly) {
    wallet_beneficiary_t payee;
    wallet_name_t text;
    memset(&payee, 0, sizeof payee);
    fill_id(payee.account, number);
    memcpy(payee.iban, example_iban, strlen(example_iban));
    payee.iban_len = (uint8_t)strlen(example_iban);
    payee.currency = 978;
    fx_fact(WALLET_BENEFICIARY_SET, &payee, sizeof payee);
    memset(&text, 0, sizeof text);
    fill_id(text.account, number);
    text.field = WALLET_NAME_BENEFICIARY;
    text.len = (uint8_t)strlen(name);
    memcpy(text.text, name, strlen(name));
    fx_fact(WALLET_BENEFICIARY_NAMED, &text, sizeof text);
    memset(&text, 0, sizeof text);
    fill_id(text.account, number);
    text.field = WALLET_NAME_FRIENDLY;
    text.len = (uint8_t)strlen(friendly);
    memcpy(text.text, friendly, strlen(friendly));
    fx_fact(WALLET_BENEFICIARY_NAMED, &text, sizeof text);
}

void fx_wallet_txn(unsigned number, uint64_t wallet, int64_t amount, const char *words) {
    wallet_txn_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.txn_id, number);
    payload.created_utc = FX_FIRST_NIGHT + (int64_t)number * 60;
    payload.amount_cents = amount;
    payload.balance_after_cents = 100000 + amount;
    payload.wallet = wallet;
    payload.subtype = 12;
    payload.type = 2;
    payload.text_len = (uint8_t)strlen(words);
    memcpy(payload.text, words, strlen(words));
    fx_fact(WALLET_TXN_SET, &payload, sizeof payload);
}

void fx_wallet_rejected(unsigned number) {
    wallet_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.record, number);
    payload.command = WALLET_PUT_TXN;
    payload.reason = WALLET_REJECT_BAD_AMOUNT;
    fx_fact(WALLET_REJECTED, &payload, sizeof payload);
}

void fx_payreq_added(uint32_t request, int32_t amount, const char *reason) {
    payreq_request_t payload;
    textparts_part_t part;
    core_str_t text = {reason, strlen(reason)};
    memset(&payload, 0, sizeof payload);
    payload.request = request;
    payload.requested_by = 3;
    payload.requested_utc = FX_FIRST_NIGHT;
    payload.amount_cents = amount;
    payload.due_day = FX_FIRST_DAY + 7;
    payload.reason_len = (uint16_t)strlen(reason);
    payload.iban_len = (uint8_t)strlen(example_iban);
    memcpy(payload.iban, example_iban, strlen(example_iban));
    fx_fact(PAYREQ_ADDED, &payload, sizeof payload);
    for (size_t index = 0; index < textparts_count(text); index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        club_id_from_u32(part.owner, request);
        part.field = PAYREQ_FIELD_REASON;
        fx_fact(PAYREQ_REASON_SET, &part, sizeof part);
    }
}

void fx_payreq_paid(uint32_t request, unsigned wallet_txn) {
    payreq_paid_t payload;
    memset(&payload, 0, sizeof payload);
    payload.request = request;
    payload.marked_by = 4;
    payload.marked_utc = FX_FIRST_NIGHT + 3600;
    payload.paid_day = FX_FIRST_DAY;
    payload.paid_by = PAYREQ_PAID_BY_WALLET;
    fill_id(payload.txn, wallet_txn);
    fx_fact(PAYREQ_PAYMENT_MARKED, &payload, sizeof payload);
}

void fx_payreq_rejected(uint32_t request) {
    payreq_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.request = request;
    payload.command = PAYREQ_CANCEL;
    payload.reason = PAYREQ_REJECT_UNKNOWN;
    fx_fact(PAYREQ_REJECTED, &payload, sizeof payload);
}

void fx_pos_group(uint32_t group, const char *name) {
    pos_group_t payload;
    memset(&payload, 0, sizeof payload);
    payload.group = group;
    memcpy(payload.name, name, strlen(name));
    fx_fact(POS_GROUP_SET, &payload, sizeof payload);
}

void fx_pos_category(uint32_t group, int32_t order, const char *stand) {
    pos_category_set_t payload;
    memset(&payload, 0, sizeof payload);
    payload.group = group;
    payload.order = order;
    payload.stand = 2;
    payload.flags = POS_CATEGORY_FLAG_LISTED;
    memcpy(payload.stand_name, stand, strlen(stand));
    fx_fact(POS_CATEGORY_SET, &payload, sizeof payload);
}

void fx_pos_item(uint32_t key, uint32_t pos_id, int32_t price, const char *name) {
    pos_item_set_t set;
    pos_item_named_t named;
    memset(&set, 0, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    set.price_cents = price;
    set.tax_group = 2;
    set.unit = 1;
    set.groups[0] = 3;
    set.n_groups = 1;
    memcpy(set.inv, "ITEM-0001", 9);
    fx_fact(POS_ITEM_SET, &set, sizeof set);
    memset(&named, 0, sizeof named);
    named.key = key;
    memcpy(named.name, name, strlen(name));
    fx_fact(POS_ITEM_NAMED, &named, sizeof named);
}

void fx_pos_change(uint32_t change, uint32_t key, int32_t price, const char *name) {
    pos_change_set_t set;
    pos_change_named_t named;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.key = key;
    set.price_cents = price;
    set.kind = POS_CHANGE_UPDATE;
    set.mask = POS_FIELD_NAME | POS_FIELD_PRICE;
    fx_fact(POS_CHANGE_SET, &set, sizeof set);
    memset(&named, 0, sizeof named);
    named.change = change;
    memcpy(named.name, name, strlen(name));
    fx_fact(POS_CHANGE_NAMED, &named, sizeof named);
}

void fx_pos_rejected(uint32_t key) {
    pos_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.command = POS_PUT_ITEM;
    payload.reason = POS_REJECT_BAD_PRICE;
    payload.key = key;
    fx_fact(POS_REJECTED, &payload, sizeof payload);
}
