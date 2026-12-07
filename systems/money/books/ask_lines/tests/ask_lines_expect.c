#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"

enum { LINES_BYTES = BOOKS_SUBMIT_LINES_MAX * sizeof(books_line_put) };

static _Alignas(8) unsigned char batch_bytes[sizeof(books_submit_lines) + LINES_BYTES];

bool bench_sends_account(const char *arguments, const books_set_account *request) {
    books_set_account fixed = *request;
    fixed.call = ask_lines_bench_call(ASK_LINES_TOOL_SET_ACCOUNT, (uint32_t)strlen(arguments));
    if (ask_lines_bench_ask(ASK_LINES_TOOL_SET_ACCOUNT, arguments) != EVTEST_OK) return false;
    return bench_only(BOOKS_SET_ACCOUNT, &fixed, sizeof fixed, NULL);
}

bool bench_sends_statement(const char *arguments, const books_submit_statement *request) {
    books_submit_statement fixed = *request;
    fixed.call = ask_lines_bench_call(ASK_LINES_TOOL_SUBMIT_STATEMENT, (uint32_t)strlen(arguments));
    if (ask_lines_bench_ask(ASK_LINES_TOOL_SUBMIT_STATEMENT, arguments) != EVTEST_OK) return false;
    return bench_only(BOOKS_SUBMIT_STATEMENT, &fixed, sizeof fixed, NULL);
}

bool bench_sends_lines(const char *arguments, const books_submit_lines *batch, const books_line_put *lines) {
    books_submit_lines fixed = *batch;
    uint32_t tail = (uint32_t)(batch->line_count * sizeof(books_line_put));
    evtest_expect want = {.kind = BOOKS_SUBMIT_LINES, .payload = batch_bytes, .len = (uint32_t)sizeof fixed + tail};
    if (batch->line_count > BOOKS_SUBMIT_LINES_MAX) return false;
    fixed.call = ask_lines_bench_call(ASK_LINES_TOOL_SUBMIT_LINES, (uint32_t)strlen(arguments));
    memcpy(batch_bytes, &fixed, sizeof fixed);
    memcpy(batch_bytes + sizeof fixed, lines, tail);
    if (ask_lines_bench_ask(ASK_LINES_TOOL_SUBMIT_LINES, arguments) != EVTEST_OK) return false;
    return evtest_only_output(&ask_lines_bench_kit()->bench, &want);
}

books_line_put ask_lines_bench_line(const char *booked, int64_t amount_cents, uint16_t seq) {
    books_line_put line;
    memset(&line, 0, sizeof line);
    line.booked_day = ask_lines_bench_day(booked);
    line.amount_cents = amount_cents;
    line.balance_cents = BANKBOOK_NO_BALANCE;
    line.rows = 1;
    line.seq = seq;
    return line;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    bench_capture *capture = out->host;
    capture->reserves++;
    if (len > sizeof capture->bytes) return NULL;
    capture->reserved_kind = kind;
    capture->reserved_bytes = len;
    return capture->bytes;
}

static void direct_commit(ev_out *out) {
    bench_capture *capture = out->host;
    capture->commits++;
}

static _Alignas(16) unsigned char direct_scratch[sizeof(ask_lines_scratch)];
static uint32_t direct_scratch_bytes;

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_scratch_bytes;
    return direct_scratch_bytes == 0u ? NULL : direct_scratch;
}

void ask_lines_bench_direct(const bench_scene *scene, const call_request *call, int64_t time_us, bench_capture *capture) {
    const ev_view_read reads[BENCH_READS] = {{.state = bench_book_aside(), .bytes = sizeof(bankbook_book)},
                                             {.state = bench_invoices_aside(), .bytes = sizeof(money_invoices_slice)}};
    ev_view view = {.reads = reads, .read_count = scene->reads, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = capture, .scratch = direct_scratch_of};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = BOOKS_CALL_ASKED, .seq = 1, .time_us = time_us};
    memcpy(payload, call, sizeof payload);
    memset(capture, 0, sizeof *capture);
    direct_scratch_bytes = scene->scratch_bytes;
    ask_lines_module.handlers[0].handle(&view, &head, payload, &out);
}
