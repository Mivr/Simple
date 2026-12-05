#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

static const char RESERVED[] = "reserved";
static const char REASON_LEN[] = "reason_len";
static const char NO_REQUEST[] = "reason_without_request";

static bool reason_ready(const money_convert *money, uint32_t request) {
    return money_convert_stage_owns(&money->reason, request, OLD_PAYREQ_FIELD_REASON) && money_convert_stage_complete(&money->reason);
}

static bank_payreq_added added_event(const old_payreq_request_t *old, uint16_t reason) {
    bank_payreq_added event;
    memset(&event, 0, sizeof event);
    event.request = old->request;
    event.requested_by = old->requested_by;
    event.amount_cents = old->amount_cents;
    event.due_day = old->due_day;
    event.reason_len = reason;
    event.iban_len = old->iban_len;
    event.text_missing = reason == 0 ? 1 : 0;
    memcpy(event.iban, old->iban, sizeof event.iban);
    return event;
}

convert_rc money_convert_write_request(money_convert *money, convert *frame) {
    old_payreq_request_t old;
    bank_payreq_added event;
    money_convert_out out = {BANK_PAYREQ_ADDED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    uint16_t reason = 0;
    memcpy(&old, money->hold.record, sizeof old);
    if (reason_ready(money, old.request)) reason = money->reason.state.len;
    event = added_event(&old, reason);
    memcpy(money->payload, &event, sizeof event);
    memcpy(money->payload + sizeof event, money->reason.text, reason);
    out.bytes = (uint32_t)(sizeof event + reason);
    out.when = old.requested_utc;
    out.text_bytes = reason;
    return money_convert_emit(money, frame, &out);
}

static convert_rc hold_request(money_convert *money, const convert_old *record, convert *frame) {
    old_payreq_request_t old;
    memcpy(&old, record->payload, sizeof old);
    if (old.reserved != 0 || !money_convert_zero(old.reserved2, sizeof old.reserved2)) {
        return money_convert_stop(frame, BANK_PAYREQ_ADDED, RESERVED, old.reserved);
    }
    if (old.reason_len == 0 || old.reason_len > BANK_REASON_MAX) {
        return money_convert_stop(frame, BANK_PAYREQ_ADDED, REASON_LEN, old.reason_len);
    }
    money_convert_keep_held(money, record, MONEY_CONVERT_HELD_REQUEST);
    money_convert_stage_open(&money->reason, old.request, OLD_PAYREQ_FIELD_REASON, BANK_REASON_MAX);
    return CONVERT_OK;
}

static bool reason_expected(const money_convert *money, uint32_t request) {
    const money_bank_request *known = money_bank_request_of(&money->bank.bank, request);
    return known != NULL;
}

static convert_rc write_reason(money_convert *money, convert *frame) {
    bank_payreq_reason_set event;
    uint16_t length = money->reason.state.len;
    money_convert_out out = {BANK_PAYREQ_REASON_SET, (uint32_t)(sizeof event + length), CONVERT_TIME_RULES, 0, length};
    memset(&event, 0, sizeof event);
    event.request = money->reason.owner;
    event.text_bytes = length;
    memcpy(money->payload, &event, sizeof event);
    memcpy(money->payload + sizeof event, money->reason.text, length);
    return money_convert_emit(money, frame, &out);
}

static bool reason_opens(money_convert *money, const textparts_part_t *part, uint32_t request) {
    if (part->part != 0 || !reason_expected(money, request)) return false;
    money_convert_stage_open(&money->reason, request, part->field, BANK_REASON_MAX);
    return true;
}

static convert_rc reason_alone(money_convert *money, const convert_old *record, convert *frame) {
    textparts_part_t part;
    uint32_t request = 0;
    convert_rc result;
    bool owned;
    if (!money_convert_part_of(record, &part, &request) || part.field != OLD_PAYREQ_FIELD_REASON) {
        return money_convert_stop(frame, BANK_PAYREQ_REASON_SET, NO_REQUEST, request);
    }
    owned = money_convert_stage_owns(&money->reason, request, part.field);
    if (owned && money_convert_stage_repeats(&money->reason, &part)) return CONVERT_OK;
    if (!owned && !reason_opens(money, &part, request)) return money_convert_stop(frame, BANK_PAYREQ_REASON_SET, NO_REQUEST, request);
    result = money_convert_stage_apply(&money->reason, &part, frame, BANK_PAYREQ_REASON_SET);
    if (result != CONVERT_OK || !money_convert_stage_complete(&money->reason)) return result;
    return write_reason(money, frame);
}

static convert_rc write_marked(money_convert *money, const convert_old *record, convert *frame) {
    old_payreq_paid_t old;
    bank_payreq_payment_marked event;
    money_convert_out out = {BANK_PAYREQ_PAYMENT_MARKED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    memcpy(&old, record->payload, sizeof old);
    memset(&event, 0, sizeof event);
    event.request = old.request;
    event.marked_by = old.marked_by;
    event.paid_day = old.paid_day;
    event.paid_by = old.paid_by;
    memcpy(event.reserved, old.reserved, sizeof event.reserved);
    memcpy(event.txn, old.txn, sizeof event.txn);
    out.when = old.marked_utc;
    memcpy(money->payload, &event, sizeof event);
    return money_convert_emit(money, frame, &out);
}

static convert_rc write_cancel(money_convert *money, const convert_old *record, convert *frame) {
    old_payreq_cancel_t old;
    bank_payreq_cancel_recorded event;
    money_convert_out out = {BANK_PAYREQ_CANCEL_RECORDED, sizeof event, CONVERT_TIME_WHEN, 0, 0};
    memcpy(&old, record->payload, sizeof old);
    event.request = old.request;
    event.cancelled_by = old.cancelled_by;
    out.when = old.cancelled_utc;
    memcpy(money->payload, &event, sizeof event);
    return money_convert_emit(money, frame, &out);
}

convert_rc money_convert_payreq(money_convert *money, const convert_old *record, convert *frame) {
    if (record->type == OLD_PAYREQ_ADDED) return hold_request(money, record, frame);
    if (record->type == OLD_PAYREQ_PAYMENT_MARKED) return write_marked(money, record, frame);
    if (record->type == OLD_PAYREQ_CANCEL_RECORDED) return write_cancel(money, record, frame);
    return reason_alone(money, record, frame);
}
