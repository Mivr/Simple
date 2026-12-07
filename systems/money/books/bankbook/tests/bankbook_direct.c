#include "systems/money/books/bankbook/tests/bankbook_direct.h"

#include <string.h>

enum { DIRECT_SCRATCH_BYTES = 8192 };

static bankbook_state direct_state;
static _Alignas(16) unsigned char direct_scratch[DIRECT_SCRATCH_BYTES];
static uint64_t direct_seq;

void bankbook_direct_reset(void) {
    memset(&direct_state, 0, sizeof direct_state);
    direct_seq = 1;
}

bankbook_book *bankbook_direct_book(void) {
    return &direct_state.book;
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

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = bankbook_module.scratch_bytes;
    return bankbook_module.scratch_bytes <= sizeof direct_scratch ? direct_scratch : NULL;
}

static void *direct_no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

static const ev_handler *direct_handler(uint16_t kind) {
    for (uint32_t index = 0; index < bankbook_module.handler_count; index++) {
        if (bankbook_module.handlers[index].kind == kind) return &bankbook_module.handlers[index];
    }
    return NULL;
}

void bankbook_direct_handle(const bench_record *request, int64_t time_us, direct_sink *sink) {
    const ev_handler *handler = direct_handler(request->kind);
    uint32_t fixed = handler == NULL ? 0u : handler->least;
    ev_view_read reads[1] = {{.state = &direct_state.book, .bytes = sizeof direct_state.book}};
    ev_view view = {.reads = reads, .read_count = 1, .system = BENCH_SYSTEM, .tail = request->bytes + fixed,
                    .tail_bytes = request->length - fixed};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch_of, .host = sink};
    ev_head head = {.len = request->length, .kind = request->kind, .seq = direct_seq++, .time_us = time_us};
    sink->reserves = 0;
    sink->commits = 0;
    if (handler == NULL || request->length < fixed) return;
    if (view.tail_bytes == 0u) view.tail = NULL;
    handler->handle(&view, &head, request->bytes, &out);
}

void direct_handle_blind(const bench_record *request, direct_sink *sink) {
    const ev_handler *handler = direct_handler(request->kind);
    uint32_t fixed = handler == NULL ? 0u : handler->least;
    ev_view view = {.reads = NULL, .read_count = 0, .system = BENCH_SYSTEM, .tail = request->bytes + fixed,
                    .tail_bytes = request->length - fixed};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_no_scratch, .host = sink};
    ev_head head = {.len = request->length, .kind = request->kind, .seq = direct_seq++};
    sink->reserves = 0;
    sink->commits = 0;
    if (handler == NULL || request->length < fixed) return;
    handler->handle(&view, &head, request->bytes, &out);
}

static const ev_fold *direct_folder(uint16_t kind) {
    const ev_selector *selector = &bankbook_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

bool bankbook_direct_fold(const bench_record *record, int64_t time_us) {
    const ev_fold *fold = direct_folder(record->kind);
    ev_head head = {.len = record->length, .kind = record->kind, .seq = direct_seq++, .time_us = time_us};
    if (fold == NULL) return record->kind == BOOKS_ANSWERED_LINES || record->kind == BOOKS_ANSWERED_BATCH;
    if (record->length < fold->least) return false;
    fold->fold((unsigned char *)&direct_state + bankbook_module.selectors[0].offset, &head, record->bytes);
    return true;
}
