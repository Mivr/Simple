#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_bank/tests/money_bank_model.h"

uint32_t money_bank_model_used(uint32_t count, uint32_t cap) {
    return count > cap ? cap : count;
}

void money_bank_model_count(uint32_t *counter) {
    if (*counter != UINT32_MAX) *counter += 1u;
}

static void sat_add(int64_t *total, int64_t delta) {
    uint64_t room_up = (uint64_t)INT64_MAX - (uint64_t)*total;
    uint64_t room_down = (uint64_t)*total + ((uint64_t)1 << 63);
    if (delta >= 0 && room_up < (uint64_t)delta) *total = INT64_MAX;
    else if (delta < 0 && room_down < (uint64_t)(-delta)) *total = INT64_MIN;
    else *total += delta;
}

static void step(uint32_t *counter, int direction) {
    if (direction > 0) money_bank_model_count(counter);
    else if (*counter > 0) *counter -= 1u;
}

static void tally(model_night *night, const bank_cardpay_sale *sale, int direction) {
    bool counted = sale->status == 1 && sale->type == 5;
    int64_t sign = direction;
    if (!counted) {
        step(&night->not_counted, direction);
        sat_add(&night->not_counted_amount, sign * sale->amount_cents);
        return;
    }
    sat_add(&night->commission, sign * sale->commission_cents);
    if ((sale->flags & 1) != 0) {
        step(&night->sales, direction);
        sat_add(&night->amount, sign * sale->amount_cents);
        sat_add(&night->tip, sign * sale->tip_cents);
    } else {
        step(&night->other_sales, direction);
        sat_add(&night->other, sign * sale->amount_cents);
    }
}

static bool id_zero(const uint8_t *identity) {
    for (int index = 0; index < BANK_ID_BYTES; index++) {
        if (identity[index] != 0) return false;
    }
    return true;
}

static bool sale_fields_ok(const bank_cardpay_sale *sale) {
    if (id_zero(sale->sale_id) || sale->status < 1 || sale->status > 7) return false;
    return (sale->flags & 0xFC) == 0 && sale->reserved == 0;
}

static bool sale_time_ok(const bank_cardpay_sale *sale) {
    if (sale->night < 10957 || sale->night > 47481 || sale->ins_utc <= 0) return false;
    return eutime_night(sale->ins_utc, 7200) == sale->night;
}

static bool sale_amounts_ok(const bank_cardpay_sale *sale) {
    int64_t size = sale->amount_cents < 0 ? -(int64_t)sale->amount_cents : sale->amount_cents;
    if (size > 10000000 || sale->tip_cents < 0 || sale->tip_cents > size) return false;
    return sale->commission_cents >= 0 && sale->commission_cents <= 10000000;
}

static bool sale_ok(const bank_cardpay_sale *sale) {
    return sale_fields_ok(sale) && sale_time_ok(sale) && sale_amounts_ok(sale);
}

static uint32_t night_position(const model *wanted, int32_t night) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    uint32_t position = 0;
    while (position < used && wanted->night[position].night < night) position++;
    return position;
}

static model_night *night_find(model *wanted, int32_t night) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    uint32_t position = night_position(wanted, night);
    return position < used && wanted->night[position].night == night ? &wanted->night[position] : NULL;
}

static model_night *night_slot(model *wanted, int32_t night) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    uint32_t position = night_position(wanted, night);
    if (position < used && wanted->night[position].night == night) return &wanted->night[position];
    if (used >= MODEL_NIGHTS) return NULL;
    for (uint32_t index = used; index > position; index--) wanted->night[index] = wanted->night[index - 1u];
    memset(&wanted->night[position], 0, sizeof wanted->night[position]);
    wanted->night[position].night = night;
    wanted->n_nights = used + 1u;
    return &wanted->night[position];
}

static uint32_t kept_position(const model *wanted, const uint8_t *identity) {
    for (uint32_t index = 0; index < MODEL_KEPT; index++) {
        if (memcmp(wanted->kept[index].sale_id, identity, BANK_ID_BYTES) == 0) return index;
    }
    return MODEL_KEPT;
}

static uint32_t take_ring_slot(model *wanted) {
    uint32_t slot = wanted->kept_next % MODEL_KEPT;
    uint8_t zero[BANK_ID_BYTES] = {0};
    bool occupied = memcmp(wanted->kept[slot].sale_id, zero, BANK_ID_BYTES) != 0;
    if (occupied && wanted->kept[slot].night > wanted->frozen) wanted->frozen = wanted->kept[slot].night;
    if (!occupied && wanted->n_kept < MODEL_KEPT) wanted->n_kept += 1u;
    wanted->kept_next = (slot + 1u) % MODEL_KEPT;
    return slot;
}

static bool has_room(const model *wanted, int32_t night) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    uint32_t position = night_position(wanted, night);
    bool present = position < used && wanted->night[position].night == night;
    return present || used < MODEL_NIGHTS;
}

void model_apply_sale(model *wanted, const bank_cardpay_sale *sale) {
    uint32_t slot;
    model_night *night;
    if (!sale_ok(sale) || !has_room(wanted, sale->night)) {
        money_bank_model_count(&wanted->n_rejected);
        return;
    }
    slot = kept_position(wanted, sale->sale_id);
    if (slot < MODEL_KEPT) {
        night = night_find(wanted, wanted->kept[slot].night);
        if (night != NULL) tally(night, &wanted->kept[slot], -1);
    }
    night = night_slot(wanted, sale->night);
    if (night != NULL) tally(night, sale, 1);
    if (slot >= MODEL_KEPT) slot = take_ring_slot(wanted);
    wanted->kept[slot] = *sale;
    if (sale->ins_utc > wanted->newest) wanted->newest = sale->ins_utc;
}

void model_apply_mark(model *wanted, const bank_cardpay_mark *mark) {
    int64_t last_end = eutime_night_start_utc(47482, 7200);
    if (mark->up_to_utc <= 0 || mark->up_to_utc >= last_end) {
        money_bank_model_count(&wanted->n_rejected);
        return;
    }
    if (mark->up_to_utc > wanted->taken_up_to) wanted->taken_up_to = mark->up_to_utc;
}

void model_apply_rejected(model *wanted, const bank_cardpay_rejected *rejected) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    money_bank_model_count(&wanted->n_rejected);
    if (rejected->reason != 5) return;
    for (uint32_t index = 0; index < used; index++) {
        if (wanted->night[index].night != rejected->night) continue;
        money_bank_model_count(&wanted->night[index].refused);
        return;
    }
}
