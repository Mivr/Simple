#include "systems/club/bank/cardpay/tests/cpfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

const ev_type_t *cpfx_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < cardpay_n_types; row++) {
        if (cardpay_types[row].id == type_id) return &cardpay_types[row];
    }
    for (row = 0; row < sales_n_types; row++) {
        if (sales_types[row].id == type_id) return &sales_types[row];
    }
    return NULL;
}

ev_t cpfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, cpfx_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

int64_t cpfx_start(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
}

int64_t cpfx_evening(int32_t night) {
    return cpfx_start(night) + CPFX_EVENING_S;
}

void cpfx_id(uint8_t sale_id[CLUB_ID_BYTES], uint32_t number) {
    club_id_from_u32(sale_id, number);
    sale_id[CLUB_ID_BYTES - 1u] = 0xC4;
}

cardpay_sale_t cpfx_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    cardpay_sale_t sale;
    memset(&sale, 0, sizeof sale);
    cpfx_id(sale.sale_id, number);
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, CLUB_UTC_OFFSET_S);
    sale.amount_cents = amount_cents;
    sale.tip_cents = 0;
    sale.commission_cents = 0;
    sale.terminal = 16001;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    return sale;
}

cardpay_sale_t cpfx_sale(uint32_t number, int32_t night, int32_t amount_cents) {
    return cpfx_sale_at(number, cpfx_evening(night), amount_cents);
}

unsigned cpfx_react(const cardpay_slice_t *slice, const ev_t *command, ev_t *out, uint8_t cap) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = slice;
    emit.ev = out;
    emit.n = 0;
    emit.cap = cap;
    cardpay_react(slices, command, &emit);
    return emit.n;
}

unsigned cpfx_deliver(cardpay_slice_t *slice, const ev_t *command, ev_t *out) {
    unsigned emitted = cpfx_react(slice, command, out, CPFX_FACTS_CAP), position;
    for (position = 0; position < emitted && position < CPFX_FACTS_CAP; position++) cardpay_fold(slice, &out[position]);
    return emitted;
}

unsigned cpfx_put_sale(cardpay_slice_t *slice, const cardpay_sale_t *sale, ev_t *out) {
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, sale, sizeof *sale);
    return cpfx_deliver(slice, &command, out);
}

unsigned cpfx_put_mark(cardpay_slice_t *slice, int64_t up_to_utc, ev_t *out) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    ev_t command = cpfx_ev(CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark);
    return cpfx_deliver(slice, &command, out);
}

void cpfx_fold(cardpay_slice_t *slice, uint16_t type, const void *payload, size_t bytes) {
    ev_t event = cpfx_ev(type, payload, bytes);
    cardpay_fold(slice, &event);
}

void cpfx_fold_sale(cardpay_slice_t *slice, const cardpay_sale_t *sale) {
    cpfx_fold(slice, CARDPAY_SALE_SET, sale, sizeof *sale);
}

void cpfx_fold_mark(cardpay_slice_t *slice, int64_t up_to_utc) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    cpfx_fold(slice, CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

cardpay_rejected_t cpfx_rejected(const ev_t *event) {
    cardpay_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (!ev_get(event, cpfx_row(CARDPAY_REJECTED), &rejected, sizeof rejected)) rejected.reason = 0xFF;
    return rejected;
}

bool cpfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason) {
    return emitted == 1 && out[0].h.type == CARDPAY_REJECTED && cpfx_rejected(&out[0]).reason == reason;
}

cardpay_sale_t cpfx_sale_of(const ev_t *event) {
    cardpay_sale_t sale;
    memset(&sale, 0xFF, sizeof sale);
    if (!ev_get(event, cpfx_row(CARDPAY_SALE_SET), &sale, sizeof sale)) sale.reserved = 0xFF;
    return sale;
}

sales_receipt_t cpfx_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents) {
    sales_receipt_t made;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = eutime_night(complete_utc, CLUB_UTC_OFFSET_S);
    made.complete_utc = complete_utc;
    made.card_cents = card_cents;
    made.reg = SALES_REG_BAR;
    made.status = SALES_STATUS_COMPLETE;
    made.kind = SALES_KIND_SALE;
    return made;
}

void cpfx_fold_receipt(sales_slice_t *sales, const sales_receipt_t *receipt) {
    ev_t event = cpfx_ev(SALES_RECEIPT_SET, receipt, sizeof *receipt);
    sales_fold(sales, &event);
}

void cpfx_fold_sales_mark(sales_slice_t *sales, int64_t up_to_utc) {
    sales_taken_up_to_t mark = {up_to_utc};
    ev_t event = cpfx_ev(SALES_TAKEN_UP_TO, &mark, sizeof mark);
    sales_fold(sales, &event);
}
