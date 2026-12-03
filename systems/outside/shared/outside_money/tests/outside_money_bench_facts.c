#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

static bool fold(uint16_t kind, const void *bytes, uint32_t length) {
    return outside_money_bench_fold(kind, bytes, length) == EVTEST_OK;
}

static void copy_text(char *place, size_t cap, const char *text) {
    size_t length = strlen(text);
    memset(place, 0, cap);
    memcpy(place, text, length < cap ? length : cap);
}

pos_group outside_money_bench_group(uint32_t group, const char *name, uint8_t flags) {
    pos_group made;
    memset(&made, 0, sizeof made);
    made.group = group;
    made.flags = flags;
    copy_text(made.name, sizeof made.name, name);
    return made;
}

bool outside_money_bench_group_set(uint32_t group, const char *name, uint8_t flags) {
    pos_group made = outside_money_bench_group(group, name, flags);
    return fold(OUTSIDE_FOREIGN_POS_GROUP_SET, &made, sizeof made);
}

bool outside_money_bench_listed(uint32_t group, int32_t order, uint8_t flags) {
    pos_category_set set;
    memset(&set, 0, sizeof set);
    set.group = group;
    set.order = order;
    set.flags = flags;
    return fold(OUTSIDE_FOREIGN_POS_CATEGORY_SET, &set, sizeof set);
}

bool outside_money_bench_menu(void) {
    return outside_money_bench_group_set(BENCH_HOT, "Hot drinks", 0) && outside_money_bench_group_set(BENCH_SOFT, "Soft", 0);
}

bool outside_money_bench_group_drop(uint16_t kind, uint32_t group) {
    pos_group_id dropped = {.group = group};
    return fold(kind, &dropped, sizeof dropped);
}

pos_category_change_set outside_money_bench_category(uint32_t change, uint32_t group, uint8_t kind, const char *name) {
    pos_category_change_set made;
    memset(&made, 0, sizeof made);
    made.change = change;
    made.rev = 1;
    made.group = group;
    made.kind = kind;
    made.mask = name[0] != 0 ? POS_CATEGORY_FIELD_NAME : 0;
    copy_text(made.name, sizeof made.name, name);
    return made;
}

bool outside_money_bench_category_set(const pos_category_change_set *change) {
    return fold(OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, change, sizeof *change);
}

bool outside_money_bench_category_add(uint32_t change, const char *name) {
    pos_category_change_set made = outside_money_bench_category(change, POS_GROUP_LOCAL + change, POS_CHANGE_ADD, name);
    return outside_money_bench_category_set(&made);
}

bool outside_money_bench_category_result(uint32_t change, uint32_t group, uint32_t pos_group, uint8_t outcome) {
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.group = group;
    applied.pos_group = pos_group;
    applied.outcome = outcome;
    return fold(OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

bool outside_money_bench_failure(uint16_t kind, uint32_t change, const char *reason) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = 1;
    copy_text(failure.reason, sizeof failure.reason, reason);
    return fold(kind, &failure, sizeof failure);
}

pos_change_set outside_money_bench_change(uint32_t change, uint32_t key, uint8_t kind, uint32_t group) {
    pos_change_set made;
    memset(&made, 0, sizeof made);
    made.change = change;
    made.rev = 1;
    made.key = key;
    made.price_cents = 450;
    made.group = group;
    made.tax_group = 2;
    made.unit = 1;
    made.kind = kind;
    made.mask = kind == POS_CHANGE_ADD ? POS_FIELDS_ALL : POS_FIELD_PRICE;
    return made;
}

bool outside_money_bench_change_set(const pos_change_set *change) {
    return fold(OUTSIDE_FOREIGN_POS_CHANGE_SET, change, sizeof *change);
}

bool outside_money_bench_change_named(uint32_t change, const char *name) {
    pos_change_named named;
    memset(&named, 0, sizeof named);
    named.change = change;
    copy_text(named.name, sizeof named.name, name);
    return fold(OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &named, sizeof named);
}

bool outside_money_bench_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome) {
    pos_change_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.key = key;
    applied.pos_id = pos_id;
    applied.outcome = outcome;
    return fold(OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied, sizeof applied);
}

pos_item_set outside_money_bench_item(uint32_t key, uint32_t pos_id, const char *inv) {
    pos_item_set made;
    memset(&made, 0, sizeof made);
    made.key = key;
    made.pos_id = pos_id;
    made.price_cents = 250;
    made.groups[0] = BENCH_HOT;
    made.n_groups = 1;
    copy_text(made.inv, sizeof made.inv, inv);
    return made;
}

bool outside_money_bench_item_set(const pos_item_set *item) {
    return fold(OUTSIDE_FOREIGN_POS_ITEM_SET, item, sizeof *item);
}

bool outside_money_bench_pulled(uint32_t key, uint32_t pos_id) {
    pos_item_set made = outside_money_bench_item(key, pos_id, "INV-PULLED");
    return outside_money_bench_item_set(&made);
}

bool outside_money_bench_item_drop(uint16_t kind, uint32_t key) {
    pos_key made;
    memset(&made, 0, sizeof made);
    made.key = key;
    return fold(kind, &made, sizeof made);
}

money_sales_receipt outside_money_bench_receipt(uint32_t receipt, uint8_t status, int32_t night) {
    money_sales_receipt made;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = night;
    made.complete_utc = status == MONEY_RECEIPT_COMPLETE ? eutime_night_start_utc(night, OUTSIDE_MONEY_UTC_OFFSET_S) + 3600 : 0;
    made.cash_cents = 1200;
    made.tip_cents = 100;
    made.reg = MONEY_REG_BAR;
    made.status = status;
    made.kind = MONEY_RECEIPT_SALE;
    return made;
}

bool outside_money_bench_receipt_set(const money_sales_receipt *receipt) {
    return fold(OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, receipt, sizeof *receipt);
}

bool outside_money_bench_sales_mark(int64_t up_to_utc) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    return fold(OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

bank_cardpay_sale outside_money_bench_sale(unsigned number, int64_t ins_utc) {
    bank_cardpay_sale made;
    memset(&made, 0, sizeof made);
    made.sale_id[0] = 0xCA;
    made.sale_id[14] = (uint8_t)(number >> 8);
    made.sale_id[15] = (uint8_t)number;
    made.ins_utc = ins_utc;
    made.night = eutime_night(ins_utc, OUTSIDE_MONEY_UTC_OFFSET_S);
    made.amount_cents = 2500;
    made.tip_cents = 200;
    made.commission_cents = 30;
    made.status = BANK_SALE_FINISHED;
    return made;
}

bool outside_money_bench_sale_set(const bank_cardpay_sale *sale) {
    return fold(OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
}

bool outside_money_bench_card_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return fold(OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

bank_wallet_balance outside_money_bench_balance(uint64_t wallet, uint16_t currency, uint8_t primary) {
    bank_wallet_balance made;
    memset(&made, 0, sizeof made);
    made.wallet = wallet;
    made.amount_cents = 431250;
    made.available_cents = 431250;
    made.changed_utc = BENCH_NOW;
    made.currency = currency;
    made.primary = primary;
    return made;
}

bool outside_money_bench_balance_set(const bank_wallet_balance *balance) {
    return fold(OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, balance, sizeof *balance);
}

bank_wallet_txn outside_money_bench_txn(unsigned number, int64_t created_utc) {
    bank_wallet_txn made;
    memset(&made, 0, sizeof made);
    made.txn_id[0] = 0x7A;
    made.txn_id[15] = (uint8_t)number;
    made.created_utc = created_utc;
    made.amount_cents = -1500;
    made.balance_after_cents = 429750;
    made.wallet = 700;
    made.type = 1;
    return made;
}

bool outside_money_bench_txn_set(const bank_wallet_txn *txn) {
    return fold(OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, txn, sizeof *txn);
}
