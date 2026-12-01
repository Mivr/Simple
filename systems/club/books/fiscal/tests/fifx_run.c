#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { PERSON = 41, DECIDED_ON = 10, NOON_S = 43200, DAY_S = 86400 };

static const char k_reopen_note[] = "Late Z report found";

unsigned fifx_react(const fifx_books_t *books, const ev_t *command, ev_t *out) {
    const void *slices[2];
    rx_emit_t emit;
    slices[0] = &books->fiscal;
    slices[1] = &books->monthend;
    emit.ev = out;
    emit.n = 0;
    emit.cap = FIFX_FACTS_CAP;
    fiscal_react(slices, command, &emit);
    return emit.n;
}

unsigned fifx_run(fifx_books_t *books, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = fifx_ev(type, payload, bytes);
    unsigned emitted = fifx_react(books, &command, out);
    if (emitted == 1) fiscal_fold(&books->fiscal, &out[0]);
    return emitted;
}

fiscal_rejected_t fifx_rejected(const ev_t *event) {
    fiscal_rejected_t rejected;
    size_t row;
    memset(&rejected, 0xFF, sizeof rejected);
    for (row = 0; row < fiscal_n_types; row++) {
        if (fiscal_types[row].id != FISCAL_REJECTED) continue;
        if (!ev_get(event, &fiscal_types[row], &rejected, sizeof rejected)) rejected.reason = 0xFF;
    }
    return rejected;
}

static uint8_t outcome(fifx_books_t *books, uint16_t type, const void *payload, size_t bytes, uint16_t fact) {
    ev_t out[FIFX_FACTS_CAP];
    unsigned emitted = fifx_run(books, type, payload, bytes, out);
    if (emitted == 0) return FIFX_NOTHING;
    if (emitted != 1) return FIFX_ODD;
    if (out[0].h.type == fact) return FIFX_ACCEPTED;
    if (out[0].h.type == FISCAL_REJECTED) return fifx_rejected(&out[0]).reason;
    return FIFX_ODD;
}

uint8_t fifx_device_outcome(fifx_books_t *books, const fiscal_device_t *device) {
    return outcome(books, FISCAL_PUT_DEVICE, device, sizeof *device, FISCAL_DEVICE_SET);
}

uint8_t fifx_report_outcome(fifx_books_t *books, const fiscal_report_t *report) {
    return outcome(books, FISCAL_PUT_REPORT, report, sizeof *report, FISCAL_REPORT_SET);
}

bool fifx_add_device(fifx_books_t *books, const fiscal_device_t *device) {
    return fifx_device_outcome(books, device) == FIFX_ACCEPTED;
}

bool fifx_put_report(fifx_books_t *books, const fiscal_report_t *report) {
    return fifx_report_outcome(books, report) == FIFX_ACCEPTED;
}

static bool monthend_run(fifx_books_t *books, uint16_t type, const void *payload, size_t bytes) {
    const void *slices[1];
    ev_t command = fifx_ev(type, payload, bytes);
    ev_t out[FIFX_FACTS_CAP];
    rx_emit_t emit = {out, 0, FIFX_FACTS_CAP};
    slices[0] = &books->monthend;
    monthend_react(slices, &command, &emit);
    if (emit.n != 1 || out[0].h.type == MONTHEND_REJECTED) return false;
    monthend_fold(&books->monthend, &out[0]);
    return true;
}

static int64_t decided_after(int32_t month_first) {
    int32_t day = fifx_day_of(eutime_month_next(month_first), DECIDED_ON);
    return eutime_local_to_utc(day, NOON_S, CLUB_UTC_OFFSET_S);
}

monthend_close_t fifx_closing(int32_t month_first) {
    monthend_close_t closing;
    memset(&closing, 0, sizeof closing);
    closing.month_day = month_first;
    closing.person = PERSON;
    closing.decided_utc = decided_after(month_first);
    return closing;
}

bool fifx_close_month(fifx_books_t *books, int32_t month_first) {
    monthend_close_t closing = fifx_closing(month_first);
    return monthend_run(books, MONTHEND_CLOSE, &closing, sizeof closing);
}

bool fifx_reopen_month(fifx_books_t *books, int32_t month_first) {
    monthend_reopen_t reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = month_first;
    reopen.person = PERSON;
    reopen.decided_utc = decided_after(month_first) + DAY_S;
    memcpy(reopen.note, k_reopen_note, sizeof k_reopen_note - 1u);
    return monthend_run(books, MONTHEND_REOPEN, &reopen, sizeof reopen);
}

sales_receipt_t fifx_receipt(const fifx_sale_t *sale) {
    sales_receipt_t receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = sale->receipt;
    receipt.night = sale->night;
    receipt.complete_utc = eutime_night_start_utc(sale->night, CLUB_UTC_OFFSET_S) + sale->after_start_s;
    receipt.cash_cents = sale->cash_cents;
    receipt.card_cents = sale->card_cents;
    receipt.other_cents = sale->other_cents;
    receipt.tip_cents = sale->tip_cents;
    receipt.reg = sale->reg;
    receipt.status = SALES_STATUS_COMPLETE;
    receipt.kind = sale->kind;
    return receipt;
}

bool fifx_put_sale(sales_slice_t *sales, const fifx_sale_t *sale) {
    sales_receipt_t receipt = fifx_receipt(sale);
    ev_t fact = fifx_ev(SALES_RECEIPT_SET, &receipt, sizeof receipt);
    sales_fold(sales, &fact);
    return sales_receipt(sales, sale->receipt) != NULL;
}

fifx_sale_t fifx_sale(uint32_t receipt, int32_t night, uint8_t reg, int32_t card_cents, int32_t tip_cents) {
    fifx_sale_t sale;
    memset(&sale, 0, sizeof sale);
    sale.receipt = receipt;
    sale.night = night;
    sale.reg = reg;
    sale.kind = SALES_KIND_SALE;
    sale.after_start_s = FIFX_EVENING_S;
    sale.card_cents = card_cents;
    sale.tip_cents = tip_cents;
    return sale;
}
