#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_model.h"

enum { OFFSET_S = 7200, NIGHTS = 1024, RING = 4096, ROWS = 160, LAST_REJECT_NIGHT_REASON = 5 };

typedef struct model_night {
    int32_t night;
    uint8_t source;
    uint8_t dropped;
    uint32_t refused;
    int64_t bar_total;
    int64_t door_total;
} model_night;

typedef struct model_row {
    bool used;
    money_sales_receipt receipt;
} model_row;

static struct {
    model_night night[NIGHTS];
    uint32_t used_nights;
    uint32_t stored_nights;
    money_sales_shared_kept ring[RING];
    model_row row[ROWS];
    int64_t taken;
    uint32_t n_kept;
    uint32_t kept_next;
    uint32_t n_rejected;
    int32_t frozen;
} model;

static void count_rejected(void) {
    if (model.n_rejected < UINT32_MAX) model.n_rejected++;
}

void sales_shared_model_reset(void) {
    memset(&model, 0, sizeof model);
}

static bool receipt_fields_valid(const money_sales_receipt *fact) {
    bool zero = true;
    for (uint32_t index = 0; index < sizeof fact->reserved; index++) zero = zero && fact->reserved[index] == 0;
    return zero && fact->receipt != 0 && fact->reg >= 1 && fact->reg <= 3 && fact->status >= 1 && fact->status <= 3 &&
           fact->kind >= 1 && fact->kind <= 2;
}

static bool receipt_time_valid(const money_sales_receipt *fact) {
    if (fact->night < MONEY_NIGHT_MIN || fact->night > MONEY_NIGHT_MAX || fact->complete_utc < 0) return false;
    if (fact->status != MONEY_RECEIPT_COMPLETE) return true;
    return fact->complete_utc > 0 && eutime_night(fact->complete_utc, OFFSET_S) == fact->night;
}

static bool receipt_amounts_valid(const money_sales_receipt *fact) {
    const int64_t amounts[4] = {fact->cash_cents, fact->card_cents, fact->other_cents, fact->tip_cents};
    for (uint32_t index = 0; index < 4; index++) {
        if (amounts[index] < 0 || amounts[index] > 10000000) return false;
    }
    return amounts[3] <= amounts[0] + amounts[1] + amounts[2];
}

static int find_night(int32_t night) {
    for (uint32_t index = 0; index < model.used_nights; index++) {
        if (model.night[index].night == night) return (int)index;
    }
    return -1;
}

static model_night *night_or_new(int32_t night) {
    uint32_t place = 0;
    int found = find_night(night);
    if (found >= 0) return &model.night[found];
    if (model.used_nights >= NIGHTS) return NULL;
    while (place < model.used_nights && model.night[place].night < night) place++;
    for (uint32_t index = model.used_nights; index > place; index--) model.night[index] = model.night[index - 1u];
    memset(&model.night[place], 0, sizeof model.night[place]);
    model.night[place].night = night;
    model.used_nights++;
    model.stored_nights = model.used_nights;
    return &model.night[place];
}

static money_sales_shared_kept kept_of(const money_sales_receipt *fact) {
    money_sales_shared_kept kept;
    memset(&kept, 0, sizeof kept);
    kept.receipt = fact->receipt;
    kept.night = fact->night;
    kept.complete_utc = fact->status == MONEY_RECEIPT_COMPLETE ? fact->complete_utc : 0;
    kept.cash_cents = fact->cash_cents;
    kept.card_cents = fact->card_cents;
    kept.other_cents = fact->other_cents;
    kept.tip_cents = fact->tip_cents;
    kept.reg = fact->reg;
    kept.status = fact->status;
    kept.kind = fact->kind;
    return kept;
}

static uint32_t ring_slot_for(uint32_t receipt) {
    for (uint32_t slot = 0; slot < RING; slot++) {
        if (model.ring[slot].receipt == receipt) return slot;
    }
    return RING;
}

static uint32_t claim_slot(void) {
    uint32_t slot = model.kept_next % RING;
    if (model.ring[slot].receipt != 0 && model.ring[slot].night > model.frozen) model.frozen = model.ring[slot].night;
    if (model.ring[slot].receipt == 0 && model.n_kept < RING) model.n_kept++;
    model.kept_next = (slot + 1u) % RING;
    return slot;
}

static model_row *row_for(uint32_t receipt) {
    model_row *free_row = NULL;
    for (uint32_t index = 0; index < ROWS; index++) {
        if (model.row[index].used && model.row[index].receipt.receipt == receipt) return &model.row[index];
        if (!model.row[index].used && free_row == NULL) free_row = &model.row[index];
    }
    return free_row;
}

static void accept_receipt(const money_sales_receipt *fact, model_night *night) {
    model_row *row = row_for(fact->receipt);
    uint32_t slot = ring_slot_for(fact->receipt);
    if (night->source == MONEY_SOURCE_TOTALS) {
        night->dropped = 1;
        night->bar_total = 0;
        night->door_total = 0;
    }
    night->source = MONEY_SOURCE_RECEIPTS;
    if (slot == RING) slot = claim_slot();
    row->used = true;
    row->receipt = *fact;
    model.ring[slot] = kept_of(fact);
}

void model_receipt(const money_sales_receipt *fact) {
    money_sales_receipt normal = *fact;
    model_night *night;
    if (normal.status == MONEY_RECEIPT_VOID) normal.cash_cents = normal.card_cents = normal.other_cents = normal.tip_cents = 0;
    night = receipt_fields_valid(&normal) && receipt_time_valid(&normal) && receipt_amounts_valid(&normal)
                ? night_or_new(normal.night)
                : NULL;
    if (night == NULL) {
        count_rejected();
        return;
    }
    accept_receipt(&normal, night);
}

void model_totals_set(const money_sales_night_totals *fact) {
    bool valid = fact->reserved == 0 && fact->night >= MONEY_NIGHT_MIN && fact->night <= MONEY_NIGHT_MAX;
    model_night *night;
    valid = valid && fact->bar_cents >= 0 && fact->bar_cents <= 100000000 && fact->door_cents >= 0;
    valid = valid && fact->door_cents <= 100000000;
    night = valid ? night_or_new(fact->night) : NULL;
    if (night == NULL || night->source == MONEY_SOURCE_RECEIPTS) {
        count_rejected();
        return;
    }
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_total = fact->bar_cents;
    night->door_total = fact->door_cents;
}

void model_totals_dropped(const money_sales_night_totals *fact) {
    int found = find_night(fact->night);
    if (found < 0 || model.night[found].source != MONEY_SOURCE_TOTALS) return;
    model.night[found].source = MONEY_SOURCE_NONE;
    model.night[found].dropped = 1;
    model.night[found].bar_total = 0;
    model.night[found].door_total = 0;
}

void model_mark(const money_sales_mark *fact) {
    if (fact->up_to_utc > model.taken) model.taken = fact->up_to_utc;
}

void model_rejected(const money_sales_rejected *fact) {
    int found = find_night(fact->night);
    count_rejected();
    if (fact->reason != LAST_REJECT_NIGHT_REASON || found < 0) return;
    if (model.night[found].refused < UINT32_MAX) model.night[found].refused++;
}

static void preset_nights(uint8_t choice, money_sales_shared_sales *image) {
    if ((choice & 3u) == 0 || (choice & 3u) == 3u) return;
    for (uint32_t index = 0; index < NIGHTS; index++) {
        model.night[index] = (model_night){.night = BENCH_FIRST_NIGHT + (int32_t)index, .source = MONEY_SOURCE_TOTALS};
        image->nights[index].night = BENCH_FIRST_NIGHT + (int32_t)index;
        image->nights[index].source = MONEY_SOURCE_TOTALS;
    }
    model.used_nights = NIGHTS;
    model.stored_nights = (choice & 3u) == 2u ? UINT32_MAX : NIGHTS;
    image->n_nights = model.stored_nights;
}

static int32_t foreign_night(uint32_t index) {
    if (index % 97u == 0) return INT32_MAX;
    if (index % 89u == 0) return INT32_MIN;
    return 20000 + (int32_t)(index * 7919u % 3000u);
}

static void preset_ring(uint8_t choice, uint32_t raw, money_sales_shared_sales *image) {
    uint8_t mode = (choice >> 2) & 3u;
    if (mode == 0) return;
    if (mode != 2u) {
        for (uint32_t slot = 0; slot < RING; slot++) {
            model.ring[slot] = (money_sales_shared_kept){.receipt = MODEL_FOREIGN_FIRST + slot, .night = foreign_night(slot),
                                                         .status = MONEY_RECEIPT_OPEN, .reg = 2, .kind = 1};
        }
        memcpy(image->kept, model.ring, sizeof model.ring);
        model.n_kept = RING;
    } else {
        model.n_kept = UINT32_MAX;
    }
    model.kept_next = mode == 1u ? raw % RING : UINT32_MAX - raw % 3u;
    image->n_kept = model.n_kept;
    image->kept_next = model.kept_next;
}

static void preset_scalars(uint8_t choice, uint32_t raw, money_sales_shared_sales *image) {
    uint8_t mode = (choice >> 4) & 3u;
    if (mode == 1u) model.n_rejected = UINT32_MAX - raw % 3u;
    if (mode == 2u) {
        model.frozen = INT32_MAX;
        model.taken = INT64_MAX;
    }
    if (mode == 3u) {
        model.frozen = INT32_MIN;
        model.taken = 1;
    }
    image->n_rejected = model.n_rejected;
    image->frozen_up_to_night = model.frozen;
    image->taken_up_to_utc = model.taken;
}

void model_preset(uint8_t choice, uint32_t raw, money_sales_shared_sales *image) {
    memset(image, 0, sizeof *image);
    preset_nights(choice, image);
    preset_ring(choice, raw, image);
    preset_scalars(choice, raw, image);
}

static void tally_time(money_sales_shared_night *record, const money_sales_receipt *fact, int64_t scale) {
    uint32_t lane = fact->reg == MONEY_REG_DOOR ? 0u : 1u;
    int64_t income = (int64_t)fact->cash_cents + fact->card_cents + fact->other_cents - fact->tip_cents;
    int64_t start = eutime_night_start_utc(fact->night, OFFSET_S);
    int64_t hour = fact->complete_utc <= start ? 0 : (fact->complete_utc - start) / 3600;
    uint32_t part = eutime_local_day(fact->complete_utc, OFFSET_S) > fact->night ? 1u : 0u;
    money_sales_shared_split *split = &record->split[lane][part];
    money_sales_hour *slot = &record->hours[lane][hour > 23 ? 23 : hour];
    split->cash_cents += scale * fact->cash_cents;
    split->card_cents += scale * fact->card_cents;
    split->other_cents += scale * fact->other_cents;
    split->tip_cents += scale * fact->tip_cents;
    if (scale < 0) split->refund_cents += -scale * ((int64_t)fact->cash_cents + fact->card_cents + fact->other_cents);
    if (scale > 0 && slot->receipts < UINT16_MAX) slot->receipts++;
    slot->cents = (int32_t)((uint32_t)slot->cents + (uint32_t)(scale * income));
}

static int64_t *register_column(money_sales_shared_night *record, uint8_t reg) {
    if (reg == MONEY_REG_DOOR) return &record->door_cents;
    return reg == MONEY_REG_BAR ? &record->bar_cents : &record->other_reg_cents;
}

static void contribute_complete(money_sales_shared_night *record, const money_sales_receipt *fact, int64_t scale) {
    int64_t payments = (int64_t)fact->cash_cents + fact->card_cents + fact->other_cents;
    if (scale > 0) record->receipts++;
    if (scale < 0) record->refunds++;
    *register_column(record, fact->reg) += scale * (payments - fact->tip_cents);
    record->cash_cents += scale * fact->cash_cents;
    record->card_cents += scale * fact->card_cents;
    record->other_pay_cents += scale * fact->other_cents;
    record->tip_cents += scale * fact->tip_cents;
    if (fact->reg != MONEY_REG_OTHER && fact->complete_utc > 0) tally_time(record, fact, scale);
}

static void contribute(money_sales_shared_night *record, const money_sales_receipt *fact) {
    int64_t scale = fact->kind == MONEY_RECEIPT_REFUND ? -1 : 1;
    if (fact->status == MONEY_RECEIPT_VOID) record->voided++;
    if (fact->status == MONEY_RECEIPT_OPEN) {
        record->open++;
        record->open_cents += scale * ((int64_t)fact->cash_cents + fact->card_cents + fact->other_cents);
    }
    if (fact->status == MONEY_RECEIPT_COMPLETE) contribute_complete(record, fact, scale);
}

static void build_night(money_sales_shared_night *record, const model_night *meta) {
    record->night = meta->night;
    record->source = meta->source;
    record->totals_dropped = meta->dropped;
    record->refused = meta->refused;
    if (meta->source == MONEY_SOURCE_TOTALS) {
        record->bar_cents = meta->bar_total;
        record->door_cents = meta->door_total;
    }
    for (uint32_t index = 0; index < ROWS; index++) {
        if (model.row[index].used && model.row[index].receipt.night == meta->night) contribute(record, &model.row[index].receipt);
    }
}

void sales_shared_model_build(money_sales_shared_sales *expected) {
    memset(expected, 0, sizeof *expected);
    for (uint32_t index = 0; index < model.used_nights; index++) build_night(&expected->nights[index], &model.night[index]);
    memcpy(expected->kept, model.ring, sizeof model.ring);
    expected->taken_up_to_utc = model.taken;
    expected->n_nights = model.stored_nights;
    expected->n_kept = model.n_kept;
    expected->kept_next = model.kept_next;
    expected->frozen_up_to_night = model.frozen;
    expected->n_rejected = model.n_rejected;
}
