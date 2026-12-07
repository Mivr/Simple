#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/shared/money_bank/tests/money_bank_model.h"

static void require(bool holds) {
    if (!holds) abort();
}

static void check_night(const model_night *wanted, const money_bank_night *actual) {
    require(actual->night == wanted->night && actual->sales == wanted->sales);
    require(actual->other_sales == wanted->other_sales && actual->not_counted == wanted->not_counted);
    require(actual->refused == wanted->refused && actual->reserved == 0);
    require(actual->amount_cents == wanted->amount && actual->tip_cents == wanted->tip);
    require(actual->other_cents == wanted->other && actual->commission_cents == wanted->commission);
    require(actual->not_counted_cents == wanted->not_counted_amount);
}

static void check_counts(const model *wanted, const money_bank_bank *state) {
    require(state->n_nights == wanted->n_nights && state->n_kept == wanted->n_kept);
    require(state->kept_next == wanted->kept_next && state->n_requests == wanted->n_requests);
    require(state->n_rejected == wanted->n_rejected && state->n_request_rejected == wanted->n_request_rejected);
    require(state->n_reason_refused == wanted->n_reason_refused && state->reasons_used == wanted->pool_used);
    require(state->taken_up_to_utc == wanted->taken_up_to && state->newest_utc == wanted->newest);
    require(state->frozen_up_to_night == wanted->frozen);
}

static void check_request(const model_request *wanted, const money_bank_request *actual) {
    require(actual->requested_by == wanted->requested_by && actual->requested_utc == wanted->requested_at);
    require(actual->amount_cents == wanted->amount && actual->due_day == wanted->due_day);
    require(actual->paid_day == wanted->paid_day && actual->closed_by == wanted->closed_by);
    require(actual->closed_utc == wanted->closed_at && actual->status == wanted->status);
    require(actual->paid_by == wanted->paid_by && actual->iban_len == wanted->iban_len);
    require(actual->text_missing == wanted->text_missing && actual->reserved == 0);
    require(memcmp(actual->iban, wanted->iban, sizeof actual->iban) == 0);
    require(memcmp(actual->txn, wanted->txn, sizeof actual->txn) == 0);
    require(actual->reason_len == wanted->reason_len);
}

static void check_reason(const model_request *wanted, const money_bank_bank *state, uint32_t request) {
    core_str_t reason = money_bank_reason(state, request);
    require(reason.len == wanted->reason_len);
    require(reason.len == 0 || memcmp(reason.ptr, wanted->reason, reason.len) == 0);
    require(money_bank_reason_complete(state, request) == (wanted->reason_len != 0 && wanted->text_missing == 0));
}

static void check_requests(const model *wanted, const money_bank_bank *state) {
    uint32_t used = money_bank_model_used(wanted->n_requests, MODEL_REQUESTS);
    require(money_bank_request_count(state) == used);
    for (uint32_t index = 0; index < used; index++) {
        const money_bank_request *actual = money_bank_request_of(state, index + 1u);
        require(actual != NULL && actual->request == (wanted->request[index].status == 0 ? 0u : index + 1u));
        check_request(&wanted->request[index], actual);
        check_reason(&wanted->request[index], state, index + 1u);
    }
}

static void check_nights(const model *wanted, const money_bank_bank *state) {
    uint32_t used = money_bank_model_used(wanted->n_nights, MODEL_NIGHTS);
    for (uint32_t index = 0; index < used; index++) {
        require(money_bank_night_of(state, wanted->night[index].night) != NULL);
        check_night(&wanted->night[index], &state->night[index]);
    }
    require(money_bank_nights_full(state) == (wanted->n_nights >= MODEL_NIGHTS));
}

void model_compare(const model *wanted, const money_bank_bank *state) {
    check_counts(wanted, state);
    check_nights(wanted, state);
    check_requests(wanted, state);
    require(memcmp(state->kept, wanted->kept, sizeof state->kept) == 0);
}
