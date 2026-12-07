#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_close/tests/ask_close_bench.h"

static const char close_failure[] = "the month-end tools are not available.";

static uint32_t length_of(const char *text) {
    return (uint32_t)(text == NULL ? 0u : strlen(text));
}

uint16_t ask_bench_answer_kind(uint16_t tool) {
    static const uint16_t kinds[] = {BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_DEVICES,
                                     BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES, BOOKS_ANSWERED_DEVICES,
                                     BOOKS_ANSWERED_PNL,     BOOKS_ANSWERED_PNL,     BOOKS_ANSWERED_EXPORT,
                                     BOOKS_ANSWERED_STATUS,  BOOKS_ANSWERED_STATUS};
    if (tool < ASK_CLOSE_FIRST_TOOL || tool > ASK_CLOSE_LAST_TOOL) return 0;
    return kinds[tool - ASK_CLOSE_FIRST_TOOL];
}

bool ask_bench_answers(uint16_t tool, const char *arguments, const books_answered *answered, const char *tail) {
    books_answered fixed = *answered;
    fixed.call = ask_close_ask_bench_call(tool, length_of(arguments));
    fixed.text_bytes = (uint16_t)length_of(tail);
    if (ask_close_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed, .tail = tail,
                               .tail_bytes = length_of(tail)};
    return ask_close_ask_bench_only(ask_bench_answer_kind(tool), &record);
}

static bool closing_is(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = outcome;
    return ask_bench_answers(tool, arguments, &answered, text);
}

bool ask_close_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return closing_is(tool, arguments, BOOKS_OUTCOME_BAD_ARGUMENTS, text);
}

bool ask_close_ask_bench_broken(uint16_t tool, const char *arguments) {
    return closing_is(tool, arguments, BOOKS_OUTCOME_BROKEN, close_failure);
}

bool ask_bench_sends(uint16_t tool, const char *arguments, uint16_t kind, const ask_bench_record *request) {
    static _Alignas(8) unsigned char fixed[ASK_BENCH_BOOK_BYTES];
    call_request call = ask_close_ask_bench_call(tool, length_of(arguments));
    ask_bench_record record = *request;
    if (request->fixed_bytes > sizeof fixed || request->fixed_bytes < sizeof call) return false;
    memcpy(fixed, request->fixed, request->fixed_bytes);
    memcpy(fixed, &call, sizeof call);
    record.fixed = fixed;
    if (ask_close_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    return ask_close_ask_bench_only(kind, &record);
}

books_monthend_confirm ask_bench_confirm_of(int32_t month_day, uint8_t item, uint8_t action) {
    books_monthend_confirm request;
    memset(&request, 0, sizeof request);
    request.month_day = month_day;
    request.item = item;
    request.action = action;
    return request;
}

books_monthend_set_device ask_bench_change_of(uint8_t device, uint8_t given) {
    books_monthend_set_device request;
    memset(&request, 0, sizeof request);
    request.device = device;
    request.given = given;
    return request;
}

books_monthend_submit_fiscal_report ask_bench_report_of(uint8_t device, uint8_t kind, int32_t month_day) {
    books_monthend_submit_fiscal_report request;
    memset(&request, 0, sizeof request);
    request.device = device;
    request.kind = kind;
    request.month_day = month_day;
    request.source = BOOKS_REPORT_PRINTED;
    request.currency = ASK_CLOSE_EURO;
    return request;
}

books_answered ask_bench_read_of(int32_t month_day, uint8_t month_given) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BOOKS_OUTCOME_READ;
    answered.month_day = month_day;
    answered.month_given = month_given;
    return answered;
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

static _Alignas(16) unsigned char direct_scratch[sizeof(ask_close_scratch)];
static uint32_t direct_scratch_bytes;

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_scratch_bytes;
    return direct_scratch_bytes == 0u ? NULL : direct_scratch;
}

static void direct_reads(ev_view_read *reads) {
    ask_bench_images images = ask_bench_world();
    reads[0] = (ev_view_read){.state = images.months, .bytes = sizeof(monthend_months)};
    reads[1] = (ev_view_read){.state = images.book, .bytes = sizeof(bankbook_book)};
    reads[2] = (ev_view_read){.state = images.fiscal, .bytes = sizeof(fiscal_book)};
    reads[3] = (ev_view_read){.state = images.invoices, .bytes = sizeof(money_invoices_slice)};
}

void ask_close_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    ev_view_read reads[ASK_BENCH_READS];
    ev_view view = {.reads = reads, .read_count = scene->reads, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch_of};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = BOOKS_CALL_ASKED, .seq = 1, .time_us = scene->time_us};
    direct_reads(reads);
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    memset(direct_scratch, 0, sizeof direct_scratch);
    direct_scratch_bytes = scene->scratch_bytes;
    ask_close_module.handlers[0].handle(&view, &head, payload, &out);
}

bool ask_close_ask_bench_closed_directly(const ask_bench_book *book, const call_request *call, uint8_t outcome,
                               const char *text) {
    uint32_t length = length_of(text);
    if (book->commits != 1u || book->reserves != 1u) return false;
    if (book->reserved_kind != ask_bench_answer_kind(call->ticket.tool)) return false;
    if (book->reserved_bytes != sizeof(books_answered) + length) return false;
    if (memcmp(book->bytes, call, sizeof *call) != 0) return false;
    if (book->bytes[offsetof(books_answered, outcome)] != outcome) return false;
    return memcmp(book->bytes + sizeof(books_answered), text, length) == 0;
}
