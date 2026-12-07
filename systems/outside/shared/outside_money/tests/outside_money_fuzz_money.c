#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/tests/outside_money_fuzz.h"

static const int32_t nights[8] = {BENCH_NIGHT, BENCH_NIGHT + 1, BENCH_NIGHT + 2, MONEY_NIGHT_MIN - 1,
                                  MONEY_NIGHT_MIN, MONEY_NIGHT_MAX, MONEY_NIGHT_MAX + 1, INT32_MIN};
static const int64_t balances[5] = {0, BANK_BALANCE_MAX_CENTS, -BANK_BALANCE_MAX_CENTS, BANK_BALANCE_MAX_CENTS + 1, INT64_MIN};
static const uint16_t currencies[4] = {0, BENCH_EUR, BENCH_BGN, 1000};

static uint32_t build_receipt(const uint8_t *record, unsigned char *payload) {
    int32_t night = nights[record[2] % 8u];
    bool sane = night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
    money_sales_receipt receipt = {.receipt = record[1] == 255u ? UINT32_MAX : record[1] % 7u, .night = night,
                                   .reg = record[4] % 4u, .status = record[3] % 5u, .kind = record[5] % 3u,
                                   .cash_cents = (int32_t)record[7] * 1000, .tip_cents = (int32_t)record[6] * 10};
    if (record[6] % 4u == 0u || !sane) receipt.complete_utc = outside_money_fuzz_extreme(record[7]);
    else receipt.complete_utc = eutime_night_start_utc(night, OUTSIDE_MONEY_UTC_OFFSET_S) + (int64_t)record[7] * 600;
    if (record[6] == 255u) receipt.reserved[0] = 1;
    if (record[5] == 255u) receipt.card_cents = MONEY_RECEIPT_MAX_CENTS + 1;
    memcpy(payload, &receipt, sizeof receipt);
    return sizeof receipt;
}

static uint32_t build_sale(const uint8_t *record, unsigned char *payload) {
    bank_cardpay_sale sale = {.amount_cents = ((int32_t)record[6] - 128) * 100, .tip_cents = (int32_t)record[7] * 5,
                              .commission_cents = (int32_t)record[4] * 3, .status = record[5] % 9u, .flags = record[6] % 5u};
    sale.sale_id[0] = record[1] == 255u ? 0u : 0xCA;
    sale.sale_id[15] = record[1] % 4u;
    sale.ins_utc = record[2] % 3u == 0u ? outside_money_fuzz_extreme(record[3]) : 1830000000 + (int64_t)record[3] * 21600;
    sale.night = sale.ins_utc > 0 && sale.ins_utc < 4102444800 ? eutime_night(sale.ins_utc, OUTSIDE_MONEY_UTC_OFFSET_S) : record[4];
    if (record[5] % 5u == 0u) sale.night++;
    memcpy(payload, &sale, sizeof sale);
    return sizeof sale;
}

static uint32_t build_balance(const uint8_t *record, unsigned char *payload) {
    bank_wallet_balance balance = {.wallet = record[1] % 5u, .currency = currencies[record[2] % 4u], .primary = record[3] % 3u,
                                   .amount_cents = balances[record[4] % 5u], .available_cents = balances[record[6] % 5u],
                                   .changed_utc = outside_money_fuzz_extreme(record[5])};
    balance.reserved[0] = record[7] == 255u ? 1u : 0u;
    memcpy(payload, &balance, sizeof balance);
    return sizeof balance;
}

static uint32_t build_txn(const uint8_t *record, unsigned char *payload) {
    bank_wallet_txn txn = {.created_utc = outside_money_fuzz_extreme(record[2]), .text_len = record[3] % 23u,
                           .amount_cents = balances[record[5] % 5u], .wallet = record[6]};
    txn.txn_id[0] = record[1] == 255u ? 0u : 0x7A;
    txn.txn_id[15] = record[1] % 4u;
    memset(txn.text, 'x', record[4] % 2u == 0u ? sizeof txn.text : (txn.text_len < sizeof txn.text ? txn.text_len : sizeof txn.text));
    memcpy(payload, &txn, sizeof txn);
    return sizeof txn;
}

static uint32_t build_mark(const uint8_t *record, unsigned char *payload) {
    int64_t mark = outside_money_fuzz_extreme(record[1]);
    memcpy(payload, &mark, sizeof mark);
    return sizeof mark;
}

fuzz_record fuzz_build_money(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    fuzz_record built = {.kind = kind};
    if (kind == OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET) built.length = build_receipt(record, payload);
    if (kind == OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET) built.length = build_sale(record, payload);
    if (kind == OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET) built.length = build_balance(record, payload);
    if (kind == OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET) built.length = build_txn(record, payload);
    if (built.length == 0) built.length = build_mark(record, payload);
    return built;
}
