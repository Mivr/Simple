#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/tests/money_bank_model.h"

static const char *const valid_ibans[] = {
    "BG92PRQX40017766554433", "DE26700222004400556677", "NL62TSTB0123987654", "MT55PRQX99001234567890ABCDEFGHIJKL",
};

int64_t money_bank_model_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

static bool iban_ok(const bank_payreq_added *added) {
    if (added->iban_len < 15 || added->iban_len > 34) return false;
    for (size_t index = added->iban_len; index < sizeof added->iban; index++) {
        if (added->iban[index] != 0) return false;
    }
    for (size_t row = 0; row < sizeof valid_ibans / sizeof valid_ibans[0]; row++) {
        if (strlen(valid_ibans[row]) == added->iban_len && memcmp(valid_ibans[row], added->iban, added->iban_len) == 0) {
            return true;
        }
    }
    return false;
}

static bool added_numbers_ok(const bank_payreq_added *added) {
    if (added->request < 1 || added->request > 2048 || added->requested_by == 0) return false;
    if (added->amount_cents < 1 || added->amount_cents > 10000000) return false;
    return added->due_day >= 10957 && added->due_day <= 47481;
}

static bool added_text_ok(const bank_payreq_added *added, uint32_t tail) {
    if (added->reason_len > 140 || tail != added->reason_len || added->text_missing > 1) return false;
    return (added->reason_len == 0) == (added->text_missing == 1);
}

static bool added_ok(const bank_payreq_added *added, uint32_t tail) {
    if (!added_numbers_ok(added) || !iban_ok(added) || !added_text_ok(added, tail)) return false;
    return added->reserved[0] == 0 && added->reserved[1] == 0;
}

static bool same_request(const model_request *known, const bank_payreq_added *added) {
    return known->requested_by == added->requested_by && known->amount == added->amount_cents &&
           known->due_day == added->due_day && known->iban_len == added->iban_len &&
           memcmp(known->iban, added->iban, sizeof known->iban) == 0;
}

static void record_added(model *wanted, const model_fact *fact, const bank_payreq_added *added) {
    model_request *record = &wanted->request[added->request - 1u];
    uint32_t used = money_bank_model_used(wanted->pool_used, MODEL_POOL);
    memset(record, 0, sizeof *record);
    record->requested_by = added->requested_by;
    record->requested_at = money_bank_model_seconds(fact->time_us);
    record->amount = added->amount_cents;
    record->due_day = added->due_day;
    record->status = 1;
    record->iban_len = added->iban_len;
    memcpy(record->iban, added->iban, sizeof record->iban);
    record->text_missing = added->text_missing;
    if (added->reason_len == 0) return;
    if (used + added->reason_len > MODEL_POOL) {
        record->text_missing = 1;
        money_bank_model_count(&wanted->n_reason_refused);
        return;
    }
    record->reason_len = added->reason_len;
    memcpy(record->reason, fact->bytes + sizeof *added, added->reason_len);
    wanted->pool_used = used + added->reason_len;
}

static void repeat_added(model *wanted, const model_request *known, const model_fact *fact,
                         const bank_payreq_added *added) {
    bool agrees = known->text_missing != 0 ||
                  (known->reason_len == added->reason_len &&
                   memcmp(known->reason, fact->bytes + sizeof *added, added->reason_len) == 0);
    if (!agrees) money_bank_model_count(&wanted->n_reason_refused);
}

void model_apply_added(model *wanted, const model_fact *fact) {
    bank_payreq_added added;
    uint32_t used = money_bank_model_used(wanted->n_requests, MODEL_REQUESTS);
    memcpy(&added, fact->bytes, sizeof added);
    if (!added_ok(&added, fact->length - (uint32_t)sizeof added)) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    if (added.request <= used && same_request(&wanted->request[added.request - 1u], &added)) {
        repeat_added(wanted, &wanted->request[added.request - 1u], fact, &added);
        return;
    }
    if (added.request != used + 1u) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    record_added(wanted, fact, &added);
    wanted->n_requests = added.request;
}

static bool nonzero_txn(const uint8_t *txn) {
    for (int index = 0; index < BANK_ID_BYTES; index++) {
        if (txn[index] != 0) return true;
    }
    return false;
}

static bool paid_ok(const bank_payreq_payment_marked *paid) {
    bool has_txn = nonzero_txn(paid->txn);
    if (paid->marked_by == 0 || paid->reserved[0] != 0 || paid->reserved[1] != 0 || paid->reserved[2] != 0) return false;
    if (paid->paid_by == 1) return !has_txn;
    return paid->paid_by == 2 && has_txn;
}

static bool paid_again(const model_request *record, const bank_payreq_payment_marked *paid) {
    if (record == NULL || record->status != 2) return false;
    if (record->paid_day != paid->paid_day || record->paid_by != paid->paid_by) return false;
    return record->closed_by == paid->marked_by && memcmp(record->txn, paid->txn, sizeof record->txn) == 0;
}

static model_request *request_known(model *wanted, uint32_t request) {
    uint32_t used = money_bank_model_used(wanted->n_requests, MODEL_REQUESTS);
    return request >= 1 && request <= used ? &wanted->request[request - 1u] : NULL;
}

void model_apply_paid(model *wanted, const bank_payreq_payment_marked *paid, int64_t seconds) {
    model_request *record = request_known(wanted, paid->request);
    if (!paid_ok(paid)) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    if (paid_again(record, paid)) return;
    if (record == NULL || record->status != 1) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    record->status = 2;
    record->paid_day = paid->paid_day;
    record->paid_by = paid->paid_by;
    record->closed_by = paid->marked_by;
    record->closed_at = seconds;
    memcpy(record->txn, paid->txn, sizeof record->txn);
}

void model_apply_cancelled(model *wanted, const bank_payreq_cancel_recorded *cancelled, int64_t seconds) {
    model_request *record = request_known(wanted, cancelled->request);
    if (cancelled->cancelled_by == 0) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    if (record != NULL && record->status == 3 && record->closed_by == cancelled->cancelled_by) return;
    if (record == NULL || record->status != 1) {
        money_bank_model_count(&wanted->n_request_rejected);
        return;
    }
    record->status = 3;
    record->closed_by = cancelled->cancelled_by;
    record->closed_at = seconds;
}

static void apply_cardpay(model *wanted, const model_fact *fact) {
    bank_cardpay_sale sale;
    bank_cardpay_mark mark;
    bank_cardpay_rejected rejected;
    if (fact->kind == BANK_CARDPAY_SALE_SET) {
        memcpy(&sale, fact->bytes, sizeof sale);
        model_apply_sale(wanted, &sale);
    } else if (fact->kind == BANK_CARDPAY_TAKEN_UP_TO) {
        memcpy(&mark, fact->bytes, sizeof mark);
        model_apply_mark(wanted, &mark);
    } else {
        memcpy(&rejected, fact->bytes, sizeof rejected);
        model_apply_rejected(wanted, &rejected);
    }
}

static void apply_payreq(model *wanted, const model_fact *fact) {
    bank_payreq_payment_marked paid;
    bank_payreq_cancel_recorded cancelled;
    if (fact->kind == BANK_PAYREQ_ADDED) {
        model_apply_added(wanted, fact);
    } else if (fact->kind == BANK_PAYREQ_PAYMENT_MARKED) {
        memcpy(&paid, fact->bytes, sizeof paid);
        model_apply_paid(wanted, &paid, money_bank_model_seconds(fact->time_us));
    } else if (fact->kind == BANK_PAYREQ_CANCEL_RECORDED) {
        memcpy(&cancelled, fact->bytes, sizeof cancelled);
        model_apply_cancelled(wanted, &cancelled, money_bank_model_seconds(fact->time_us));
    } else {
        money_bank_model_count(&wanted->n_request_rejected);
    }
}

void money_bank_model_apply(model *wanted, const model_fact *fact) {
    bool cardpay = fact->kind == BANK_CARDPAY_SALE_SET || fact->kind == BANK_CARDPAY_TAKEN_UP_TO ||
                   fact->kind == BANK_CARDPAY_REJECTED;
    if (cardpay) apply_cardpay(wanted, fact);
    else apply_payreq(wanted, fact);
}
