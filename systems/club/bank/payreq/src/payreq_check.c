#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/payreq/src/payreq_internal.h"

const ev_type_t *payreq_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < payreq_n_types; row++) {
        if (payreq_types[row].id == type_id) return &payreq_types[row];
    }
    return NULL;
}

bool payreq_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t position;
    for (position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

uint32_t payreq_used(const payreq_slice_t *slice) {
    return slice->n_requests < PAYREQ_CAP ? slice->n_requests : PAYREQ_CAP;
}

static bool day_in_range(int32_t day) {
    return day >= PAYREQ_DAY_MIN && day <= PAYREQ_DAY_MAX;
}

static int32_t local_day(int64_t utc) {
    return eutime_local_day(utc, CLUB_UTC_OFFSET_S);
}

static bool request_fields_ok(const payreq_request_t *request) {
    return request->request == 0 && request->requested_by != 0 && request->reason_len >= 1 &&
           request->reason_len <= PAYREQ_REASON_MAX && request->reserved == 0 &&
           payreq_all_zero(request->reserved2, sizeof request->reserved2);
}

static bool request_iban_ok(const payreq_request_t *request) {
    core_str_t iban = {request->iban, request->iban_len};
    if (request->iban_len < WALLET_IBAN_MIN || request->iban_len > WALLET_IBAN_MAX) return false;
    if (!payreq_all_zero(request->iban + request->iban_len, (size_t)(WALLET_IBAN_MAX - request->iban_len))) {
        return false;
    }
    return wallet_iban_ok(iban);
}

static bool request_dates_ok(const payreq_request_t *request) {
    if (request->requested_utc <= 0 || !day_in_range(request->due_day)) return false;
    return request->due_day >= local_day(request->requested_utc);
}

uint8_t payreq_request_problem(const payreq_request_t *request) {
    if (!request_fields_ok(request)) return PAYREQ_REJECT_BAD_FIELD;
    if (!request_iban_ok(request)) return PAYREQ_REJECT_BAD_IBAN;
    if (request->amount_cents < 1 || request->amount_cents > PAYREQ_MAX_CENTS) return PAYREQ_REJECT_BAD_AMOUNT;
    if (!request_dates_ok(request)) return PAYREQ_REJECT_BAD_DATE;
    return PAYREQ_VALID;
}

uint8_t payreq_paid_fields_problem(const payreq_paid_t *paid) {
    bool without_txn = payreq_all_zero(paid->txn, sizeof paid->txn);
    if (paid->marked_by == 0 || !payreq_all_zero(paid->reserved, sizeof paid->reserved)) {
        return PAYREQ_REJECT_BAD_FIELD;
    }
    if (paid->paid_by == PAYREQ_PAID_BY_PERSON && without_txn) return PAYREQ_VALID;
    if (paid->paid_by == PAYREQ_PAID_BY_WALLET && !without_txn) return PAYREQ_VALID;
    return PAYREQ_REJECT_BAD_FIELD;
}

bool payreq_paid_date_ok(const payreq_paid_t *paid) {
    if (paid->marked_utc <= 0 || !day_in_range(paid->paid_day)) return false;
    return paid->paid_day <= local_day(paid->marked_utc);
}

bool payreq_owner_request(const textparts_part_t *part, uint32_t *request) {
    *request = 0;
    if (club_id_to_u32(part->owner, request)) return true;
    *request = 0;
    return false;
}

uint16_t payreq_reason_room(const payreq_text_t *text) {
    return text->reason_len < PAYREQ_REASON_MAX ? text->reason_len : (uint16_t)PAYREQ_REASON_MAX;
}
