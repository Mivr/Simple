#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_SRC_MONEY_BANK_PART_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_SRC_MONEY_BANK_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/shared/money_bank/money_bank.h"

enum {
    MONEY_BANK_NIGHT_ABSENT = MONEY_BANK_NIGHTS_CAP,
    MONEY_BANK_KEPT_ABSENT = MONEY_BANK_KEPT_CAP,
    MONEY_BANK_FLAGS_KNOWN = BANK_SALE_FLAGS_ALL
};

bool money_bank_id_is_zero(const uint8_t sale_id[BANK_ID_BYTES]);
bool money_bank_bytes_zero(const void *bytes, size_t count);
bool money_bank_night_in_range(int32_t night);
bool money_bank_sale_valid(const bank_cardpay_sale *sale);
bool money_bank_mark_valid(const bank_cardpay_mark *mark);
bool money_bank_added_valid(const bank_payreq_added *event, size_t tail_bytes);
bool money_bank_payment_valid(const bank_payreq_payment_marked *event);

void money_bank_count(uint32_t *counter);
uint32_t money_bank_nights_used(const money_bank_bank *state);
uint32_t money_bank_night_lower(const money_bank_bank *state, int32_t night);
uint32_t money_bank_night_index(const money_bank_bank *state, int32_t night);
uint32_t money_bank_kept_index(const money_bank_bank *state, const uint8_t sale_id[BANK_ID_BYTES]);
uint32_t money_bank_requests_used(const money_bank_bank *state);
money_bank_request *money_bank_request_slot(money_bank_bank *state, uint32_t request);

size_t money_bank_collect(const money_bank_bank *state, int32_t night, money_bank_sale_which which,
                          money_bank_sale_list *list);

void money_bank_tally_add(money_bank_night *night, const bank_cardpay_sale *sale);
void money_bank_tally_remove(money_bank_night *night, const bank_cardpay_sale *sale);

bool money_bank_reason_store(money_bank_bank *state, money_bank_request *record, const unsigned char *bytes,
                             uint32_t length);
bool money_bank_reason_equal(const money_bank_bank *state, const money_bank_request *record,
                             const unsigned char *bytes, uint32_t length);

#endif
