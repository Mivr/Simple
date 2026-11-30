#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/src/cardpay_internal.h"

static const char *const status_names[] = {
    "", "finished", "error", "pending", "refunded", "cancelled", "disputed", "other",
};

bool cardpay_counted(const cardpay_sale_t *sale) {
    return sale != NULL && sale->status == CARDPAY_STATUS_FINISHED && sale->type == CARDPAY_TYPE_CHARGE;
}

core_str_t cardpay_status_name(uint8_t status) {
    if (status < CARDPAY_STATUS_FINISHED || status > CARDPAY_STATUS_OTHER) return core_str_from_cstr("");
    return core_str_from_cstr(status_names[status]);
}

const cardpay_night_t *cardpay_night(const cardpay_slice_t *cardpay, int32_t night) {
    uint32_t position;
    if (cardpay == NULL) return NULL;
    position = cardpay_night_index(cardpay, night);
    return position == CARDPAY_NIGHT_ABSENT ? NULL : &cardpay->nights[position];
}

size_t cardpay_nights_between(const cardpay_slice_t *cardpay, int32_t from_night, int32_t to_night,
                              const cardpay_night_t **out, size_t cap) {
    uint32_t position, used;
    size_t count = 0;
    if (cardpay == NULL || out == NULL || cap == 0 || from_night > to_night) return 0;
    used = cardpay_nights_used(cardpay);
    for (position = cardpay_night_lower_bound(cardpay, from_night); position < used && count < cap; position++) {
        if (cardpay->nights[position].night > to_night) break;
        out[count++] = &cardpay->nights[position];
    }
    return count;
}

bool cardpay_night_final(const cardpay_slice_t *cardpay, int32_t night) {
    if (cardpay == NULL || !cardpay_night_in_range(night)) return false;
    return cardpay->taken_up_to_utc >= eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
}

bool cardpay_nights_full(const cardpay_slice_t *cardpay) {
    return cardpay != NULL && cardpay->n_nights >= CARDPAY_NIGHTS_CAP;
}

int64_t cardpay_taken_up_to(const cardpay_slice_t *cardpay) {
    return cardpay == NULL ? 0 : cardpay->taken_up_to_utc;
}

int64_t cardpay_newest_utc(const cardpay_slice_t *cardpay) {
    return cardpay == NULL ? 0 : cardpay->newest_utc;
}

int32_t cardpay_frozen_up_to(const cardpay_slice_t *cardpay) {
    return cardpay == NULL ? 0 : cardpay->frozen_up_to_night;
}

const cardpay_sale_t *cardpay_sale(const cardpay_slice_t *cardpay, const uint8_t sale_id[CLUB_ID_BYTES]) {
    uint32_t position;
    if (cardpay == NULL || sale_id == NULL) return NULL;
    position = cardpay_kept_index(cardpay, sale_id);
    return position == CARDPAY_KEPT_ABSENT ? NULL : &cardpay->kept[position];
}

size_t cardpay_night_sales(const cardpay_slice_t *cardpay, int32_t night, const cardpay_sale_t **out, size_t cap) {
    size_t found;
    if (cardpay == NULL || out == NULL || cap == 0) return 0;
    return cardpay_collect(cardpay, night, CARDPAY_LIST_ALL, out, cap, &found);
}
