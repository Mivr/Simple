#include <string.h>

#include "systems/club/bank/cardpay/src/cardpay_internal.h"

uint32_t cardpay_nights_used(const cardpay_slice_t *slice) {
    return slice->n_nights < CARDPAY_NIGHTS_CAP ? slice->n_nights : CARDPAY_NIGHTS_CAP;
}

uint32_t cardpay_night_lower_bound(const cardpay_slice_t *slice, int32_t night) {
    uint32_t low = 0, high = cardpay_nights_used(slice);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (slice->nights[middle].night < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t cardpay_night_index(const cardpay_slice_t *slice, int32_t night) {
    uint32_t position = cardpay_night_lower_bound(slice, night);
    if (position < cardpay_nights_used(slice) && slice->nights[position].night == night) return position;
    return CARDPAY_NIGHT_ABSENT;
}

bool cardpay_night_needs_room(const cardpay_slice_t *slice, int32_t night) {
    return cardpay_night_index(slice, night) == CARDPAY_NIGHT_ABSENT &&
           cardpay_nights_used(slice) >= CARDPAY_NIGHTS_CAP;
}

static bool same_id(const uint8_t *kept_id, const uint8_t *sale_id) {
    size_t position;
    for (position = 0; position < CLUB_ID_BYTES; position++) {
        if (kept_id[position] != sale_id[position]) return false;
    }
    return true;
}

uint32_t cardpay_kept_index(const cardpay_slice_t *slice, const uint8_t sale_id[CLUB_ID_BYTES]) {
    uint32_t position;
    if (cardpay_id_is_zero(sale_id)) return CARDPAY_KEPT_ABSENT;
    for (position = 0; position < CARDPAY_KEPT_CAP; position++) {
        if (same_id(slice->kept[position].sale_id, sale_id)) return position;
    }
    return CARDPAY_KEPT_ABSENT;
}

static bool comes_before(const cardpay_sale_t *earlier, const cardpay_sale_t *later) {
    if (earlier->ins_utc != later->ins_utc) return earlier->ins_utc < later->ins_utc;
    return memcmp(earlier->sale_id, later->sale_id, CLUB_ID_BYTES) < 0;
}

static void insert_earliest(const cardpay_sale_t **out, size_t *count, size_t cap, const cardpay_sale_t *sale) {
    size_t position = *count < cap ? *count : cap;
    if (position == cap && !comes_before(sale, out[cap - 1u])) return;
    if (position == cap) position = cap - 1u;
    while (position > 0 && comes_before(sale, out[position - 1u])) {
        out[position] = out[position - 1u];
        position--;
    }
    out[position] = sale;
    if (*count < cap) (*count)++;
}

static bool listed(const cardpay_sale_t *sale, int32_t night, cardpay_list_t which) {
    if (cardpay_id_is_zero(sale->sale_id) || sale->night != night) return false;
    if (which == CARDPAY_LIST_ALL) return true;
    return cardpay_counted(sale) && (sale->flags & CARDPAY_FLAG_TILL) != 0;
}

size_t cardpay_collect(const cardpay_slice_t *slice, int32_t night, cardpay_list_t which, const cardpay_sale_t **out,
                       size_t cap, size_t *found) {
    uint32_t position;
    size_t count = 0;
    *found = 0;
    for (position = 0; position < CARDPAY_KEPT_CAP; position++) {
        const cardpay_sale_t *sale = &slice->kept[position];
        if (!listed(sale, night, which)) continue;
        (*found)++;
        insert_earliest(out, &count, cap, sale);
    }
    return count;
}
