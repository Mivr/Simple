#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

const money_sales_shared_night *money_sales_shared_night_of(const money_sales_shared_sales *state, int32_t night) {
    uint32_t position;
    if (state == NULL) return NULL;
    position = money_sales_shared_night_index(state, night);
    return position == MONEY_SALES_SHARED_NIGHT_ABSENT ? NULL : &state->nights[position];
}

size_t money_sales_shared_nights_between(const money_sales_shared_sales *state, const money_sales_shared_range *range,
                                         const money_sales_shared_night **out, size_t capacity) {
    uint32_t used;
    size_t count = 0;
    if (state == NULL || range == NULL || out == NULL || capacity == 0 || range->first_night > range->last_night) return 0;
    used = money_sales_shared_nights_used(state);
    for (uint32_t position = money_sales_shared_night_lower(state, range->first_night);
         position < used && count < capacity; position++) {
        if (state->nights[position].night > range->last_night) break;
        out[count++] = &state->nights[position];
    }
    return count;
}

bool money_sales_shared_night_final(const money_sales_shared_sales *state, int32_t night) {
    const money_sales_shared_night *record;
    if (state == NULL || !money_sales_shared_night_valid(night)) return false;
    record = money_sales_shared_night_of(state, night);
    if (record != NULL && record->source == MONEY_SOURCE_TOTALS) return true;
    return state->taken_up_to_utc >= eutime_night_start_utc(night + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

bool money_sales_shared_nights_full(const money_sales_shared_sales *state) {
    return state != NULL && state->n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP;
}

int64_t money_sales_shared_taken_up_to(const money_sales_shared_sales *state) {
    return state == NULL ? 0 : state->taken_up_to_utc;
}

int32_t money_sales_shared_frozen_up_to(const money_sales_shared_sales *state) {
    return state == NULL ? 0 : state->frozen_up_to_night;
}

const money_sales_shared_kept *money_sales_shared_receipt(const money_sales_shared_sales *state, uint32_t receipt) {
    uint32_t slot;
    if (state == NULL) return NULL;
    slot = money_sales_shared_kept_index(state, receipt);
    return slot == MONEY_SALES_SHARED_KEPT_ABSENT ? NULL : &state->kept[slot];
}

static void insert_lowest(uint32_t *out, size_t *count, size_t capacity, uint32_t receipt) {
    size_t place = *count < capacity ? *count : capacity;
    if (place == capacity && receipt >= out[capacity - 1u]) return;
    if (place == capacity) place = capacity - 1u;
    while (place > 0 && out[place - 1u] > receipt) {
        out[place] = out[place - 1u];
        place--;
    }
    out[place] = receipt;
    if (*count < capacity) (*count)++;
}

size_t money_sales_shared_open_receipts(const money_sales_shared_sales *state, uint32_t *out, size_t capacity) {
    size_t count = 0;
    if (state == NULL || out == NULL || capacity == 0) return 0;
    for (uint32_t slot = 0; slot < MONEY_SALES_SHARED_KEPT_CAP; slot++) {
        const money_sales_shared_kept *kept = &state->kept[slot];
        if (kept->receipt != 0 && kept->status == MONEY_RECEIPT_OPEN) insert_lowest(out, &count, capacity, kept->receipt);
    }
    return count;
}

static bool comes_before(const money_sales_shared_kept *earlier, const money_sales_shared_kept *later) {
    if (earlier->complete_utc != later->complete_utc) return earlier->complete_utc < later->complete_utc;
    return earlier->receipt < later->receipt;
}

static void insert_earliest(const money_sales_shared_kept **out, size_t *count, size_t capacity,
                            const money_sales_shared_kept *kept) {
    size_t place = *count < capacity ? *count : capacity;
    if (place == capacity && !comes_before(kept, out[capacity - 1u])) return;
    if (place == capacity) place = capacity - 1u;
    while (place > 0 && comes_before(kept, out[place - 1u])) {
        out[place] = out[place - 1u];
        place--;
    }
    out[place] = kept;
    if (*count < capacity) (*count)++;
}

size_t money_sales_shared_night_receipts(const money_sales_shared_sales *state, int32_t night,
                                         const money_sales_shared_kept **out, size_t capacity) {
    size_t count = 0;
    if (state == NULL || out == NULL || capacity == 0 || !money_sales_shared_night_valid(night)) return 0;
    for (uint32_t slot = 0; slot < MONEY_SALES_SHARED_KEPT_CAP; slot++) {
        const money_sales_shared_kept *kept = &state->kept[slot];
        if (kept->receipt != 0 && kept->night == night && kept->status == MONEY_RECEIPT_COMPLETE) {
            insert_earliest(out, &count, capacity, kept);
        }
    }
    return count;
}
