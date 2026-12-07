#include "systems/money/invoices/invoices/tests/invoices_direct.h"

#include <stddef.h>
#include <string.h>

static money_invoices_state direct_state;
static money_ledger_shared_state direct_ledger_state;
static money_bank_state direct_bank_state;
static uint64_t direct_seq;
static bool direct_whole = true;
static bool direct_shared_whole = true;
static uint32_t direct_records;
static uint32_t direct_ibans;
static uint32_t direct_pool;

static uint32_t direct_bound(uint32_t value, uint32_t cap) {
    return value < cap ? value : cap;
}

static uint32_t direct_most(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static void direct_mark(void) {
    const money_invoices_slice *slice = &direct_state.invoices;
    direct_records = direct_most(direct_records, direct_bound(slice->n_records, MONEY_INVOICES_CAP));
    direct_ibans = direct_most(direct_ibans, direct_bound(slice->n_ibans, MONEY_INVOICES_IBANS_CAP));
    direct_pool = direct_most(direct_pool, direct_bound(slice->text_used, MONEY_INVOICES_POOL_BYTES));
}

static void direct_clear_invoices(void) {
    money_invoices_slice *slice = &direct_state.invoices;
    size_t counters = offsetof(money_invoices_slice, pool) - offsetof(money_invoices_slice, n_records);
    direct_mark();
    memset(slice->records, 0, direct_records * sizeof slice->records[0]);
    memset(slice->ibans, 0, direct_ibans * sizeof slice->ibans[0]);
    memset(&slice->n_records, 0, counters);
    memset(slice->pool, 0, direct_pool);
}

static void direct_clear_shared(void) {
    money_ledger_shared_ledger *ledger = &direct_ledger_state.ledger;
    money_bank_bank *bank = &direct_bank_state.bank;
    memset(ledger->entries, 0, direct_bound(ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP) * sizeof ledger->entries[0]);
    memset(bank->request, 0, direct_bound(bank->n_requests, MONEY_BANK_REQUESTS_CAP) * sizeof bank->request[0]);
    ledger->n_entries = 0;
    bank->n_requests = 0;
}

void invoices_direct_reset(void) {
    if (direct_whole) memset(&direct_state, 0, sizeof direct_state);
    if (!direct_whole) direct_clear_invoices();
    if (direct_shared_whole) memset(&direct_ledger_state, 0, sizeof direct_ledger_state);
    if (direct_shared_whole) memset(&direct_bank_state, 0, sizeof direct_bank_state);
    if (!direct_shared_whole) direct_clear_shared();
    direct_whole = false;
    direct_shared_whole = false;
    direct_records = 0;
    direct_ibans = 0;
    direct_pool = 0;
    direct_seq = 1;
}

money_invoices_slice *direct_invoices(void) {
    direct_whole = true;
    return &direct_state.invoices;
}

const money_invoices_slice *direct_invoices_view(void) {
    return &direct_state.invoices;
}

void direct_counters(uint32_t records, uint32_t ibans, uint32_t text_used) {
    direct_state.invoices.n_records = records;
    direct_state.invoices.n_ibans = ibans;
    direct_state.invoices.text_used = text_used;
    direct_mark();
}

money_ledger_shared_ledger *invoices_direct_ledger(void) {
    direct_shared_whole = true;
    return &direct_ledger_state.ledger;
}

money_bank_bank *invoices_direct_bank(void) {
    direct_shared_whole = true;
    return &direct_bank_state.bank;
}

money_ledger_shared_ledger *direct_ledger_entries(void) {
    return &direct_ledger_state.ledger;
}

money_bank_bank *direct_bank_requests(void) {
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

void invoices_direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink) {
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

bool invoices_direct_fold(const bench_record *record, int64_t time_us) {
    const ev_fold *fold = direct_folder(record->kind);
    ev_head head = {.len = record->length, .kind = record->kind, .seq = direct_seq++, .time_us = time_us};
    if (fold == NULL) return record->kind == INVOICES_ANSWERED_FILES || record->kind == INVOICES_ANSWERED_LIST;
    if (record->length < fold->least) return false;
    fold->fold((unsigned char *)&direct_state + money_invoices_module.selectors[0].offset, &head, record->bytes);
    direct_mark();
    return true;
}
