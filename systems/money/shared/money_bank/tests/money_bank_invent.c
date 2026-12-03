#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/tests/money_bank_invent.h"

enum { SHORTEST_NIGHT_S = 82800, TIME_MARGIN_S = 10, LARGEST_AMOUNT = 20000, LARGEST_REFUND = 5000 };

uint32_t money_bank_invent_below(uint64_t *state, uint32_t bound) {
    uint64_t mixed;
    *state += 0x9E3779B97F4A7C15u;
    mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    mixed ^= mixed >> 31;
    return (uint32_t)(mixed % bound);
}

static uint8_t invent_status(uint64_t *state) {
    if (money_bank_invent_below(state, 10) < 6) return BANK_SALE_FINISHED;
    return (uint8_t)(BANK_SALE_ERROR + money_bank_invent_below(state, 6));
}

static int32_t invent_amount(uint64_t *state) {
    if (money_bank_invent_below(state, 8) == 0) return -(int32_t)money_bank_invent_below(state, LARGEST_REFUND);
    return 1 + (int32_t)money_bank_invent_below(state, LARGEST_AMOUNT);
}

static uint8_t invent_type(uint64_t *state) {
    if (money_bank_invent_below(state, 5) != 0) return MONEY_BANK_TYPE_CHARGE;
    return (uint8_t)money_bank_invent_below(state, 256);
}

bank_cardpay_sale money_bank_invent_sale(uint64_t *state, uint32_t number, int32_t night) {
    int64_t ins_utc = money_bank_bench_start(night) + TIME_MARGIN_S +
                      money_bank_invent_below(state, SHORTEST_NIGHT_S - TIME_MARGIN_S);
    bank_cardpay_sale sale = money_bank_bench_sale_at(number, ins_utc, invent_amount(state));
    int32_t size = sale.amount_cents < 0 ? -sale.amount_cents : sale.amount_cents;
    sale.tip_cents = (int32_t)money_bank_invent_below(state, (uint32_t)size / 5u + 1u);
    sale.commission_cents = (int32_t)money_bank_invent_below(state, 300);
    sale.terminal = 16000u + money_bank_invent_below(state, 3);
    sale.status = invent_status(state);
    sale.type = invent_type(state);
    sale.flags = (uint8_t)money_bank_invent_below(state, 4);
    return sale;
}

void money_bank_invent_expect(money_bank_night *night, const bank_cardpay_sale *sale) {
    bool finished_charge = sale->status == 1 && sale->type == 5;
    bool at_a_till = (sale->flags & 1) != 0;
    if (!finished_charge) {
        night->not_counted += 1;
        night->not_counted_cents += sale->amount_cents;
        return;
    }
    night->commission_cents += sale->commission_cents;
    if (at_a_till) {
        night->sales += 1;
        night->amount_cents += sale->amount_cents;
        night->tip_cents += sale->tip_cents;
    } else {
        night->other_sales += 1;
        night->other_cents += sale->amount_cents;
    }
}

uint32_t money_bank_invent_number_of(const bank_cardpay_sale *sale) {
    uint32_t number;
    memcpy(&number, sale->sale_id, sizeof number);
    return number;
}
