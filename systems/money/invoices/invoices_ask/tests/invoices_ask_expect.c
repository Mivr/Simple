#include <stddef.h>
#include <string.h>

#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

static uint16_t length_of(const char *text) {
    return (uint16_t)(text == NULL ? 0u : strlen(text));
}

bool ask_bench_files_read(const char *arguments, uint8_t include_unreadable, uint32_t offset) {
    invoices_answered_files answered = {.call = invoices_ask_bench_call(INVOICES_ASK_LIST_FILES, (uint32_t)strlen(arguments)),
                                        .offset = offset, .outcome = INVOICES_OUTCOME_READ,
                                        .include_unreadable = include_unreadable};
    ask_bench_record record = {INVOICES_ANSWERED_FILES, &answered, sizeof answered, {NULL}};
    return ask_bench_record_is(INVOICES_ASK_LIST_FILES, arguments, &record);
}

bool ask_bench_list_read(uint16_t tool, const char *arguments, const invoices_answered_list *answered,
                         const char *supplier) {
    invoices_answered_list fixed = *answered;
    ask_bench_record record = {INVOICES_ANSWERED_LIST, &fixed, sizeof fixed, {supplier}};
    fixed.call = invoices_ask_bench_call(tool, (uint32_t)strlen(arguments));
    fixed.outcome = INVOICES_OUTCOME_READ;
    fixed.supplier_bytes = length_of(supplier);
    return ask_bench_record_is(tool, arguments, &record);
}

bool ask_bench_sends_file(const char *arguments, const invoices_submit_file *request, const char *path,
                          const char *drive_id) {
    invoices_submit_file fixed = *request;
    ask_bench_record record = {INVOICES_SUBMIT_FILE, &fixed, sizeof fixed, {path, drive_id}};
    fixed.call = invoices_ask_bench_call(INVOICES_ASK_SUBMIT_FILE, (uint32_t)strlen(arguments));
    fixed.path_len = length_of(path);
    fixed.drive_id_len = length_of(drive_id);
    return ask_bench_record_is(INVOICES_ASK_SUBMIT_FILE, arguments, &record);
}

bool ask_bench_sends_reading(const char *arguments, const invoices_submit_reading *request,
                             const char *const texts[ASK_BENCH_PARTS]) {
    invoices_submit_reading fixed = *request;
    ask_bench_record record = {INVOICES_SUBMIT_READING, &fixed, sizeof fixed, {texts[0], texts[1], texts[2], texts[3]}};
    fixed.call = invoices_ask_bench_call(INVOICES_ASK_SUBMIT_READING, (uint32_t)strlen(arguments));
    fixed.supplier_len = length_of(texts[0]);
    fixed.number_len = length_of(texts[1]);
    fixed.vat_no_len = length_of(texts[2]);
    fixed.note_len = length_of(texts[3]);
    return ask_bench_record_is(INVOICES_ASK_SUBMIT_READING, arguments, &record);
}

bool ask_bench_sends_correct(const char *arguments, const invoices_correct *request, const char *const texts[3]) {
    invoices_correct fixed = *request;
    ask_bench_record record = {INVOICES_CORRECT, &fixed, sizeof fixed, {texts[0], texts[1], texts[2]}};
    fixed.call = invoices_ask_bench_call(INVOICES_ASK_CORRECT, (uint32_t)strlen(arguments));
    fixed.supplier_len = length_of(texts[0]);
    fixed.number_len = length_of(texts[1]);
    fixed.vat_no_len = length_of(texts[2]);
    return ask_bench_record_is(INVOICES_ASK_CORRECT, arguments, &record);
}

bool ask_bench_sends_link(const char *arguments, const invoices_link_payment *request, const char *note) {
    invoices_link_payment fixed = *request;
    ask_bench_record record = {INVOICES_LINK_PAYMENT, &fixed, sizeof fixed, {note}};
    fixed.call = invoices_ask_bench_call(INVOICES_ASK_LINK, (uint32_t)strlen(arguments));
    fixed.note_len = length_of(note);
    return ask_bench_record_is(INVOICES_ASK_LINK, arguments, &record);
}

bool ask_bench_sends_unlink(const char *arguments, uint32_t invoice) {
    invoices_unlink_payment fixed = {.call = invoices_ask_bench_call(INVOICES_ASK_UNLINK, (uint32_t)strlen(arguments)),
                                     .invoice = invoice};
    ask_bench_record record = {INVOICES_UNLINK_PAYMENT, &fixed, sizeof fixed, {NULL}};
    return ask_bench_record_is(INVOICES_ASK_UNLINK, arguments, &record);
}

bool ask_bench_sends_mark(const char *arguments, uint32_t invoice, const char *reason) {
    invoices_mark_not_invoice fixed = {.call = invoices_ask_bench_call(INVOICES_ASK_MARK, (uint32_t)strlen(arguments)),
                                       .invoice = invoice, .note_len = length_of(reason)};
    ask_bench_record record = {INVOICES_MARK_NOT_INVOICE, &fixed, sizeof fixed, {reason}};
    return ask_bench_record_is(INVOICES_ASK_MARK, arguments, &record);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static _Alignas(16) unsigned char direct_scratch[sizeof(invoices_ask_scratch)];
static uint32_t direct_scratch_bytes;

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_scratch_bytes;
    return direct_scratch_bytes == 0u ? NULL : direct_scratch;
}

void invoices_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    const ev_view_read reads[ASK_BENCH_READS] = {
        {.state = ask_bench_invoices(), .bytes = sizeof(money_invoices_slice)},
        {.state = ask_bench_ledger(), .bytes = sizeof(money_ledger_shared_ledger)}};
    ev_view view = {.reads = reads, .read_count = scene->reads, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch_of};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = INVOICES_CALL_ASKED, .seq = 1, .time_us = 1780000000000000};
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    direct_scratch_bytes = scene->scratch_bytes;
    invoices_ask_module.handlers[0].handle(&view, &head, payload, &out);
}
