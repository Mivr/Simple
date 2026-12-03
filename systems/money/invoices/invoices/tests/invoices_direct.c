#include "systems/money/invoices/invoices/tests/invoices_direct.h"

#include <string.h>

static money_invoices_state direct_state;
static money_ledger_shared_state direct_ledger_state;
static money_bank_state direct_bank_state;
static uint64_t direct_seq;

void direct_reset(void) {
    memset(&direct_state, 0, sizeof direct_state);
    memset(&direct_ledger_state, 0, sizeof direct_ledger_state);
    memset(&direct_bank_state, 0, sizeof direct_bank_state);
    direct_seq = 1;
}

money_invoices_slice *direct_invoices(void) {
    return &direct_state.invoices;
}

money_ledger_shared_ledger *direct_ledger(void) {
    return &direct_ledger_state.ledger;
}

money_bank_bank *direct_bank(void) {
    return &direct_bank_state.bank;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= BENCH_RECORDS || length > BENCH_RECORD_BYTES) return NULL;
    sink->record[index].kind = kind;
    sink->record[index].length = length;
    memset(sink->record[index].bytes, 0, length);
    return sink->record[index].bytes;
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits = sink->reserves;
}

static const ev_handler *direct_handler(uint16_t kind) {
    for (uint32_t index = 0; index < invoices_module.handler_count; index++) {
        if (invoices_module.handlers[index].kind == kind) return &invoices_module.handlers[index];
    }
    return NULL;
}

void direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink) {
    const ev_handler *handler = direct_handler(request->kind);
    uint32_t fixed = handler == NULL ? 0u : handler->least;
    ev_view_read reads[3] = {{.state = &direct_state.invoices, .bytes = sizeof direct_state.invoices},
                             {.state = &direct_ledger_state.ledger, .bytes = sizeof direct_ledger_state.ledger},
                             {.state = &direct_bank_state.bank, .bytes = sizeof direct_bank_state.bank}};
    ev_view view = {.reads = reads, .read_count = 3, .system = BENCH_SYSTEM, .tail = request->bytes + fixed,
                    .tail_bytes = request->length - fixed};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = request->length, .kind = request->kind, .seq = direct_seq++, .time_us = time_us};
    memset(sink, 0, sizeof *sink);
    if (handler == NULL || request->length < fixed) return;
    if (view.tail_bytes == 0u) view.tail = NULL;
    handler->handle(&view, &head, request->bytes, &out);
}

static const ev_fold *direct_folder(uint16_t kind) {
    const ev_selector *selector = &money_invoices_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

bool direct_fold(const bench_record *record, int64_t time_us) {
    const ev_fold *fold = direct_folder(record->kind);
    ev_head head = {.len = record->length, .kind = record->kind, .seq = direct_seq++, .time_us = time_us};
    if (fold == NULL) return record->kind == INVOICES_ANSWERED_FILES || record->kind == INVOICES_ANSWERED_LIST;
    if (record->length < fold->least) return false;
    fold->fold((unsigned char *)&direct_state + money_invoices_module.selectors[0].offset, &head, record->bytes);
    return true;
}
