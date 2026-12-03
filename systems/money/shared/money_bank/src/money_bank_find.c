#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/src/money_bank_part.h"

void money_bank_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

uint32_t money_bank_nights_used(const money_bank_bank *state) {
    return state->n_nights < MONEY_BANK_NIGHTS_CAP ? state->n_nights : MONEY_BANK_NIGHTS_CAP;
}

uint32_t money_bank_requests_used(const money_bank_bank *state) {
    return state->n_requests < MONEY_BANK_REQUESTS_CAP ? state->n_requests : MONEY_BANK_REQUESTS_CAP;
}

uint32_t money_bank_night_lower(const money_bank_bank *state, int32_t night) {
    uint32_t low = 0;
    uint32_t high = money_bank_nights_used(state);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (state->night[middle].night < night) low = middle + 1u;
        else high = middle;
    }
    return low;
}

uint32_t money_bank_night_index(const money_bank_bank *state, int32_t night) {
    uint32_t position = money_bank_night_lower(state, night);
    if (position < money_bank_nights_used(state) && state->night[position].night == night) return position;
    return MONEY_BANK_NIGHT_ABSENT;
}

uint32_t money_bank_kept_index(const money_bank_bank *state, const uint8_t sale_id[BANK_ID_BYTES]) {
    if (money_bank_id_is_zero(sale_id)) return MONEY_BANK_KEPT_ABSENT;
    for (uint32_t position = 0; position < MONEY_BANK_KEPT_CAP; position++) {
        if (memcmp(state->kept[position].sale_id, sale_id, BANK_ID_BYTES) == 0) return position;
    }
    return MONEY_BANK_KEPT_ABSENT;
}

money_bank_request *money_bank_request_slot(money_bank_bank *state, uint32_t request) {
    if (request == 0 || request > money_bank_requests_used(state)) return NULL;
    return &state->request[request - 1u];
}

static bool comes_before(const bank_cardpay_sale *earlier, const bank_cardpay_sale *later) {
    if (earlier->ins_utc != later->ins_utc) return earlier->ins_utc < later->ins_utc;
    return memcmp(earlier->sale_id, later->sale_id, BANK_ID_BYTES) < 0;
}

static void insert_earliest(money_bank_sale_list *list, size_t *count, const bank_cardpay_sale *sale) {
    size_t position = *count < list->cap ? *count : list->cap;
    if (position == list->cap && !comes_before(sale, list->out[list->cap - 1u])) return;
    if (position == list->cap) position = list->cap - 1u;
    while (position > 0 && comes_before(sale, list->out[position - 1u])) {
        list->out[position] = list->out[position - 1u];
        position--;
    }
    list->out[position] = sale;
    if (*count < list->cap) (*count)++;
}

static bool listed(const bank_cardpay_sale *sale, int32_t night, money_bank_sale_which which) {
    if (money_bank_id_is_zero(sale->sale_id) || sale->night != night) return false;
    if (which == MONEY_BANK_LIST_ALL) return true;
    return money_bank_sale_counted(sale) && (sale->flags & BANK_SALE_TILL) != 0;
}

size_t money_bank_collect(const money_bank_bank *state, int32_t night, money_bank_sale_which which,
                          money_bank_sale_list *list) {
    size_t count = 0;
    list->found = 0;
    for (uint32_t position = 0; position < MONEY_BANK_KEPT_CAP; position++) {
        const bank_cardpay_sale *sale = &state->kept[position];
        if (!listed(sale, night, which)) continue;
        list->found++;
        insert_earliest(list, &count, sale);
    }
    return count;
}
