#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { SALE_CENTS = 1250, EVENT_MARK = 0x5A, SALE_MARK = 0x51, TXN_MARK = 0x54, ID_LAST = 15 };

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return viva_sync_bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

static void put_number(uint8_t *identity, uint8_t mark, uint32_t number) {
    memset(identity, 0, BANK_ID_BYTES);
    identity[0] = mark;
    identity[ID_LAST - 3] = (uint8_t)(number >> 24);
    identity[ID_LAST - 2] = (uint8_t)(number >> 16);
    identity[ID_LAST - 1] = (uint8_t)(number >> 8);
    identity[ID_LAST] = (uint8_t)number;
}

int32_t bench_night(int64_t utc) {
    return eutime_night(utc, VIVA_SYNC_UTC_OFFSET_S);
}

bool bench_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return folded(OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

bool viva_sync_bench_sale(uint32_t number, int64_t ins_utc) {
    bank_cardpay_sale sale;
    memset(&sale, 0, sizeof sale);
    put_number(sale.sale_id, SALE_MARK, number);
    sale.ins_utc = ins_utc;
    sale.night = bench_night(ins_utc);
    sale.amount_cents = SALE_CENTS;
    sale.status = BANK_SALE_FINISHED;
    return folded(OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, &sale, sizeof sale);
}

bool viva_sync_bench_wallet(uint64_t wallet, uint8_t primary) {
    bank_wallet_balance balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.currency = VIVA_SYNC_CURRENCY_EUR;
    balance.primary = primary;
    balance.changed_utc = bench_now();
    return folded(OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &balance, sizeof balance);
}

bool viva_sync_bench_txn(uint32_t number, int64_t created_utc) {
    bank_wallet_txn txn;
    memset(&txn, 0, sizeof txn);
    put_number(txn.txn_id, TXN_MARK, number);
    txn.created_utc = created_utc;
    txn.wallet = BENCH_WALLET;
    return folded(OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &txn, sizeof txn);
}

bool bench_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    core.event_id[0] = EVENT_MARK;
    core.event_id[CALENDAR_ID_BYTES - 1] = tag;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.status = status;
    core.brand = 1;
    return folded(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}
