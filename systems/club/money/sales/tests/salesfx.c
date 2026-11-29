#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/sales.h"

static rx_fold_desc_t g_folds[1];
static rx_reactor_desc_t g_reactors[1];

rx_wiring_t sfx_module_wiring(void) {
    const club_fold_t *fold = &sales_module.folds[0];
    const club_reactor_t *reactor = &sales_module.reactors[0];
    rx_wiring_t wiring;
    g_folds[0] = (rx_fold_desc_t){fold->slice, fold->in, fold->n_in, fold->fn, fold->name};
    g_reactors[0] = (rx_reactor_desc_t){reactor->in,    reactor->n_in,     reactor->reads, reactor->n_reads,
                                        reactor->emits, reactor->n_emits,  reactor->max_emit,
                                        reactor->rank,  reactor->fn,       reactor->name};
    wiring = (rx_wiring_t){sales_module.types, sales_module.n_types, g_folds, sales_module.n_folds,
                           g_reactors,         sales_module.n_reactors, (uint8_t)(SALES_SLICE + 1)};
    return wiring;
}

const ev_type_t *sfx_row(uint16_t id) {
    size_t row;
    for (row = 0; row < sales_n_types; row++) {
        if (sales_types[row].id == id) return &sales_types[row];
    }
    return NULL;
}

ev_t sfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, sfx_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

int64_t sfx_start(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
}

int64_t sfx_complete_at(int32_t night) {
    return sfx_start(night) + 36000;
}

sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg) {
    sales_receipt_t receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = id;
    receipt.night = night;
    receipt.complete_utc = status == SALES_STATUS_COMPLETE ? sfx_complete_at(night) : 0;
    receipt.cash_cents = 1200;
    receipt.card_cents = 3400;
    receipt.other_cents = 0;
    receipt.tip_cents = 150;
    receipt.reg = reg;
    receipt.status = status;
    receipt.kind = kind;
    return receipt;
}

sales_receipt_t sfx_sale(uint32_t id, int32_t night) {
    return sfx_receipt(id, night, SALES_STATUS_COMPLETE, SALES_KIND_SALE, SALES_REG_BAR);
}

void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip) {
    receipt->cash_cents = cash;
    receipt->card_cents = card;
    receipt->other_cents = other;
    receipt->tip_cents = tip;
}

unsigned sfx_react(const sales_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = slice;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    sales_react(slices, command, &emit);
    return emit.n;
}

unsigned sfx_deliver(sales_slice_t *slice, const ev_t *command, ev_t *out) {
    unsigned emitted = sfx_react(slice, command, out, 2), at;
    for (at = 0; at < emitted && at < 2; at++) sales_fold(slice, &out[at]);
    return emitted;
}

unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out) {
    ev_t command = sfx_ev(SALES_PUT_RECEIPT, receipt, sizeof *receipt);
    return sfx_deliver(slice, &command, out);
}

sales_night_totals_t sfx_totals(int32_t night, int64_t bar, int64_t door) {
    sales_night_totals_t totals;
    memset(&totals, 0, sizeof totals);
    totals.night = night;
    totals.bar_cents = bar;
    totals.door_cents = door;
    return totals;
}

unsigned sfx_put_totals(sales_slice_t *slice, int32_t night, int64_t bar, int64_t door, ev_t *out) {
    sales_night_totals_t totals = sfx_totals(night, bar, door);
    ev_t command = sfx_ev(SALES_PUT_NIGHT_TOTALS, &totals, sizeof totals);
    return sfx_deliver(slice, &command, out);
}

unsigned sfx_put_mark(sales_slice_t *slice, int64_t up_to_utc, ev_t *out) {
    sales_taken_up_to_t mark = {up_to_utc};
    ev_t command = sfx_ev(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark);
    return sfx_deliver(slice, &command, out);
}

void sfx_fold(sales_slice_t *slice, uint16_t type, const void *payload, size_t bytes) {
    ev_t event = sfx_ev(type, payload, bytes);
    sales_fold(slice, &event);
}

sales_rejected_t sfx_rejected(const ev_t *event) {
    sales_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (!ev_get(event, sfx_row(SALES_REJECTED), &rejected, sizeof rejected)) rejected.reason = 0xFF;
    return rejected;
}

bool sfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason) {
    return emitted == 1 && out[0].h.type == SALES_REJECTED && sfx_rejected(&out[0]).reason == reason;
}

void sfx_fill_nights(sales_slice_t *slice, int32_t first, unsigned count) {
    unsigned at;
    for (at = 0; at < count; at++) {
        sales_night_totals_t totals = sfx_totals(first + (int32_t)at, 100, 200);
        sfx_fold(slice, SALES_NIGHT_TOTALS_SET, &totals, sizeof totals);
    }
}

bool sfx_income_balances(const sales_night_t *night) {
    return night->bar_cents + night->door_cents + night->other_reg_cents ==
           night->cash_cents + night->card_cents + night->other_pay_cents - night->tip_cents;
}
