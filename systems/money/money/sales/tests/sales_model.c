#include "systems/money/money/sales/tests/sales_model.h"

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/tests/sales_bench.h"

enum { SHORTEST_NIGHT_S = 82800, TIME_MARGIN_S = 10, SECONDS_PER_HOUR = 3600, LAST_HOUR = 23 };

uint32_t smodel_random_below(uint64_t *state, uint32_t bound) {
    uint64_t mixed;
    *state += 0x9E3779B97F4A7C15u;
    mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    mixed ^= mixed >> 31;
    return (uint32_t)(mixed % bound);
}

static void invent_amounts(uint64_t *state, money_sales_receipt *receipt) {
    int32_t cash = (int32_t)smodel_random_below(state, 6000);
    int32_t card = (int32_t)smodel_random_below(state, 9000);
    int32_t other = smodel_random_below(state, 4) == 0 ? (int32_t)smodel_random_below(state, 1500) : 0;
    int32_t tip = (int32_t)smodel_random_below(state, (uint32_t)(cash + card + other) / 8u + 1u);
    bench_cents cents = {.cash = cash, .card = card, .other = other, .tip = tip};
    sales_bench_amounts(receipt, &cents);
}

money_sales_receipt smodel_invent(uint64_t *state, uint32_t receipt, int32_t night) {
    uint8_t status = (uint8_t)(MONEY_RECEIPT_OPEN + smodel_random_below(state, 3));
    uint8_t kind = (uint8_t)(smodel_random_below(state, 6) == 0 ? MONEY_RECEIPT_REFUND : MONEY_RECEIPT_SALE);
    uint8_t reg = (uint8_t)(MONEY_REG_DOOR + smodel_random_below(state, 3));
    bench_given given = {.receipt = receipt, .night = night, .status = status, .kind = kind, .reg = reg};
    money_sales_receipt invented = sales_bench_receipt(&given);
    invent_amounts(state, &invented);
    if (status == MONEY_RECEIPT_COMPLETE) {
        invented.complete_utc =
            bench_start(night) + TIME_MARGIN_S + smodel_random_below(state, SHORTEST_NIGHT_S - TIME_MARGIN_S);
    }
    return invented;
}

void smodel_normalise(money_sales_receipt *receipt) {
    bench_cents zero = {0, 0, 0, 0};
    if (receipt->status == MONEY_RECEIPT_VOID) sales_bench_amounts(receipt, &zero);
}

static bool completed_after_midnight(const money_sales_receipt *receipt) {
    return receipt->complete_utc >= eutime_local_to_utc(receipt->night + 1, 0, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static unsigned hour_bucket(const money_sales_receipt *receipt) {
    int64_t hour = (receipt->complete_utc - bench_start(receipt->night)) / SECONDS_PER_HOUR;
    return hour > LAST_HOUR ? (unsigned)LAST_HOUR : (unsigned)hour;
}

static void expect_split(money_sales_shared_night *night, const money_sales_receipt *receipt, int64_t sign) {
    unsigned row = receipt->reg == MONEY_REG_DOOR ? 0u : 1u;
    money_sales_shared_split *split = &night->split[row][completed_after_midnight(receipt) ? 1 : 0];
    money_sales_hour *hour = &night->hours[row][hour_bucket(receipt)];
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    split->cash_cents += sign * receipt->cash_cents;
    split->card_cents += sign * receipt->card_cents;
    split->other_cents += sign * receipt->other_cents;
    split->tip_cents += sign * receipt->tip_cents;
    if (sign < 0) split->refund_cents += paid;
    if (sign > 0) hour->receipts++;
    hour->cents += (int32_t)(sign * (paid - receipt->tip_cents));
}

static void expect_complete(money_sales_shared_night *night, const money_sales_receipt *receipt, int64_t sign) {
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    int64_t income = sign * (paid - receipt->tip_cents);
    if (sign < 0) night->refunds++;
    if (sign > 0) night->receipts++;
    if (receipt->reg == MONEY_REG_DOOR) night->door_cents += income;
    if (receipt->reg == MONEY_REG_BAR) night->bar_cents += income;
    if (receipt->reg == MONEY_REG_OTHER) night->other_reg_cents += income;
    night->cash_cents += sign * receipt->cash_cents;
    night->card_cents += sign * receipt->card_cents;
    night->other_pay_cents += sign * receipt->other_cents;
    night->tip_cents += sign * receipt->tip_cents;
    if (receipt->reg != MONEY_REG_OTHER) expect_split(night, receipt, sign);
}

void smodel_expect(money_sales_shared_night *night, const money_sales_receipt *receipt) {
    int64_t sign = receipt->kind == MONEY_RECEIPT_REFUND ? -1 : 1;
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    if (receipt->status == MONEY_RECEIPT_VOID) night->voided++;
    if (receipt->status == MONEY_RECEIPT_OPEN) night->open++;
    if (receipt->status == MONEY_RECEIPT_OPEN) night->open_cents += sign * paid;
    if (receipt->status == MONEY_RECEIPT_COMPLETE) expect_complete(night, receipt, sign);
}

bool smodel_kept_is(const money_sales_shared_kept *kept, const money_sales_receipt *receipt) {
    return kept != NULL && kept->night == receipt->night && kept->status == receipt->status &&
           kept->kind == receipt->kind && kept->reg == receipt->reg && kept->cash_cents == receipt->cash_cents &&
           kept->card_cents == receipt->card_cents && kept->other_cents == receipt->other_cents &&
           kept->tip_cents == receipt->tip_cents;
}
