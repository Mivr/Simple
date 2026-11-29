#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/src/sales_internal.h"

static void emit_reply(rx_emit_t *out, const ev_t *command, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, sales_row(type), payload, bytes)) return;
    fact.h.corr = command->h.corr;
    fact.h.mono_ms = command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

static void reject(rx_emit_t *out, const ev_t *command, uint32_t receipt, int32_t night, uint8_t reason) {
    sales_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.receipt = receipt;
    rejected.night = night;
    rejected.command = command->h.type;
    rejected.reason = reason;
    emit_reply(out, command, SALES_REJECTED, &rejected, sizeof rejected);
}

static bool night_needs_room(const sales_slice_t *slice, int32_t night) {
    return sales_night_index(slice, night) == SALES_NIGHT_ABSENT && sales_nights_used(slice) >= SALES_NIGHTS_CAP;
}

static uint8_t receipt_refusal(const sales_slice_t *slice, const sales_receipt_t *receipt, uint32_t kept_at) {
    uint8_t problem = sales_receipt_problem(receipt);
    if (problem != SALES_VALID) return problem;
    if (kept_at == SALES_KEPT_ABSENT && receipt->night <= slice->frozen_up_to_night) return SALES_REJECT_TOO_OLD;
    if (night_needs_room(slice, receipt->night)) return SALES_REJECT_FULL;
    return SALES_VALID;
}

static void drop_totals_of(const sales_slice_t *slice, const ev_t *command, int32_t night, rx_emit_t *out) {
    sales_night_totals_t dropped;
    uint32_t at = sales_night_index(slice, night);
    if (at == SALES_NIGHT_ABSENT || slice->nights[at].source != SALES_SOURCE_TOTALS) return;
    memset(&dropped, 0, sizeof dropped);
    dropped.night = night;
    dropped.bar_cents = slice->nights[at].bar_cents;
    dropped.door_cents = slice->nights[at].door_cents;
    emit_reply(out, command, SALES_NIGHT_TOTALS_DROPPED, &dropped, sizeof dropped);
}

static void react_receipt(const sales_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    sales_receipt_t receipt;
    uint32_t kept_at;
    uint8_t refusal;
    if (!ev_get(command, sales_row(SALES_PUT_RECEIPT), &receipt, sizeof receipt)) return;
    sales_normalise(&receipt);
    kept_at = sales_kept_index(slice, receipt.receipt);
    refusal = receipt_refusal(slice, &receipt, kept_at);
    if (refusal != SALES_VALID) {
        reject(out, command, receipt.receipt, receipt.night, refusal);
        return;
    }
    if (kept_at != SALES_KEPT_ABSENT && sales_kept_matches(&slice->kept[kept_at], &receipt)) return;
    drop_totals_of(slice, command, receipt.night, out);
    emit_reply(out, command, SALES_RECEIPT_SET, &receipt, sizeof receipt);
}

static uint8_t totals_refusal(const sales_slice_t *slice, const sales_night_totals_t *totals) {
    uint8_t problem = sales_totals_problem(totals);
    uint32_t at;
    if (problem != SALES_VALID) return problem;
    at = sales_night_index(slice, totals->night);
    if (at != SALES_NIGHT_ABSENT && slice->nights[at].source == SALES_SOURCE_RECEIPTS) {
        return SALES_REJECT_HAS_RECEIPTS;
    }
    if (night_needs_room(slice, totals->night)) return SALES_REJECT_FULL;
    return SALES_VALID;
}

static bool totals_already_stored(const sales_slice_t *slice, const sales_night_totals_t *totals) {
    uint32_t at = sales_night_index(slice, totals->night);
    if (at == SALES_NIGHT_ABSENT) return false;
    return slice->nights[at].source == SALES_SOURCE_TOTALS && slice->nights[at].bar_cents == totals->bar_cents &&
           slice->nights[at].door_cents == totals->door_cents;
}

static void react_totals(const sales_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    sales_night_totals_t totals;
    uint8_t refusal;
    if (!ev_get(command, sales_row(SALES_PUT_NIGHT_TOTALS), &totals, sizeof totals)) return;
    refusal = totals_refusal(slice, &totals);
    if (refusal != SALES_VALID) {
        reject(out, command, 0, totals.night, refusal);
        return;
    }
    if (totals_already_stored(slice, &totals)) return;
    emit_reply(out, command, SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
}

static bool mark_adds_nothing(const sales_slice_t *slice, int64_t up_to_utc) {
    int64_t stored = slice->taken_up_to_utc;
    if (up_to_utc <= stored) return true;
    return up_to_utc - stored < SALES_TAKEN_STEP_S &&
           eutime_night(up_to_utc, CLUB_UTC_OFFSET_S) == eutime_night(stored, CLUB_UTC_OFFSET_S);
}

static void react_mark(const sales_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    sales_taken_up_to_t mark;
    if (!ev_get(command, sales_row(SALES_PUT_TAKEN_UP_TO), &mark, sizeof mark)) return;
    if (sales_mark_problem(&mark) != SALES_VALID) {
        reject(out, command, 0, 0, SALES_REJECT_BAD_TIME);
        return;
    }
    if (mark_adds_nothing(slice, mark.up_to_utc)) return;
    emit_reply(out, command, SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

void sales_react(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    const sales_slice_t *slice;
    if (slices == NULL || slices[0] == NULL || e == NULL || out == NULL) return;
    slice = slices[0];
    switch (e->h.type) {
    case SALES_PUT_RECEIPT: react_receipt(slice, e, out); break;
    case SALES_PUT_NIGHT_TOTALS: react_totals(slice, e, out); break;
    case SALES_PUT_TAKEN_UP_TO: react_mark(slice, e, out); break;
    default: break;
    }
}
