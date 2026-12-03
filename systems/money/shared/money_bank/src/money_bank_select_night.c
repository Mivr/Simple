#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_bank/src/money_bank_part.h"

static const char *const status_names[] = {
    "", "finished", "error", "pending", "refunded", "cancelled", "disputed", "other",
};

bool money_bank_sale_counted(const bank_cardpay_sale *sale) {
    return sale != NULL && sale->status == BANK_SALE_FINISHED && sale->type == MONEY_BANK_TYPE_CHARGE;
}

core_str_t money_bank_status_name(uint8_t status) {
    if (status < BANK_SALE_FINISHED || status > BANK_SALE_OTHER) return core_str_from_cstr("");
    return core_str_from_cstr(status_names[status]);
}

const money_bank_night *money_bank_night_of(const money_bank_bank *state, int32_t night) {
    uint32_t position;
    if (state == NULL) return NULL;
    position = money_bank_night_index(state, night);
    return position == MONEY_BANK_NIGHT_ABSENT ? NULL : &state->night[position];
}

size_t money_bank_nights_between(const money_bank_bank *state, const money_bank_span *span,
                                 const money_bank_night **out, size_t cap) {
    size_t count = 0;
    uint32_t used;
    if (state == NULL || span == NULL || out == NULL || cap == 0 || span->from_night > span->to_night) return 0;
    used = money_bank_nights_used(state);
    for (uint32_t position = money_bank_night_lower(state, span->from_night); position < used && count < cap; position++) {
        if (state->night[position].night > span->to_night) break;
        out[count++] = &state->night[position];
    }
    return count;
}

bool money_bank_night_final(const money_bank_bank *state, int32_t night) {
    if (state == NULL || !money_bank_night_in_range(night)) return false;
    return state->taken_up_to_utc >= eutime_night_start_utc(night + 1, MONEY_BANK_UTC_OFFSET_S);
}

bool money_bank_nights_full(const money_bank_bank *state) {
    return state != NULL && state->n_nights >= MONEY_BANK_NIGHTS_CAP;
}

int64_t money_bank_taken_up_to(const money_bank_bank *state) {
    return state == NULL ? 0 : state->taken_up_to_utc;
}

int64_t money_bank_newest_utc(const money_bank_bank *state) {
    return state == NULL ? 0 : state->newest_utc;
}

int32_t money_bank_frozen_up_to(const money_bank_bank *state) {
    return state == NULL ? 0 : state->frozen_up_to_night;
}

const bank_cardpay_sale *money_bank_sale_of(const money_bank_bank *state, const uint8_t sale_id[BANK_ID_BYTES]) {
    uint32_t position;
    if (state == NULL || sale_id == NULL) return NULL;
    position = money_bank_kept_index(state, sale_id);
    return position == MONEY_BANK_KEPT_ABSENT ? NULL : &state->kept[position];
}

size_t money_bank_night_sales(const money_bank_bank *state, int32_t night, const bank_cardpay_sale **out, size_t cap) {
    money_bank_sale_list list = {.out = out, .cap = cap, .found = 0};
    if (state == NULL || out == NULL || cap == 0) return 0;
    return money_bank_collect(state, night, MONEY_BANK_LIST_ALL, &list);
}

size_t money_bank_till_sales(const money_bank_bank *state, int32_t night, money_bank_sale_list *list) {
    if (list != NULL) list->found = 0;
    if (state == NULL || list == NULL || list->out == NULL || list->cap == 0) return 0;
    return money_bank_collect(state, night, MONEY_BANK_LIST_COUNTED_TILL, list);
}
