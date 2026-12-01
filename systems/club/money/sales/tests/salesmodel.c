#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/sales.h"

int64_t sfx_start(int32_t night);
sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);

enum { SHORTEST_NIGHT_S = 82800, TIME_MARGIN_S = 10 };

uint32_t smodel_random_below(uint64_t *state, uint32_t bound) {
    uint64_t mixed;
    *state += 0x9E3779B97F4A7C15u;
    mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    mixed ^= mixed >> 31;
    return (uint32_t)(mixed % bound);
}

static void invent_amounts(uint64_t *state, sales_receipt_t *receipt) {
    int32_t cash = (int32_t)smodel_random_below(state, 6000), card = (int32_t)smodel_random_below(state, 9000);
    int32_t other = smodel_random_below(state, 4) == 0 ? (int32_t)smodel_random_below(state, 1500) : 0;
    int32_t tip = (int32_t)smodel_random_below(state, (uint32_t)(cash + card + other) / 8u + 1u);
    sfx_amounts(receipt, cash, card, other, tip);
}

sales_receipt_t smodel_invent(uint64_t *state, uint32_t id, int32_t night) {
    uint8_t status = (uint8_t)(SALES_STATUS_OPEN + smodel_random_below(state, 3));
    uint8_t kind = (uint8_t)(smodel_random_below(state, 6) == 0 ? SALES_KIND_REFUND : SALES_KIND_SALE);
    uint8_t reg = (uint8_t)(SALES_REG_DOOR + smodel_random_below(state, 3));
    sales_receipt_t receipt = sfx_receipt(id, night, status, kind, reg);
    invent_amounts(state, &receipt);
    if (status == SALES_STATUS_COMPLETE) {
        receipt.complete_utc =
            sfx_start(night) + TIME_MARGIN_S + smodel_random_below(state, SHORTEST_NIGHT_S - TIME_MARGIN_S);
    }
    return receipt;
}

void smodel_normalise(sales_receipt_t *receipt) {
    if (receipt->status == SALES_STATUS_VOID) sfx_amounts(receipt, 0, 0, 0, 0);
}

static bool completed_after_midnight(const sales_receipt_t *receipt) {
    return receipt->complete_utc >= eutime_local_to_utc(receipt->night + 1, 0, CLUB_UTC_OFFSET_S);
}

static unsigned hour_bucket(const sales_receipt_t *receipt) {
    int64_t hour = (receipt->complete_utc - sfx_start(receipt->night)) / 3600;
    return hour > 23 ? 23u : (unsigned)hour;
}

static void expect_split(sales_night_t *night, const sales_receipt_t *receipt, int64_t sign) {
    unsigned row = receipt->reg == SALES_REG_DOOR ? 0u : 1u;
    sales_split_t *split = &night->split[row][completed_after_midnight(receipt) ? 1 : 0];
    sales_hour_t *hour = &night->hours[row][hour_bucket(receipt)];
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    split->cash_cents += sign * receipt->cash_cents;
    split->card_cents += sign * receipt->card_cents;
    split->other_cents += sign * receipt->other_cents;
    split->tip_cents += sign * receipt->tip_cents;
    if (sign < 0) split->refund_cents += paid;
    if (sign > 0) hour->receipts++;
    hour->cents += (int32_t)(sign * (paid - receipt->tip_cents));
}

static void expect_complete(sales_night_t *night, const sales_receipt_t *receipt, int64_t sign) {
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    int64_t income = sign * (paid - receipt->tip_cents);
    if (sign < 0) night->refunds++;
    if (sign > 0) night->receipts++;
    if (receipt->reg == SALES_REG_DOOR) night->door_cents += income;
    if (receipt->reg == SALES_REG_BAR) night->bar_cents += income;
    if (receipt->reg == SALES_REG_OTHER) night->other_reg_cents += income;
    night->cash_cents += sign * receipt->cash_cents;
    night->card_cents += sign * receipt->card_cents;
    night->other_pay_cents += sign * receipt->other_cents;
    night->tip_cents += sign * receipt->tip_cents;
    if (receipt->reg != SALES_REG_OTHER) expect_split(night, receipt, sign);
}

void smodel_expect(sales_night_t *night, const sales_receipt_t *receipt) {
    int64_t sign = receipt->kind == SALES_KIND_REFUND ? -1 : 1;
    int64_t paid = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    if (receipt->status == SALES_STATUS_VOID) night->voided++;
    if (receipt->status == SALES_STATUS_OPEN) night->open++;
    if (receipt->status == SALES_STATUS_OPEN) night->open_cents += sign * paid;
    if (receipt->status == SALES_STATUS_COMPLETE) expect_complete(night, receipt, sign);
}

bool smodel_kept_is(const sales_kept_t *kept, const sales_receipt_t *receipt) {
    return kept != NULL && kept->night == receipt->night && kept->status == receipt->status &&
           kept->kind == receipt->kind && kept->reg == receipt->reg && kept->cash_cents == receipt->cash_cents &&
           kept->card_cents == receipt->card_cents && kept->other_cents == receipt->other_cents &&
           kept->tip_cents == receipt->tip_cents;
}
