#ifndef CARDPAY_TESTS_CPMODEL_H
#define CARDPAY_TESTS_CPMODEL_H

#include "systems/club/bank/cardpay/cardpay.h"

uint32_t cpmodel_random_below(uint64_t *state, uint32_t bound);
cardpay_sale_t cpmodel_invent(uint64_t *state, uint32_t number, int32_t night);
void cpmodel_expect(cardpay_night_t *night, const cardpay_sale_t *sale);
#endif
