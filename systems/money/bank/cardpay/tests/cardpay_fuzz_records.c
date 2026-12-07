#include <string.h>

#include "systems/money/bank/cardpay/tests/cardpay_fuzz.h"

enum { NIGHT = BENCH_NIGHT, PICKS = 8, HALF_FULL = MONEY_BANK_NIGHTS_CAP / 2 };

static int64_t pick_time(uint8_t selector) {
    int64_t evening = bench_evening(NIGHT);
    int64_t picks[PICKS] = {INT64_MIN, INT64_MAX, 0, -1, cardpay_bench_start(NIGHT + 1), cardpay_bench_start(BANK_DAY_MAX + 1),
                            cardpay_bench_start(BANK_DAY_MAX + 1) - 1, evening - CARDPAY_MATCH_FAR_S};
    if (selector < 3 * PICKS) return evening + (int64_t)(selector % PICKS) * CARDPAY_TAKEN_STEP_S / 2;
    return picks[selector % PICKS];
}

static int32_t pick_amount(uint8_t selector) {
    int32_t picks[PICKS] = {INT32_MIN, INT32_MAX, BANK_SALE_MAX_CENTS, BANK_SALE_MAX_CENTS + 1, -BANK_SALE_MAX_CENTS,
                            -BANK_SALE_MAX_CENTS - 1, 0, -1};
    if (selector < 3 * PICKS) return 100 * (int32_t)(selector % 4u + 1u);
    return picks[selector % PICKS];
}

int32_t cardpay_fuzz_night(uint8_t selector) {
    int32_t picks[PICKS] = {INT32_MIN, INT32_MAX, BANK_DAY_MIN - 1, BANK_DAY_MAX + 1, BANK_DAY_MIN, BANK_DAY_MAX,
                            NIGHT - 1, 0};
    if (selector < 3 * PICKS) return NIGHT;
    return picks[selector % PICKS];
}

static int32_t night_of(uint8_t selector, int32_t computed) {
    if (selector < 3 * PICKS) return computed;
    if (selector < 4 * PICKS) return NIGHT;
    return cardpay_fuzz_night(selector);
}

static bank_cardpay_sale sale_of(const uint8_t *seed) {
    bank_cardpay_sale sale = bench_sale_at(seed[1] % FUZZ_IDS + 1u, pick_time(seed[2]), pick_amount(seed[3]));
    sale.night = night_of(seed[4], sale.night);
    sale.tip_cents = seed[5] < 4 * PICKS ? pick_amount(seed[5]) : (int32_t)(seed[5] % 3u);
    sale.commission_cents = seed[6] < 4 * PICKS ? pick_amount(seed[6]) : (int32_t)(seed[6] % 5u);
    sale.status = (uint8_t)(seed[7] % 9u);
    sale.type = (uint8_t)(seed[8] % 3u == 0 ? seed[8] : MONEY_BANK_TYPE_CHARGE);
    sale.flags = (uint8_t)(seed[9] % 5u);
    sale.reserved = (uint8_t)(seed[10] == 0xFF ? 1u : 0u);
    if (seed[11] % 4u == 0) memset(sale.sale_id, 0, sizeof sale.sale_id);
    return sale;
}

static void put(fuzz_record *record, uint16_t kind, const void *bytes, uint32_t length) {
    memset(record->bytes, 0, sizeof record->bytes);
    memcpy(record->bytes, bytes, length);
    record->kind = kind;
    record->length = length;
}

static void stored_rejected(const uint8_t *seed, fuzz_record *record) {
    bank_cardpay_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    cardpay_bench_id(rejected.sale, seed[1] % FUZZ_IDS + 1u);
    rejected.night = cardpay_fuzz_night(seed[4]);
    rejected.command = (uint16_t)(seed[2] % 4u);
    rejected.reason = (uint8_t)(seed[3] % 8u);
    put(record, BANK_CARDPAY_REJECTED, &rejected, sizeof rejected);
}

static void stored_receipt(const uint8_t *seed, fuzz_record *record) {
    money_sales_receipt receipt = direct_receipt(seed[1] % FUZZ_IDS + 1u, pick_time(seed[2]), pick_amount(seed[3]));
    receipt.night = night_of(seed[4], receipt.night);
    receipt.kind = (uint8_t)(seed[7] % 4u == 0 ? MONEY_RECEIPT_REFUND : MONEY_RECEIPT_SALE);
    receipt.status = (uint8_t)(seed[8] % 4u == 0 ? MONEY_RECEIPT_OPEN : MONEY_RECEIPT_COMPLETE);
    receipt.cash_cents = seed[9] % 2u == 0 ? 0 : 50;
    put(record, MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt);
    record->for_bank = false;
}

void cardpay_fuzz_stored(const uint8_t *seed, fuzz_record *record) {
    uint8_t pick = seed[0] % 5u;
    bank_cardpay_sale sale = sale_of(seed);
    bank_cardpay_mark mark = {.up_to_utc = pick_time(seed[2])};
    money_sales_mark sales_mark = {.up_to_utc = pick_time(seed[3])};
    record->for_bank = true;
    if (pick == 0) put(record, BANK_CARDPAY_SALE_SET, &sale, sizeof sale);
    if (pick == 1) put(record, BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
    if (pick == 2) stored_rejected(seed, record);
    if (pick == 3) stored_receipt(seed, record);
    if (pick != 4) return;
    put(record, MONEY_SALES_TAKEN_UP_TO, &sales_mark, sizeof sales_mark);
    record->for_bank = false;
}

void cardpay_fuzz_input(const uint8_t *seed, fuzz_record *record) {
    bank_cardpay_sale sale = sale_of(seed);
    bank_cardpay_mark mark = {.up_to_utc = pick_time(seed[2])};
    record->for_bank = true;
    if (seed[0] % 3u == 0) put(record, BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark);
    else put(record, BANK_CARDPAY_PUT_SALE, &sale, sizeof sale);
}

static void fill_nights(money_bank_bank *bank) {
    for (uint32_t index = 0; index < MONEY_BANK_NIGHTS_CAP; index++) {
        bank->night[index].night = NIGHT - HALF_FULL + (int32_t)index;
        bank->night[index].sales = UINT32_MAX;
    }
    bank->n_nights = MONEY_BANK_NIGHTS_CAP;
}

static void fill_kept(money_bank_bank *bank) {
    static bank_cardpay_sale template[MONEY_BANK_KEPT_CAP];
    static bool made;
    for (uint32_t index = 0; index < MONEY_BANK_KEPT_CAP && !made; index++) {
        template[index] = bench_sale_at(index + 100u, bench_evening(NIGHT) + (int64_t)index, 100);
    }
    made = true;
    memcpy(bank->kept, template, sizeof template);
    bank->n_kept = MONEY_BANK_KEPT_CAP;
    bank->kept_next = UINT32_MAX;
}

static void extreme_sums(money_bank_bank *bank, money_sales_shared_sales *sales) {
    bank->n_nights = 1;
    bank->night[0] = (money_bank_night){.night = NIGHT, .sales = UINT32_MAX, .amount_cents = INT64_MAX,
                                        .tip_cents = INT64_MIN, .not_counted_cents = INT64_MIN};
    sales->n_nights = 1;
    sales->nights[0].night = NIGHT;
    sales->nights[0].card_cents = INT64_MIN;
    sales->nights[0].receipts = UINT32_MAX;
    sales->taken_up_to_utc = INT64_MAX;
}

static void extreme_times(money_bank_bank *bank, money_sales_shared_sales *sales) {
    money_sales_shared_kept *kept = &sales->kept[0];
    bank->kept[0] = bench_sale_at(1u, INT64_MIN, 100);
    bank->kept[0].night = NIGHT;
    sales->n_nights = 1;
    sales->nights[0].night = NIGHT;
    kept->receipt = 1;
    kept->night = NIGHT;
    kept->complete_utc = INT64_MAX;
    kept->card_cents = 100;
    kept->status = MONEY_RECEIPT_COMPLETE;
    kept->kind = MONEY_RECEIPT_SALE;
}

void cardpay_fuzz_prelude(money_bank_bank *bank, money_sales_shared_sales *sales, uint8_t selector) {
    uint8_t pick = selector % FUZZ_PRELUDES;
    if (pick == 1) bank->n_nights = UINT32_MAX;
    if (pick == 2) fill_nights(bank);
    if (pick == 3) {
        bank->frozen_up_to_night = INT32_MAX;
        bank->taken_up_to_utc = INT64_MAX;
    }
    if (pick == 4) {
        bank->frozen_up_to_night = INT32_MIN;
        bank->taken_up_to_utc = INT64_MIN;
        sales->frozen_up_to_night = INT32_MIN;
    }
    if (pick == 5) extreme_sums(bank, sales);
    if (pick == 6) sales->n_nights = UINT32_MAX;
    if (pick == 7) fill_kept(bank);
    if (pick == 8) extreme_times(bank, sales);
}
