#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/src/cardpay_internal.h"

static void emit_reply(rx_emit_t *out, const ev_t *command, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, cardpay_row(type), payload, bytes)) return;
    fact.h.corr = command->h.corr;
    fact.h.mono_ms = command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

static void reject(rx_emit_t *out, const ev_t *command, const uint8_t *sale_id, int32_t night, uint8_t reason) {
    cardpay_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    if (sale_id != NULL) memcpy(rejected.sale, sale_id, CLUB_ID_BYTES);
    rejected.night = night;
    rejected.command = command->h.type;
    rejected.reason = reason;
    emit_reply(out, command, CARDPAY_REJECTED, &rejected, sizeof rejected);
}

static uint8_t sale_refusal(const cardpay_slice_t *slice, const cardpay_sale_t *sale, uint32_t kept_at) {
    uint8_t problem = cardpay_sale_problem(sale);
    if (problem != CARDPAY_VALID) return problem;
    if (kept_at == CARDPAY_KEPT_ABSENT && sale->night <= slice->frozen_up_to_night) return CARDPAY_REJECT_TOO_OLD;
    if (cardpay_night_needs_room(slice, sale->night)) return CARDPAY_REJECT_FULL;
    return CARDPAY_VALID;
}

static void react_sale(const cardpay_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    cardpay_sale_t sale;
    uint32_t kept_at;
    uint8_t refusal;
    if (!ev_get(command, cardpay_row(CARDPAY_PUT_SALE), &sale, sizeof sale)) return;
    kept_at = cardpay_kept_index(slice, sale.sale_id);
    refusal = sale_refusal(slice, &sale, kept_at);
    if (refusal != CARDPAY_VALID) {
        reject(out, command, sale.sale_id, sale.night, refusal);
        return;
    }
    if (kept_at != CARDPAY_KEPT_ABSENT && memcmp(&slice->kept[kept_at], &sale, sizeof sale) == 0) return;
    emit_reply(out, command, CARDPAY_SALE_SET, &sale, sizeof sale);
}

static bool mark_adds_nothing(const cardpay_slice_t *slice, int64_t up_to_utc) {
    int64_t stored = slice->taken_up_to_utc;
    if (up_to_utc <= stored) return true;
    return up_to_utc - stored < CARDPAY_TAKEN_STEP_S &&
           eutime_night(up_to_utc, CLUB_UTC_OFFSET_S) == eutime_night(stored, CLUB_UTC_OFFSET_S);
}

static void react_mark(const cardpay_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    cardpay_taken_up_to_t mark;
    if (!ev_get(command, cardpay_row(CARDPAY_PUT_TAKEN_UP_TO), &mark, sizeof mark)) return;
    if (cardpay_mark_problem(&mark) != CARDPAY_VALID) {
        reject(out, command, NULL, 0, CARDPAY_REJECT_BAD_TIME);
        return;
    }
    if (mark_adds_nothing(slice, mark.up_to_utc)) return;
    emit_reply(out, command, CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

void cardpay_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    const cardpay_slice_t *slice;
    if (slices == NULL || slices[0] == NULL || event == NULL || out == NULL) return;
    slice = slices[0];
    switch (event->h.type) {
    case CARDPAY_PUT_SALE: react_sale(slice, event, out); break;
    case CARDPAY_PUT_TAKEN_UP_TO: react_mark(slice, event, out); break;
    default: break;
    }
}
