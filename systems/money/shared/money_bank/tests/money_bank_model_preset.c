#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/tests/money_bank_model.h"

static void preset_nights(model *wanted, uint32_t raw) {
    for (uint32_t index = 0; index < MODEL_NIGHTS; index++) {
        model_night *night = &wanted->night[index];
        night->night = 20000 + (int32_t)index;
        night->sales = raw % 3u + index % 5u;
        night->amount = (int64_t)index * 100;
        night->commission = (int64_t)raw % 7;
    }
    wanted->n_nights = MODEL_NIGHTS;
}

static void preset_ring(model *wanted, uint32_t raw) {
    for (uint32_t index = 0; index < MODEL_KEPT; index++) {
        bank_cardpay_sale *sale = &wanted->kept[index];
        memset(sale, 0, sizeof *sale);
        memcpy(sale->sale_id, &index, sizeof index);
        sale->sale_id[BANK_ID_BYTES - 1u] = 0x5A;
        sale->sale_id[4] = 1;
        sale->night = 20000 + (int32_t)(index % 40u);
        sale->ins_utc = 1700000000 + (int64_t)index;
        sale->amount_cents = 100;
        sale->status = 1;
        sale->type = 5;
        sale->flags = 1;
    }
    wanted->n_kept = raw % 5u == 0 ? UINT32_MAX : MODEL_KEPT;
    wanted->kept_next = raw % 2u == 0 ? UINT32_MAX - raw % 9u : raw % MODEL_KEPT;
    wanted->frozen = (int32_t)(raw % 11u);
}

static void preset_requests(model *wanted, uint32_t raw) {
    uint32_t filled = MODEL_REQUESTS - 1u - raw % 8u;
    for (uint32_t index = 0; index < filled; index++) {
        model_request *record = &wanted->request[index];
        memset(record, 0, sizeof *record);
        record->requested_by = 3;
        record->amount = 1000;
        record->due_day = 20000;
        record->status = (uint8_t)(1u + index % 3u);
        record->iban_len = 22;
        memcpy(record->iban, "BG92PRQX40017766554433", 22);
        record->reason_len = 1u + index % 5u;
        memset(record->reason, 'q', record->reason_len);
        if (record->status == 2) {
            record->paid_by = 1;
            record->closed_by = 4;
        }
        if (record->status == 3) record->closed_by = 5;
    }
    wanted->n_requests = filled;
    wanted->pool_used = MODEL_POOL - raw % 150u;
}

static void preset_extremes(model *wanted, uint32_t raw) {
    model_night *night = &wanted->night[0];
    memset(night, 0, sizeof *night);
    night->night = 20792;
    night->sales = UINT32_MAX - raw % 2u;
    night->refused = UINT32_MAX - raw % 2u;
    night->amount = raw % 2u == 0 ? INT64_MAX - (int64_t)raw % 100 : INT64_MIN + (int64_t)raw % 100;
    night->commission = INT64_MAX - 3;
    night->not_counted_amount = INT64_MIN + 3;
    wanted->n_nights = 1;
    wanted->n_rejected = UINT32_MAX - raw % 3u;
    wanted->n_request_rejected = UINT32_MAX - raw % 2u;
    wanted->n_reason_refused = UINT32_MAX - raw % 2u;
}

static void preset_counts(model *wanted, uint32_t raw) {
    wanted->n_nights = raw % 2u == 0 ? UINT32_MAX : 2049u;
    wanted->n_requests = raw % 3u == 0 ? UINT32_MAX : 2049u;
    wanted->pool_used = UINT32_MAX - raw % 4u;
    wanted->n_kept = UINT32_MAX;
    wanted->kept_next = UINT32_MAX;
}

void money_bank_model_preset(model *wanted, uint8_t selector, uint32_t raw) {
    uint8_t choice = selector % 8u;
    if (choice == 1 || choice == 6) preset_nights(wanted, raw);
    if (choice == 2 || choice == 7) preset_ring(wanted, raw);
    if (choice == 3 || choice == 6) preset_requests(wanted, raw);
    if (choice == 4 || choice == 7) preset_extremes(wanted, raw);
    if (choice == 5) preset_counts(wanted, raw);
}

static void export_requests(const model *wanted, money_bank_bank *state) {
    uint32_t offset = 0;
    for (uint32_t index = 0; index < MODEL_REQUESTS; index++) {
        const model_request *from = &wanted->request[index];
        money_bank_request *target = &state->request[index];
        target->request = from->status == 0 ? 0 : index + 1u;
        target->requested_by = from->requested_by;
        target->requested_utc = from->requested_at;
        target->amount_cents = from->amount;
        target->due_day = from->due_day;
        target->paid_day = from->paid_day;
        target->closed_by = from->closed_by;
        target->closed_utc = from->closed_at;
        target->status = from->status;
        target->paid_by = from->paid_by;
        target->iban_len = from->iban_len;
        target->text_missing = from->text_missing;
        memcpy(target->iban, from->iban, sizeof target->iban);
        memcpy(target->txn, from->txn, sizeof target->txn);
        target->reason_len = (uint16_t)from->reason_len;
        target->reason_at = offset;
        memcpy(state->reasons + offset, from->reason, from->reason_len);
        offset += from->reason_len;
    }
}

static void export_nights(const model *wanted, money_bank_bank *state) {
    for (uint32_t index = 0; index < MODEL_NIGHTS; index++) {
        const model_night *from = &wanted->night[index];
        money_bank_night *target = &state->night[index];
        target->night = from->night;
        target->sales = from->sales;
        target->other_sales = from->other_sales;
        target->not_counted = from->not_counted;
        target->refused = from->refused;
        target->amount_cents = from->amount;
        target->tip_cents = from->tip;
        target->other_cents = from->other;
        target->commission_cents = from->commission;
        target->not_counted_cents = from->not_counted_amount;
    }
}

void model_export(const model *wanted, money_bank_bank *state) {
    memset(state, 0, sizeof *state);
    export_nights(wanted, state);
    memcpy(state->kept, wanted->kept, sizeof state->kept);
    export_requests(wanted, state);
    state->taken_up_to_utc = wanted->taken_up_to;
    state->newest_utc = wanted->newest;
    state->frozen_up_to_night = wanted->frozen;
    state->n_nights = wanted->n_nights;
    state->n_kept = wanted->n_kept;
    state->kept_next = wanted->kept_next;
    state->n_requests = wanted->n_requests;
    state->n_rejected = wanted->n_rejected;
    state->n_request_rejected = wanted->n_request_rejected;
    state->n_reason_refused = wanted->n_reason_refused;
    state->reasons_used = wanted->pool_used;
}
