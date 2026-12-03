#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_INVENT_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_INVENT_H

#include <stdint.h>

#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

uint32_t money_bank_invent_below(uint64_t *state, uint32_t bound);
bank_cardpay_sale money_bank_invent_sale(uint64_t *state, uint32_t number, int32_t night);
void money_bank_invent_expect(money_bank_night *night, const bank_cardpay_sale *sale);
uint32_t money_bank_invent_number_of(const bank_cardpay_sale *sale);

#endif
