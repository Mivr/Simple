#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

static money_bank_state bank_state;
static money_sales_shared_state sales_state;

money_bank_bank *direct_bank(void) {
    return &bank_state.bank;
}

money_sales_shared_sales *direct_sales(void) {
    return &sales_state.sales;
}

void direct_reset(void) {
    memset(&bank_state, 0, sizeof bank_state);
    memset(&sales_state, 0, sizeof sales_state);
}

static const ev_fold *fold_of(const ev_module *module, uint16_t kind) {
    const ev_selector *selector = &module->selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static bool fold_into(const ev_fold *fold, void *state, const void *bytes, uint32_t length) {
    ev_head head = {.len = length, .seq = 1, .time_us = (int64_t)BENCH_NOW * BENCH_MICROSECONDS};
    if (fold == NULL || length < fold->least) return false;
    head.kind = fold->kind;
    fold->fold(state, &head, bytes);
    return true;
}

bool direct_fold_bank(uint16_t kind, const void *bytes, uint32_t length) {
    return fold_into(fold_of(&money_bank_module, kind), &bank_state, bytes, length);
}

bool direct_sale(const bank_cardpay_sale *sale) {
    return direct_fold_bank(BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
}

bool cardpay_direct_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return direct_fold_bank(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

bool direct_fold_sales(uint16_t kind, const void *bytes, uint32_t length) {
    return fold_into(fold_of(&money_sales_shared_module, kind), &sales_state, bytes, length);
}

money_sales_receipt direct_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents) {
    money_sales_receipt made;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = eutime_night(complete_utc, MONEY_BANK_UTC_OFFSET_S);
    made.complete_utc = complete_utc;
    made.card_cents = card_cents;
    made.reg = MONEY_REG_BAR;
    made.status = MONEY_RECEIPT_COMPLETE;
    made.kind = MONEY_RECEIPT_SALE;
    return made;
}

bool direct_put_receipt(const money_sales_receipt *receipt) {
    return direct_fold_sales(MONEY_SALES_RECEIPT_SET, receipt, sizeof *receipt);
}

bool direct_sales_mark(int64_t up_to_utc) {
    money_sales_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.up_to_utc = up_to_utc;
    return direct_fold_sales(MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void sink_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < cardpay_module.handler_count; index++) {
        if (cardpay_module.handlers[index].kind == kind) return &cardpay_module.handlers[index];
    }
    return NULL;
}

const direct_sink *cardpay_direct_run(uint16_t kind, const void *payload, uint32_t bytes, const money_bank_bank *bank) {
    static direct_sink sink;
    ev_view_read reads[1] = {{.state = bank, .bytes = sizeof(money_bank_bank)}};
    ev_view view = {.reads = reads, .read_count = bank == NULL ? 0u : 1u};
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .host = &sink};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = (int64_t)BENCH_NOW * BENCH_MICROSECONDS};
    const ev_handler *handler = handler_of(kind);
    memset(&sink, 0, sizeof sink);
    if (handler != NULL && bytes >= handler->least) handler->handle(&view, &head, payload, &out);
    return &sink;
}

bool cardpay_direct_only_rejected(const direct_sink *sink, uint8_t command, uint8_t reason) {
    bank_cardpay_rejected rejected;
    if (sink->reserves != 1 || sink->commits != 1 || sink->kinds[0] != BANK_CARDPAY_REJECTED) return false;
    if (sink->lengths[0] != sizeof rejected) return false;
    memcpy(&rejected, sink->bytes[0], sizeof rejected);
    return rejected.command == command && rejected.reason == reason;
}
